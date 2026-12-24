# build_langs.ps1 - produces the shipped .slg language modules (feature 038)
#
# Builds ENABLED languages only (feature 039). Removing the modules of a
# disabled language is not done here -- it happens in lang_policy.ps1, which
# build.cmd runs on every build, because this script runs only on full builds.
#
# Driven by build_langs.cmd. For every (module x enabled language) pair it:
#
#   1. copies english.slg to <language>.slg          (seed)
#   2. generates <module>.atp                        (gen_atp.ps1)
#   3. runs translator.exe -quiet-import-slt         (guarded)
#   4. verifies FILEVERSION against the owning binary (verify_slg.ps1)
#
# and then checks every translated menu against freshly exported English
# templates (python -m translate.menucheck, feature 517): two popups of one menu
# with the same caption but different English captions fail the build.
#
# Three properties of translator.exe drive the design here:
#
#   * SUCCESS IS EXIT CODE 1, not 0. wndframe.cpp:365/461/532 all end with
#     ExitProcess(1) on the success path ("exit code 1 means validation
#     succeeded"). A conventional zero-is-success check rejects every good run.
#
#   * IT IS A GUI APPLICATION AND REPORTS ERRORS VIA MessageBox. An unguarded
#     failure blocks a build forever instead of failing it, so every invocation
#     runs under a timeout and is killed if it overruns.
#
#   * Save() PATCHES A COPY. CData::Save (trldata.cpp:328) begins with
#     CopyFile(FullTargetFile, ...), so the target must already exist. Seeding
#     from english.slg satisfies that AND gives the target
#     SLGCRCofImpSLT="none" (versinfo.rc2:63), which makes
#     IsSLTDataChanged() false and suppresses the one prompt on the success
#     path (trldata.cpp:2360).
#
# translator.exe is NOT built by a normal build: in salamand.sln its project has
# an ActiveCfg for Debug|x64 and Release|x64 but no .Build.0 entry -- it only
# builds under the "Utils (Release)" solution configuration. This script
# therefore builds it from the .vcxproj (Release|Win32) itself - every time, MSBuild
# does nothing when it is up to date (feature 548) - rather than requiring a
# solution change.
#
# Exit code 0 = success; 1 = any failure. See
# specs/038-translations-build-integration/contracts/translator-cli.md

param(
    [string]$Module,
    [string]$Language,
    [switch]$ExportTemplates,
    [switch]$Force,
    [switch]$CheckLayout,
    [int]$TimeoutSeconds = 30
)

$ErrorActionPreference = 'Stop'
$scriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

# Paths arrive through the environment, not as parameters. "powershell -File"
# strips quoting from arguments containing spaces, which silently shifts every
# later positional argument -- and the default VS install path
# ("C:\Program Files\Microsoft Visual Studio\...") always contains spaces.
$RepoRoot = $env:NEWTC_REPO_ROOT
$OutDir = $env:NEWTC_OUT_DIR
$BuildDir = $env:NEWTC_BUILD_DIR
$MSBuild = $env:NEWTC_MSBUILD

foreach ($pair in @(@('NEWTC_REPO_ROOT', $RepoRoot), @('NEWTC_OUT_DIR', $OutDir), @('NEWTC_BUILD_DIR', $BuildDir))) {
    if (-not $pair[1]) {
        Write-Output ("ERROR: {0} is not set -- run this through build_langs.cmd." -f $pair[0])
        exit 1
    }
}

$languagesCfg = Join-Path $RepoRoot 'translations\languages.cfg'
$pluginsCfg = Join-Path $RepoRoot 'plugins.cfg'
$translationsRoot = Join-Path $RepoRoot 'translations'
$templatesDir = Join-Path $BuildDir 'tandemcommander\translator\templates'
$atpRoot = Join-Path $BuildDir 'tandemcommander\translator\projects'

# ---------------------------------------------------------------------------
# translator.exe
# ---------------------------------------------------------------------------

# NOTE on Write-Host below: every value in a PowerShell function's output stream
# becomes part of its return value, so a Write-Output progress line here would
# be returned alongside the path and the caller would receive an array. These
# functions return values, so all their messages go to the host instead.

