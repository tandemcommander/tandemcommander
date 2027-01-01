<#
.SYNOPSIS
    Feature 571: About and the Git Client's About say "version 3" in every language.
.DESCRIPTION
    The portable edition on the hidden desktop (its own settings, the registry is not used). For every language both windows are
    opened; the text with the licence must be there once, hold the digit 3 and not 2, and lie within its window. With -Gpl2 the
    expectation is turned round (negative control on a build before the change).
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc571\about.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\571-packages-gpl3\probe\about571.ps1 -Exe <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc571\about -Data %TEMP%\tc571\aboutdata"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data,
      [string]$Languages = 'english,czech,german,french,dutch,hungarian,romanian,slovak,spanish,russian,ukrainian,chinesesimplified',
      [string]$Pictures = 'english,czech,russian', [switch]$Gpl2)
$Repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..\..')).Path; $ShotDir = $OutDir
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
. (Join-Path $Repo 'specs\449-git-client-plugin\probe\gc_probe_lib.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = "$Data\other"
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
[void][IO.Directory]::CreateDirectory($OutDir)
$script:passes = 0; $script:fails = 0
$Want = if ($Gpl2) { '2' } else { '3' }; $Other = if ($Gpl2) { '3' } else { '2' }
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if ($Ok) { $script:passes++ } else { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Rect-Of([IntPtr]$H) { $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($H, [ref]$r); return $r }
function Licence([string]$Name, [IntPtr]$D) {
    $o = Rect-Of $D; $hits = @([Drv098f]::Kids($D) | Where-Object { ([Drv098f]::Txt($_)) -match 'GNU' })
    if ($hits.Count -ne 1) { Check $Name $false "$($hits.Count) texts with GNU"; return }
    $line = @(([Drv098f]::Txt($hits[0])) -split "`n" | Where-Object { $_ -match 'GNU' })[0].Trim(); $r = Rect-Of $hits[0]
    $inside = $r.Left -ge $o.Left -and $r.Right -le $o.Right -and $r.Top -ge $o.Top -and $r.Bottom -le $o.Bottom
    Check $Name ($line.Contains($Want) -and -not $line.Contains($Other) -and $inside) ("'{0}'; inside {1}" -f (Esc $line), $inside)
}
# the picture of a window; in the program's About the line with the folder of the settings (it gives no text back) is covered grey
function Picture([IntPtr]$D, [string]$Name) {
    Shoot $D $Name 'Window'
    if ($Name -notlike 'about_*') { return }
    $f = Join-Path $OutDir ($Name + '.png')
    $b = [Drawing.Bitmap][Drawing.Image]::FromStream((New-Object IO.MemoryStream(, [IO.File]::ReadAllBytes($f)))); $g = [Drawing.Graphics]::FromImage($b)
    $g.FillRectangle([Drawing.Brushes]::Gray, 16, 139, $b.Width - 32, 19)
    $g.Dispose(); $b.Save($f, [Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
}
try {
    [void][IO.Directory]::CreateDirectory("$Data\other"); [void][IO.Directory]::CreateDirectory("$Data\work")
    $env:GIT_CONFIG_NOSYSTEM = '1'; $env:GIT_CONFIG_GLOBAL = "$Data\global.cfg"
    [IO.File]::WriteAllText($env:GIT_CONFIG_GLOBAL, "[user]`n`tname = Jan Probe`n`temail = probe@example.com`n[init]`n`tdefaultBranch = main`n")
    & git.exe init -q "$Data\work" *> $null
    Make-Master
    foreach ($lang in $Languages.Split(',')) {
        $Id = Start-With @{ 'Language' = "`"$lang.slg`"" } "$Data\work"
        try {
            $d = Open-ByCmd $Id 2216
            if ($d -eq [IntPtr]::Zero) { Check "$lang, About" $false 'did not open' }
            else {
                Start-Sleep -Milliseconds 700; Licence "$lang, About" $d
                if ($Pictures.Split(',') -contains $lang) { Start-Sleep -Milliseconds 2500; Picture $d "about_$lang" }
                Close-Win $d; Start-Sleep -Milliseconds 400
            }
            $e = Open-GitFromPanel $Id (Get-LeftList $Id); $g = [IntPtr]::Zero
            for ($i = 0; $i -lt 200 -and $g -eq [IntPtr]::Zero; $i++) { Start-Sleep -Milliseconds 100; $g = Get-GitFrame $Id }
            if ($g -eq [IntPtr]::Zero) { Check "$lang, Git Client" $false "the Git window did not open ($e)"; continue }
            Pump $g; Start-Sleep -Milliseconds 1200
            $known = Get-Tops $Id; Post-Cmd $g (Cid 'CM_ABOUT'); $d = Wait-NewWin $Id $known 8
            if ($d -eq [IntPtr]::Zero) { Check "$lang, Git Client's About" $false 'did not open'; continue }
            Pump $d; Start-Sleep -Milliseconds 700; Licence "$lang, Git Client's About" $d
            if ($Pictures.Split(',') -contains $lang) { Picture $d "gitabout_$lang" }
            Post-Cmd $d 2; Start-Sleep -Milliseconds 300
            [void][Drv098f]::PostMessageW($g, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero); Start-Sleep -Milliseconds 500
        }
        finally { Stop-P $Id }
    }
}
catch { $script:fails++; Out ('FAIL  the probe itself: ' + $_ + ' ' + $_.ScriptStackTrace) }
finally { Remove-Item -LiteralPath $Data -Recurse -Force -ErrorAction SilentlyContinue }
Out ("== {0} PASS / {1} FAIL" -f $script:passes, $script:fails)
exit [int]($script:fails -gt 0)