function Resolve-Translator {
    $exe = Join-Path $BuildDir 'translator\Release\translator.exe'
    $have = Test-Path -LiteralPath $exe -PathType Leaf
    $proj = Join-Path $scriptDir 'translator\translator.vcxproj'
    if (-not (Test-Path -LiteralPath $proj -PathType Leaf)) {
        Write-Host ("ERROR: translator project not found at '{0}'" -f $proj)
        return $null
    }
    if (-not $MSBuild -or -not (Test-Path -LiteralPath $MSBuild -PathType Leaf)) {
        if ($have) {
            Write-Host '  NOTE: MSBuild was not located - using translator.exe as it is, it may be older than its sources'
            return $exe
        }
        Write-Host 'ERROR: translator.exe is missing and MSBuild was not located, so it'
        Write-Host '       cannot be built. Build src\vcxproj\translator\translator.vcxproj'
        Write-Host '       once with Configuration=Release Platform=Win32.'
        return $null
    }
    # Feature 548: MSBuild runs every time, not only when translator.exe is missing (half a second when nothing
    # changed). It was built once and kept: feature 546 broke its sources and every local full build stayed green
    # with the executable of an earlier day, while the build server, which starts from nothing, was red.
    if (-not $have) { Write-Host '  translator.exe not found -- building it (Release|Win32)' }
    # 'Stop' would make an exception of the first stderr line, see the menu check below
    $eap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { $log = & $MSBuild $proj /t:Build /p:Configuration=Release /p:Platform=Win32 /v:minimal /nologo 2>&1 }
    finally { $ErrorActionPreference = $eap }
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $exe -PathType Leaf)) {
        $log | Where-Object { "$_" -match 'error' } | Select-Object -First 10 | ForEach-Object { Write-Host "  $_" }
        Write-Host 'ERROR: failed to build translator.exe from the sources in the tree.'
        return $null
    }
    return $exe
}

# ---------------------------------------------------------------------------
# Guarded invocation -- exit code 1 means success
# ---------------------------------------------------------------------------

function Invoke-Translator {
    param(
        [string]$Exe,
        [string[]]$Arguments,
        [string]$What
    )
    # Start-Process joins -ArgumentList with spaces and quotes nothing, so a path
    # with a space (an OPENSAL_BUILD_DIR like "D:\Build Output") would arrive as
    # two arguments; translator.exe's GetCmdLine understands "...".
    $quoted = @($Arguments | ForEach-Object { if ($_ -match '\s') { '"{0}"' -f $_ } else { $_ } })
    $p = Start-Process -FilePath $Exe -ArgumentList $quoted -PassThru -WindowStyle Hidden
    if (-not $p.WaitForExit($TimeoutSeconds * 1000)) {
        try { $p.Kill() } catch { }
        Write-Host ("ERROR: {0}: translator.exe did not exit within {1}s and was killed." -f $What, $TimeoutSeconds)
        Write-Host '       It almost certainly opened an error message box. Do not run this'
        Write-Host '       step interactively; check the .slt matches the module structure.'
        return $false
    }
    if ($p.ExitCode -ne 1) {
        Write-Host ("ERROR: {0}: translator.exe exited with {1} (success is 1)." -f $What, $p.ExitCode)
        return $false
    }
    return $true
}

# ---------------------------------------------------------------------------
# Authenticode strip (feature 050)
# ---------------------------------------------------------------------------
# Every language module is seeded as a copy of english.slg, and english.slg
# is code-signed in a signed release tree. The translator then patches the
# copy in place, which leaves a stale, malformed certificate table behind -
# signtool refuses to (re-)sign such a file (0x800700C1, bad exe format).
# Stripping the signature from the seed right after the copy keeps the
# produced module a clean, signable PE. No-op for unsigned seeds.

function Remove-PeSignature([string]$Path) {
    $bytes = [System.IO.File]::ReadAllBytes($Path)
    if ($bytes.Length -lt 64) { return }
    $peOff = [System.BitConverter]::ToInt32($bytes, 60)
    if ($peOff -le 0 -or $peOff + 176 -gt $bytes.Length) { return }
    $magic = [System.BitConverter]::ToUInt16($bytes, $peOff + 24)
    $ddBase = if ($magic -eq 0x20B) { $peOff + 24 + 112 } else { $peOff + 24 + 96 }
    $entry = $ddBase + 4 * 8   # IMAGE_DIRECTORY_ENTRY_SECURITY
    if ($entry + 8 -gt $bytes.Length) { return }
    $certOff = [System.BitConverter]::ToInt32($bytes, $entry)
    $certSize = [System.BitConverter]::ToInt32($bytes, $entry + 4)
    if ($certOff -le 0 -or $certSize -le 0) { return }
    # Truncating the certificate table off the end is only safe when the
    # directory entry really points at one: a stale entry (left behind by a
    # tool that rewrote the file) can point into live data. Require a
    # plausible WIN_CERTIFICATE header (dwLength == directory size, known
    # wRevision) AND that no section's raw data lies beyond the cut;
    # otherwise only clear the directory entry and leave the bytes alone.
    $newLen = $bytes.Length
    $plausible = $false
    if (($certOff + 8) -le $bytes.Length -and ($certOff + $certSize) -eq $bytes.Length) {
        $dwLength = [System.BitConverter]::ToInt32($bytes, $certOff)
        $wRevision = [System.BitConverter]::ToUInt16($bytes, $certOff + 4)
        $plausible = ($dwLength -eq $certSize -and ($wRevision -eq 0x0200 -or $wRevision -eq 0x0100))
    }
    if ($plausible) {
        $numSec = [System.BitConverter]::ToUInt16($bytes, $peOff + 6)
        $optSize = [System.BitConverter]::ToUInt16($bytes, $peOff + 20)
        $secBase = $peOff + 24 + $optSize
        for ($i = 0; $i -lt $numSec; $i++) {
            $rawSize = [System.BitConverter]::ToInt32($bytes, $secBase + $i * 40 + 16)
            $rawPtr = [System.BitConverter]::ToInt32($bytes, $secBase + $i * 40 + 20)
            if (($rawPtr + $rawSize) -gt $certOff) { $plausible = $false; break }
        }
    }
    if ($plausible) { $newLen = $certOff }
    for ($i = 0; $i -lt 8; $i++) { $bytes[$entry + $i] = 0 }
    $fs = [System.IO.File]::Open($Path, [System.IO.FileMode]::Create)
    try { $fs.Write($bytes, 0, $newLen) } finally { $fs.Close() }
}

# ---------------------------------------------------------------------------
# Configuration
# ---------------------------------------------------------------------------

$langRecords = & (Join-Path $scriptDir 'read_languages.ps1') -Config $languagesCfg -TranslationsRoot $translationsRoot
if ($LASTEXITCODE -ne 0) {
    $langRecords | ForEach-Object { Write-Output $_ }
    exit 1
}

# Only ENABLED languages are built (feature 039, FR-002). read_languages.ps1
# emits every registered language with an enabled flag as the 4th field; the
# disabled ones are counted here so the summary can name them, and removed from
# the output tree by lang_policy.ps1 during the build's policy stage.
$languages = New-Object System.Collections.Generic.List[object]
$skippedOff = New-Object System.Collections.Generic.List[string]
$namedIsDisabled = $false
foreach ($line in $langRecords) {
    if ($line -notmatch '\|') { continue }
    $parts = $line.Split('|')
    if ($Language -and $parts[0] -ne $Language) { continue }
    if ($parts[3] -ne '1') {
        if ($Language) { $namedIsDisabled = $true } else { $skippedOff.Add($parts[0]) }
        continue
    }
    $languages.Add([pscustomobject]@{ Folder = $parts[0]; LangId = [int]$parts[1]; Origin = $parts[2] })
}
# Asking for a disabled language by name is refused rather than honoured: this
# is a BUILD tool, the policy stage would delete the result on the next build,
# and producing something that silently vanishes is worse than failing loudly.
# Preparing a disabled translation is the authoring tools' job --
# "python -m translate.merge --language <folder>" does exactly that.
if ($namedIsDisabled) {
    Write-Output ("ERROR: language '{0}' is disabled in languages.cfg -- enable it there to build it" -f $Language)
    exit 1
}
if ($Language -and $languages.Count -eq 0) {
    Write-Output ("ERROR: language '{0}' is not registered in languages.cfg" -f $Language)
    exit 1
}

# modules = the app plus every plugin set to "on"
$modules = New-Object System.Collections.Generic.List[string]
$modules.Add('salamand')
foreach ($raw in (Get-Content -LiteralPath $pluginsCfg -Encoding UTF8)) {
    $line = ($raw -split '#', 2)[0].Trim()
    if ($line.Length -eq 0 -or $line -notmatch '=') { continue }
    $name, $value = $line.Split('=', 2)
    if ($value.Trim().ToLowerInvariant() -eq 'on') { $modules.Add($name.Trim().ToLowerInvariant()) }
}
if ($Module) {
    if (-not $modules.Contains($Module.ToLowerInvariant())) {
        Write-Output ("ERROR: module '{0}' is not enabled in plugins.cfg (or does not exist)" -f $Module)
        exit 1
    }
    $modules = [System.Collections.Generic.List[string]]@($Module.ToLowerInvariant())
}

$translator = Resolve-Translator
if (-not $translator) { exit 1 }

# ---------------------------------------------------------------------------
# Mode: export English templates
# ---------------------------------------------------------------------------

# Exports one English .slt template per module into $Dir; returns the modules
# that failed. Used by --export-templates and by the menu check of the build.
function Export-EnglishTemplates([string]$Dir) {
    New-Item -ItemType Directory -Path $Dir -Force | Out-Null
    $failedModules = New-Object System.Collections.Generic.List[string]

    foreach ($m in $modules) {
        $atpDir = Join-Path $atpRoot ("_template\{0}" -f $m)
        New-Item -ItemType Directory -Path $atpDir -Force | Out-Null

        $atp = & (Join-Path $scriptDir 'gen_atp.ps1') -Module $m -Language '_template' `
            -RepoRoot $RepoRoot -OutDir $OutDir -AtpDir $atpDir -ScratchTarget
        if ($LASTEXITCODE -ne 0) { $atp | ForEach-Object { Write-Host $_ }; $failedModules.Add($m); continue }

        # The scratch target is a copy of english.slg, so every "translation"
        # equals its English original -- exactly the skeleton the merge needs.
        $langDir = if ($m -eq 'salamand') { Join-Path $OutDir 'lang' }
        else { Join-Path (Join-Path (Join-Path $OutDir 'plugins') $m) 'lang' }
        Copy-Item -LiteralPath (Join-Path $langDir 'english.slg') `
            -Destination (Join-Path $atpDir ("{0}.scratch.slg" -f $m)) -Force

        # Delete any previous template first. ExportAsTextArchive refuses to
        # overwrite silently: for an English-build module (which a copy of
        # english.slg always is) it asks "overwriting unknown file" whenever the
        # .slt already exists, and that prompt is a modal dialog that would hang
        # the export. Removing the file first is what makes this step idempotent.
        $existing = Join-Path $Dir ("{0}.slt" -f $m)
        Remove-Item -LiteralPath $existing -Force -ErrorAction SilentlyContinue

        if (-not (Invoke-Translator -Exe $translator -Arguments @('-quiet-export-slt', $Dir, $atp) -What ("template {0}" -f $m))) {
            $failedModules.Add($m)
        }
    }
    return , $failedModules
}

if ($ExportTemplates) {
    Write-Output ("Exporting English templates for {0} module(s) -> {1}" -f $modules.Count, $templatesDir)
    $failed = Export-EnglishTemplates $templatesDir
    Write-Output ("  templates exported: {0}/{1}" -f ($modules.Count - $failed.Count), $modules.Count)
    if ($failed.Count -gt 0) {
        Write-Output ("ERROR: template export failed for: {0}" -f ($failed -join ', '))
        exit 1
    }
    exit 0
}

# ---------------------------------------------------------------------------
# Mode: build language modules
# ---------------------------------------------------------------------------

Write-Output ("Building language modules: {0} module(s) x {1} language(s)" -f $modules.Count, $languages.Count)

$built = 0
$upToDate = 0
$skippedNoSource = 0
$layoutErrors = 0
$failures = New-Object System.Collections.Generic.List[string]
$layoutList = New-Object System.Collections.Generic.List[string]

foreach ($m in $modules) {
    $langDir = if ($m -eq 'salamand') { Join-Path $OutDir 'lang' }
    else { Join-Path (Join-Path (Join-Path $OutDir 'plugins') $m) 'lang' }
    $englishSlg = Join-Path $langDir 'english.slg'

    if (-not (Test-Path -LiteralPath $englishSlg -PathType Leaf)) {
        $failures.Add(("{0}: english.slg not found at '{1}'" -f $m, $englishSlg))
        continue
    }

    foreach ($lang in $languages) {
        $slt = Join-Path $translationsRoot ("{0}\{1}.slt" -f $lang.Folder, $m)
        if (-not (Test-Path -LiteralPath $slt -PathType Leaf)) {
            # No translation source for this pair yet. Not an error -- the
            # merge stage has simply not produced it. It IS reported, because a
            # missing pair is what makes the product prompt per plugin.
            $skippedNoSource++
            continue
        }

        $what = ("{0}/{1}" -f $lang.Folder, $m)
        $targetSlg = Join-Path $langDir ("{0}.slg" -f $lang.Folder)
        $atpDir = Join-Path $atpRoot ("{0}\{1}" -f $lang.Folder, $m)
        $sltDir = Split-Path -Parent $slt

        # Incremental: nothing to do when the existing module is newer than both
        # of its inputs and than the tool that makes it (feature 548). Skips ~220 process launches on an unchanged rebuild.
        if (-not $Force -and (Test-Path -LiteralPath $targetSlg -PathType Leaf)) {
            $out = (Get-Item -LiteralPath $targetSlg).LastWriteTimeUtc
            if ($out -gt (Get-Item -LiteralPath $slt).LastWriteTimeUtc -and
                $out -gt (Get-Item -LiteralPath $englishSlg).LastWriteTimeUtc -and
                $out -gt (Get-Item -LiteralPath $translator).LastWriteTimeUtc) {
                $upToDate++
                continue
            }
        }

        # 1. seed -- Save() patches a copy, and "none" suppresses the prompt.
        # Strip any code signature from the seed (feature 050): patching a
        # signed copy would corrupt its certificate table beyond repair.
        Copy-Item -LiteralPath $englishSlg -Destination $targetSlg -Force
        Remove-PeSignature $targetSlg

        # 2. project
        $atp = & (Join-Path $scriptDir 'gen_atp.ps1') -Module $m -Language $lang.Folder `
            -RepoRoot $RepoRoot -OutDir $OutDir -AtpDir $atpDir
        if ($LASTEXITCODE -ne 0) {
            $atp | ForEach-Object { Write-Output $_ }
            $failures.Add(("{0}: could not generate .atp" -f $what))
            continue
        }

        # 3. import
        if (-not (Invoke-Translator -Exe $translator -Arguments @('-quiet-import-slt', $sltDir, $atp) -What $what)) {
            $failures.Add(("{0}: import failed" -f $what))
            continue
        }
        $built++

        # 4. layout gate (spec FR-013 / SC-005). A translation longer than its
        # English original can push a control out of its dialog, and this is the
        # Translator's own layout validation.
        #
        # OPT-IN, because it is expensive in exactly the case it exists for:
        # -quiet-validate-layout exits cleanly only when there are NO findings
        # (wndframe.cpp:361). With findings it falls through to interactive mode
        # and sits there until the guard kills it, so every reported module
        # costs a full timeout. That is fine for a deliberate QA pass and far
        # too slow for every build.
        if ($CheckLayout) {
            if (-not (Invoke-Translator -Exe $translator -Arguments @('-quiet-validate-layout', $atp) -What ("layout {0}" -f $what))) {
                $layoutErrors++
                $layoutList.Add($what)
            }
        }
    }
}

# --- cleanup: the Translator leaves a .bak beside every target it patches ---
foreach ($m in $modules) {
    $langDir = if ($m -eq 'salamand') { Join-Path $OutDir 'lang' }
    else { Join-Path (Join-Path (Join-Path $OutDir 'plugins') $m) 'lang' }
    if (Test-Path -LiteralPath $langDir -PathType Container) {
        Get-ChildItem -LiteralPath $langDir -Filter '*.bak' -File -ErrorAction SilentlyContinue |
        Remove-Item -Force -ErrorAction SilentlyContinue
    }
}

Write-Output ("  language modules built: {0}" -f $built)
if ($upToDate -gt 0) {
    Write-Output ("  up to date (skipped)   : {0}" -f $upToDate)
}
if ($skippedOff.Count -gt 0) {
    Write-Output ("  languages skipped (off): {0}  -- {1}" -f $skippedOff.Count, (($skippedOff | Sort-Object) -join ', '))
}
if ($layoutErrors -gt 0) {
    Write-Output ("  LAYOUT WARNINGS        : {0} module(s) have clipped or overlapping controls:" -f $layoutErrors)
    foreach ($l in $layoutList) { Write-Output ("      {0}" -f $l) }
    Write-Output "      Fix by widening the control (cx) in the offending translations\<lang>\<module>.slt"
}
if ($skippedNoSource -gt 0) {
    Write-Output ("  skipped (no .slt yet)  : {0}  -- run: python -m translate.merge --all" -f $skippedNoSource)
}

# --- menu check (feature 517) ---------------------------------------------
# The translation merge once gave every popup of a menu the caption of the
# last one (66 menus in every language). Every translated menu of the languages
# built here is compared with a fresh English template - exported into a folder
# of its own, never the maintainer's templates folder; a repeated caption whose
# English differs, or a missing template, fails. Disabled languages are not
# merged when a menu changes (their files may be stale) - they are checked by
# "python -m translate.menucheck" run by hand, which covers every folder.
$menuTemplates = Join-Path $BuildDir 'tandemcommander\translator\menucheck-templates'
$menuExportFailed = Export-EnglishTemplates $menuTemplates
if ($menuExportFailed.Count -gt 0) {
    $failures.Add(("menu check: English template export failed for: {0}" -f ($menuExportFailed -join ', ')))
}
else {
    $menuArgs = @('-m', 'translate.menucheck', '--templates', $menuTemplates)
    foreach ($m in $modules) { $menuArgs += @('--module', $m) }
    foreach ($lang in $languages) { $menuArgs += @('--language', $lang.Folder) }
    Push-Location (Join-Path $RepoRoot 'tools')
    # stderr lines of a native command become error records under 2>&1, and
    # $ErrorActionPreference = 'Stop' would turn the first one into an exception.
    $eap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    try { $menuOut = & python @menuArgs 2>&1; $menuExit = $LASTEXITCODE }
    finally { $ErrorActionPreference = $eap; Pop-Location }
    $menuOut | ForEach-Object { Write-Output ("  {0}" -f $_) }
    if ($menuExit -ne 0) {
        $failures.Add(("menu check: translate.menucheck exited with {0} (a translated menu repeats a popup caption, or a template is missing)" -f $menuExit))
    }
}

# --- version check (FR-026) ------------------------------------------------
if ($built -gt 0) {
    $verifyArgs = @{ OutDir = $OutDir }
    if ($Module) { $verifyArgs['Module'] = $Module }
    & (Join-Path $scriptDir 'verify_slg.ps1') @verifyArgs
    if ($LASTEXITCODE -ne 0) { exit 1 }
}

if ($failures.Count -gt 0) {
    Write-Output ''
    Write-Output ("ERROR: {0} pair(s) failed:" -f $failures.Count)
    foreach ($f in $failures) { Write-Output ("       {0}" -f $f) }
    exit 1
}
exit 0
