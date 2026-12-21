# Dynamic Unicode / long-path / stability test suite for Salamander forks (agent A5).
# Runs in Windows Sandbox, user session (ExistingLogin), Windows PowerShell 5.1 with -STA.
# Message-based automation (host may be locked): WM_COMMAND ids are identical in all three forks (resource.rh2).
param(
    [string]$Fork, [string]$Exe, [string]$Phase = 'LPE0', [string]$Out = 'C:\work\out',
    [string[]]$Tests = @('all'), [string]$MainClass = ''
)
. C:\tools\sandbox\lib.ps1
Init-Out $Out
$Tests = @($Tests | ForEach-Object { $_ -split ',' } | Where-Object { $_ })
$global:PH = $Phase
$TD = 'C:\T'                     # master test data (A3 make_testdata.ps1)
$MK = 'C:\tools\make_testdata.ps1'
$RES = "$Out\results_$Phase.jsonl"
$CM = @{ COPY = 727; MOVE = 728; DELETE = 729; CREATEDIR = 730; RENAME = 754; VIEW = 742; EDIT = 743; FIND = 741; OCCUPIED = 739;
    PACK = 850; UNPACK = 851; COMPARE = 737; SELECTALL = 842; CLIPFULLNAME = 709; CLIPNAME = 710; CLIPFULLPATH = 711; REFRESH = 740 }
$VK = @{ HOME = 0x24; END = 0x23; DOWN = 0x28; UP = 0x26; RETURN = 0x0D; BACK = 0x08; INSERT = 0x2D }
function U([string]$s) { [regex]::Unescape($s) }
Log "=== SUITE $Fork $Phase exe=$Exe LongPathsEnabled(reg)=$((Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem).LongPathsEnabled) ACP=$((Get-ItemProperty HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage).ACP)"

# ------------------------------------------------------------------ helpers
function New-Result([string]$id, [string]$op, [string]$data) {
    [ordered]@{ Fork = $Fork; Phase = $Phase; Test = $id; Op = $op; Data = $data; Auto = ''; Errors = @(); Dialogs = @(); Verify = ''; Clip = ''; Notes = @(); Shots = @(); Crash = @(); Alive = $true; Sec = 0 }
}
function Save-Result($r) {
    $line = ($r | ConvertTo-Json -Depth 5 -Compress)
    [IO.File]::AppendAllText($RES, $line + "`r`n", [Text.Encoding]::UTF8)
    Log "RESULT $($r.Test): $($r.Auto) | verify=$($r.Verify) | errs=$($r.Errors.Count)"
}
function Fresh([string]$root) { [LP]::RemoveTree($root); [LP]::MkDirs($root) }
function Clone([string]$rel, [string]$destRoot) { [void][LP]::CopyTree("$TD\$rel", "$destRoot\$rel") }
function Boxes($app) {
    $b = @([Win]::Children($app.Main) | Where-Object { [Win]::Class($_) -eq 'SalamanderItemsBox' -and [Win]::IsWindowVisible($_) })
    $b = @($b | Sort-Object { $r = New-Object Win+RECT; [void][Win]::GetWindowRect($_, [ref]$r); $r.Left })
    $app.Left = $b[0]; $app.Right = $b[-1]
}
# quote a path argument only when needed; a quoted path must not end with a backslash (CommandLineToArgvW would treat \" as an escaped quote)
function QArg([string]$p) { if ($p -match '\s') { if ($p.EndsWith('\')) { $p = $p + '\' }; return '"' + $p + '"' }; $p }
function Launch([string]$left, [string]$right, [string]$tag) {
    $a = "-L $(QArg $left) -R $(QArg $right) -P 1"
    $app = Start-App $Exe $a 30 $MainClass
    if ($app.Main -eq [IntPtr]::Zero -and -not $app.P.HasExited) {
        # unexpected startup dialog
        $sd = @(Handle-StartupDialogs $app "${PH}_${tag}")
        $script:LaunchStartDlgs = $sd.Count
        $app.Main = Get-MainWindow $app.P.Id $MainClass
    } else { $script:LaunchStartDlgs = 0 }
    if ($app.Main -ne [IntPtr]::Zero) { Place-Main $app; Start-Sleep -Milliseconds 1200; Boxes $app }
    $app.StartNotes = @(); if ($script:LaunchStartDlgs) { $app.StartNotes += "pred hlavnim oknem $($script:LaunchStartDlgs) dialog(u) (viz log STARTUP DIALOG)" }
    if ($app.Main -ne [IntPtr]::Zero) {
        for ($i = 0; $i -lt 3; $i++) {
            $ds = @(Get-Dialogs $app); if ($ds.Count -eq 0) { break }
            $d = $ds[0]; $x = Describe-Window $d; Log "LAUNCH-DIALOG $tag : $x"; [void](Shot "${PH}_${tag}_launchdlg$i" $d)
            $app.StartNotes += ("Dialog po startu: " + (Esc ([Win]::Text($d))) + ' :: ' + (Esc (($x -split "`n" | Where-Object { $_ -match '\[Static' }) -join ' ')))
            if (-not (Click-Button $d '^&?(OK|Zav..t|Close)$')) { Click-Id $d 1 }; Start-Sleep -Milliseconds 800
        }
    }
    $app
}
function Clip-Files($app) { Clear-Clip; Cmd $app 773; Start-Sleep -Milliseconds 900; $l = $null; for ($i = 0; $i -lt 5; $i++) { try { $l = [System.Windows.Forms.Clipboard]::GetFileDropList(); break } catch { Start-Sleep -Milliseconds 200 } }; @($l) }
function Names-InPanel($app, [int]$n) {
    $res = @(); Key $app.Left $VK.HOME
    for ($k = 0; $k -lt $n + 1; $k++) {
        Key $app.Left $VK.DOWN 150; Clear-Clip; Cmd $app $CM.CLIPNAME
        $c = $null; for ($w = 0; $w -lt 8 -and -not $c; $w++) { Start-Sleep -Milliseconds 150; $c = Get-Clip }
        if ($c -and ($res -cnotcontains $c)) { $res += $c }
    }
    $res
}
function Panel-Path($app) { Clear-Clip; Cmd $app $CM.CLIPFULLPATH; Start-Sleep -Milliseconds 500; Get-Clip }
function Focused-FullName($app) { Clear-Clip; Cmd $app $CM.CLIPFULLNAME; Start-Sleep -Milliseconds 500; Get-Clip }
function Focus-First($app) { Key $app.Left $VK.HOME; Key $app.Left $VK.DOWN 300 }
function SelectAll($app) { Cmd $app $CM.SELECTALL; Start-Sleep -Milliseconds 400 }

$ErrRx = '(Chyba|Error|Nelze|nelze|Nemohu|nemohu|cannot|Cannot|failed|selhal|Neplatn|invalid|Invalid|p.(i|í)li. dlouh|too long|nenalezen|not found|neexistuje|does not exist|odep.en|denied|Nepoda.ilo|Unable|unable|chybn)'
$ProgRx = '(Kop.rov|P.esouv|Maz.n|Odstra.ov|Copying|Moving|Deleting|Prob.h|Po..t.n|Calculat|Balen|Rozbal|Packing|Unpacking|Reading|.ten.|Zpracov|Processing|Pros.m.*.ekejte|Please wait|Prohled|Searching)'
function Btn([IntPtr]$d, [string]$rx) { Find-Child $d 'Button' $rx }
function Is-Progress([IntPtr]$d) {
    foreach ($c in [Win]::Children($d)) { if ([Win]::IsWindowVisible($c) -and [Win]::Class($c) -match 'progress') { return $true } }
    $t = [Win]::Text($d)
    if ($t -match $ProgRx -and (Btn $d '^&?(Ano|Yes|OK|P.esko.it|Skip|Opakovat|Retry|Ignor)') -eq [IntPtr]::Zero) { return $true }
    $false
}
# Generic watcher after an operation was confirmed: answers confirmations, records errors (skipping), waits for progress.
function Watch-Op($app, $r, [string]$tag, [int]$maxSec = 180, [string[]]$ignoreClasses = @(), [IntPtr[]]$ignore = @()) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = 0; $n = 0; $lastSig = ''; $same = 0
    while ($sw.Elapsed.TotalSeconds -lt $maxSec) {
        if ($app.P.HasExited) { $r.Alive = $false; $r.Notes += "PROCES SKONCIL (exit $($app.P.ExitCode))"; Log "APP EXITED during $tag"; return }
        $ds = @(Get-Dialogs $app | Where-Object { $ignore -notcontains $_ -and ([Win]::Class($_) -notin $ignoreClasses) })
        $act = @($ds | Where-Object { -not (Is-Progress $_) })
        if ($act.Count -eq 0) {
            if ($ds.Count -eq 0) {
                $quiet++
                if ($quiet -ge 5) {
                    # operation may continue without a visible window: wait until disk content under StableRoots stops changing
                    if ($script:StableRoots) {
                        $sig2 = ($script:StableRoots | ForEach-Object { if ([LP]::Exists($_)) { [LP]::CountItems($_) } else { -1 } }) -join ','
                        if ($sig2 -ne $script:LastStableSig) { $script:LastStableSig = $sig2; $quiet = 2; Start-Sleep -Milliseconds 600; continue }
                    }
                    break
                }
            } else { $quiet = 0 }
            if ([Win]::IsHungAppWindow($app.Main) -and $sw.Elapsed.TotalSeconds -gt 30 -and $ds.Count -eq 0) { $r.Notes += "Hlavni okno 'not responding' v $([int]$sw.Elapsed.TotalSeconds) s" }
            Start-Sleep -Milliseconds 400; continue
        }
        $quiet = 0
        $d = $act[0]
        $desc = Describe-Window $d
        $sig = ($desc -replace 'hwnd=\d+', '')
        if ($sig -eq $lastSig) { $same++ } else { $same = 0; $lastSig = $sig }
        if ($same -eq 0) {
            $n++
            $shot = "${PH}_${tag}_d$n"; [void](Shot $shot $d); $r.Shots += $shot
            $full = Describe-Window $d -Uia
            Log "OPDLG $tag #$n : $full"
            $r.Dialogs += ($full.Substring(0, [Math]::Min(1500, $full.Length)))
        }
        if ([Win]::Class($d) -eq 'OperationStatusWindow' -or (([Win]::Class($d) -eq '#32770') -and -not ($desc -match '\[Button'))) {
            # Windows shell (IFileOperation/SHFileOperation) DirectUI dialog: only UIA works
            $ut = Uia-Names $d 200
            if ($same -eq 0) { $r.Notes += 'SHELL DIALOG: ' + (Esc (($ut -split "`r?`n" | Where-Object { $_ -match "ControlType\.(Text|Pane)" } | Select-Object -First 6) -join ' / ')) }
            if ($ut -match '(trvale|permanently)') {
                [void](Uia-Invoke $d '(pro v.echny|for all)' -Toggle)
                if (Uia-Invoke $d '^(Ano|Yes)$') { if ($same -eq 0) { $r.Notes += 'shell: trvale smazat (polozky prilis dlouhe pro kos) -> Ano' } }
            } elseif (-not (Uia-Invoke $d '^(P.esko.it|Skip|Ano|Yes|Pokra.ovat|Continue|Nahradit soubor|Replace the file)')) {
                [void](Uia-Invoke $d '^(Zru.it|Storno|Cancel|Zav..t|Close|OK)$')
            }
            if ($same -ge 6) { $r.Notes += "Shell dialog nereaguje"; [Win]::Close($d) }
            Start-Sleep -Milliseconds 700; continue
        }
        $isErr = ($desc -match $ErrRx) -or ((Btn $d '^&?(P.esko.it|Skip|Opakovat|Retry)') -ne [IntPtr]::Zero)
        if ($isErr) {
            if ($same -eq 0) { $r.Errors += (([Win]::Text($d)) + ' :: ' + (($desc -split "`n" | Where-Object { $_ -match "\[Static" } | ForEach-Object { $_.Trim() }) -join ' / ')) }
            if ($n -gt 40) { if (-not (Click-Button $d '^&?(P.esko.it v.e|Skip all|Storno|Zru.it|Cancel)')) { Click-Id $d 2 } }
            elseif (-not (Click-Button $d '^&?(P.esko.it|Skip)$')) { if (-not (Click-Button $d '^&?(OK|Zav..t|Close)$')) { if (-not (Click-Button $d '^&?(Storno|Zru.it|Cancel)$')) { Click-Id $d 2 } } }
        } elseif ((Btn $d '^&?(Ano|Yes)') -ne [IntPtr]::Zero -or (Btn $d '(V.e|All|P.epsat|Overwrite)') -ne [IntPtr]::Zero) {
            if (-not (Click-Button $d '^&?(Ano pro v.e|Yes to all|V.e|All|P.epsat v.e|Overwrite all)')) { [void](Click-Button $d '^&?(Ano|Yes)') }
        } else {
            if ($r.Errors.Count -gt 0 -and (Btn $d '^&?(Storno|Cancel|Zru.it)$') -ne [IntPtr]::Zero) { $r.Notes += "po chybe se vratil dialog '$(Esc ([Win]::RawTitle($d)))' -> Storno"; [void](Click-Button $d '^&?(Storno|Cancel|Zru.it)$') }
            elseif ($same -ge 2) { if (-not (Click-Button $d '^&?(OK|Zav..t|Close)$')) { Click-Id $d 1 } }
        }
        if ($same -ge 6) { $r.Notes += "Dialog nereaguje na kliknuti: $([Win]::Text($d))"; [Win]::Close($d) }
        Start-Sleep -Milliseconds 700
    }
    if ($sw.Elapsed.TotalSeconds -ge $maxSec) { $r.Notes += "TIMEOUT $maxSec s"; Log "TIMEOUT $tag" }
}
# Opens the operation dialog by command id, lets $fill configure it, confirms (IDOK) and watches.
function Do-Op($app, $r, [int]$cmdId, [string]$tag, [scriptblock]$fill = $null, [int]$maxSec = 180) {
    $known = @(Get-Dialogs $app)
    Cmd $app $cmdId
    $d = Wait-NewWindow $app $known 10
    if ($d -eq [IntPtr]::Zero) { $r.Notes += 'Po prikazu se neobjevil zadny dialog'; Log "NO DIALOG after $cmdId"; Watch-Op $app $r $tag 20; return }
    Start-Sleep -Milliseconds 400
    $shot = "${PH}_${tag}_dlg"; [void](Shot $shot $d); $r.Shots += $shot
    $full = Describe-Window $d -Uia; Log "OPDIALOG $tag : $full"; $r.Dialogs += $full.Substring(0, [Math]::Min(2000, $full.Length))
    if ($fill) { & $fill $d }
    if ([Win]::IsWindow($d)) { Click-Id $d 1 }
    Start-Sleep -Milliseconds 500
    Watch-Op $app $r $tag $maxSec
}
function Verify([string]$root, [string]$only, [string]$manifest = "$TD\_manifest.csv", [string]$tag) {
    $csv = "$Out\verify\${PH}_${tag}.csv"
    New-Item -ItemType Directory -Force "$Out\verify" | Out-Null
    if ($only) { & powershell -NoProfile -ExecutionPolicy Bypass -File $MK -Verify -Root $root -Manifest $manifest -Only $only -ReportCsv $csv *> "$Out\verify\${PH}_${tag}.log" }
    else { & powershell -NoProfile -ExecutionPolicy Bypass -File $MK -Verify -Root $root -Manifest $manifest -ReportCsv $csv *> "$Out\verify\${PH}_${tag}.log" }
    if (-not (Test-Path $csv)) { return @{ Summary = 'VERIFY-FAILED'; Bad = @() } }
    $rows = @(Import-Csv $csv -Encoding UTF8)
    $sum = ($rows | Group-Object Status | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Count)" }) -join ' '
    $bad = @($rows | Where-Object { $_.Status -ne 'OK' } | ForEach-Object { "$($_.Status) $($_.RelPath) $($_.Detail) $($_.LeafHex)" })
    @{ Summary = $sum; Bad = $bad; Ok = (@($rows | Where-Object { $_.Status -ne 'OK' }).Count -eq 0) }
}
function Classify($r, $diskOkRaw) {
    $diskOk = [bool]$diskOkRaw
    if (-not $r.Alive) { $r.Auto = 'PAD'; return }
    if ($r.Notes -match 'not responding|TIMEOUT') { $hang = $true } else { $hang = $false }
    if ($diskOk -and $r.Errors.Count -eq 0) { $r.Auto = 'OK' }
    elseif ($diskOk) { $r.Auto = 'OK_S_HLASENIM' }
    elseif ($r.Errors.Count -gt 0) { $r.Auto = 'CHYBA_HLASENA' }
    else { $r.Auto = 'TICHA_CHYBA' }
    if ($hang -and -not $diskOk) { $r.Auto += '+ZAMRZNUTI?' }
}
function Finish($app, $r, [datetime]$t0, [string]$tag) {
    $script:StableRoots = $null
    if ($app.StartNotes -and $tag -notlike 'browse*') { $r.Notes += $app.StartNotes }
    if ($app.P.HasExited) { $r.Alive = $false } else { ShotApp "${PH}_${tag}_end" $app; $r.Shots += "${PH}_${tag}_end" }
    $r.Close = Stop-App $app
    $r.Crash = Get-CrashEvents $t0
    if ($r.Crash.Count -gt 0) { $r.Notes += 'Udalost v Application logu (pad/hang)' }
    $r.Sec = [int]((Get-Date) - $t0).TotalSeconds
}
function Names-Of([string]$dir) { @([LP]::Names($dir)) }

# ------------------------------------------------------------------ tests
$T = [ordered]@{}

# B1/B20: browse each category, names as seen by app (select all + copy names), screenshot
$T['browse'] = {
    foreach ($cat in 'u', 'n', 'w', 's', 'c', 'b', 't', 'lf') {
        $t0 = Get-Date; $r = New-Result "browse_$cat" 'prochazeni + kopirovani jmen do schranky' "C:\T\$cat"
        $app = Launch "$TD\$cat" 'C:\' "browse_$cat"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Alive = -not $app.P.HasExited; $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        $r.Clip = 'path=' + (Esc (Panel-Path $app))
        $r.Notes += $app.StartNotes
        $real = @(Names-Of "$TD\$cat")
        $appNames = @(Names-InPanel $app $real.Count)
        SelectAll $app; $drop = @(Clip-Files $app)
        $dropNames = @($drop | ForEach-Object { Split-Path $_ -Leaf })
        $dmiss = @($real | Where-Object { $dropNames -cnotcontains $_ })
        $r.Notes += "Ctrl+C (CF_HDROP) polozek=$($drop.Count) chybi/lisi=$($dmiss.Count)"
        $r.Notes += @($drop | Where-Object { -not [LP]::Exists($_) } | Select-Object -First 10 | ForEach-Object { 'HDROP neexistuje: ' + (Esc $_) })
        $missing = @($real | Where-Object { $appNames -cnotcontains $_ }); $extra = @($appNames | Where-Object { $real -cnotcontains $_ })
        $r.Verify = "real=$($real.Count) app=$($appNames.Count) missing=$($missing.Count) extra=$($extra.Count)"
        $r.Notes += @($missing | Select-Object -First 30 | ForEach-Object { 'CHYBI/LISI: ' + (Esc $_) })
        $r.Notes += @($extra | Select-Object -First 30 | ForEach-Object { 'APP-JMENO: ' + (Esc $_) })
        Finish $app $r $t0 "browse_$cat"
        Classify $r ($missing.Count -eq 0 -and $extra.Count -eq 0 -and $appNames.Count -gt 0)
        Save-Result $r
    }
}
# command line with Unicode path
$T['cmdline'] = {
    foreach ($rel in (U 'u\\\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0'), (U 'u\\\uD83D\uDCC1\uD83D\uDE00'), (U 'u\\P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy'), 'ld\L250') {
        $t0 = Get-Date; $r = New-Result "cmdline_$(Esc $rel)" 'parametr -L s cestou' "$TD\$rel"
        $target = "$TD\$rel"
        if ($rel -eq 'ld\L250') { $target = $TD + '\' + ($rel) ; $target = [LP]::Tree("$TD\ld\L250", $false) | Where-Object { $_.Dir -and $_.FullLen -eq 250 } | ForEach-Object { "$TD\ld\L250\$($_.Rel)" } | Select-Object -First 1 }
        $app = Launch $target 'C:\' 'cmdline'
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; $r.Alive = -not $app.P.HasExited; Save-Result $r; continue }
        $p = Panel-Path $app
        $r.Clip = Esc $p
        $r.Verify = "ocekavano=$(Esc $target)"
        Finish $app $r $t0 'cmdline'
        Classify $r ($p -ceq $target)
        Save-Result $r
    }
}
# B1 deep + B20 + B12: dive into long chains with Enter, verify path after each level, copy full name, view final file
$T['deep'] = {
    $chains = @(@('ld\L300', 'ld300'), @('ld\L1000', 'ld1000'), @('lp\L300', 'lp300'), @('lp\L1000', 'lp1000'), @('lp\L32000', 'lp32000'), @('lu\L300', 'lu300'), @('dp', 'dp150'))
    foreach ($c in $chains) {
        $t0 = Get-Date; $r = New-Result "deep_$($c[1])" 'vstup do hlubokeho adresare (Enter), cesta do schranky, F3 na konci' "$TD\$($c[0])"
        $start = "$TD\$($c[0])"
        if (-not [LP]::Exists($start)) { $r.Auto = 'NELZE (data chybi)'; Save-Result $r; continue }
        $app = Launch $start 'C:\' "deep_$($c[1])"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        $cur = $start; $lvl = 0; $okPath = $true; $maxOk = $cur.Length
        while ($true) {
            $kids = @(Names-Of $cur)
            $sub = @($kids | Where-Object { [LP]::IsDir("$cur\$_") })
            if ($sub.Count -ne 1) { break }
            $known = @(Get-Dialogs $app)
            Focus-First $app; Key $app.Left $VK.RETURN 350
            $lvl++
            $exp = "$cur\$($sub[0])"
            $nextSub = @(Names-Of $exp | Where-Object { [LP]::IsDir("$exp\$_") })
            $check = ($lvl -le 12) -or ($lvl % 10 -eq 0) -or ($nextSub.Count -ne 1)
            if (-not $check) { if ((Get-Dialogs $app).Count -gt 0) { $check = $true } else { $cur = $exp; continue } }
            $nd = Wait-NewWindow $app $known 0.4
            if ($nd -ne [IntPtr]::Zero) { Watch-Op $app $r "deep_$($c[1])_L$lvl" 20 }
            $p = Panel-Path $app
            if ($p -cne $exp) { $okPath = $false; $r.Notes += "Uroven $lvl (delka $($exp.Length)): panel ukazuje '$(Esc $p)' (delka $($p.Length))"; break }
            $cur = $exp; $maxOk = $cur.Length
            if ($app.P.HasExited) { break }
        }
        $r.Verify = "urovni=$lvl dosazena_delka=$maxOk"
        [void](Shot "${PH}_deep_$($c[1])_panel" $app.Main); $r.Shots += "${PH}_deep_$($c[1])_panel"
        if ($okPath -and -not $app.P.HasExited) {
            $files = @(Names-Of $cur | Where-Object { -not [LP]::IsDir("$cur\$_") })
            if ($files.Count -gt 0) {
                Focus-First $app
                $fn = Focused-FullName $app; $expF = "$cur\$($files[0])"
                $r.Clip = "fullname_ok=$($fn -ceq $expF) len=$($expF.Length)"
                if ($fn -cne $expF) { $okPath = $false; $r.Notes += "CopyFullName: '$(Esc $fn)'" }
                # viewer
                $known = @(Get-Dialogs $app)
                Cmd $app $CM.VIEW
                $vw = Wait-NewWindow $app $known 8
                if ($vw -ne [IntPtr]::Zero) {
                    Start-Sleep 2
                    $vt = [Win]::Text($vw); [void](Shot "${PH}_deep_$($c[1])_view" $vw); $r.Shots += "${PH}_deep_$($c[1])_view"
                    $r.Notes += "F3 okno: class=$([Win]::Class($vw)) title='$(Esc $vt)'"
                    if ($desc = Describe-Window $vw) { if ($desc -match $ErrRx -and [Win]::Class($vw) -eq '#32770') { $r.Errors += "F3: $vt"; Log "VIEWERR $desc" } }
                    [Win]::Close($vw); Start-Sleep 1
                    Watch-Op $app $r "deep_$($c[1])_viewclose" 10
                } else { $r.Notes += 'F3: zadne okno' }
            }
        }
        Finish $app $r $t0 "deep_$($c[1])"
        Classify $r $okPath
        Save-Result $r
    }
}
# B3/B4/B5: copy/move groups
function CopyMove([string]$op, [string]$grp, [string[]]$cats, [string]$dstRoot) {
    $t0 = Get-Date; $r = New-Result "${op}_${grp}_$($dstRoot.Substring(0,1))" "$op skupiny kategorii" ($cats -join ',')
    Fresh 'C:\A'; Fresh $dstRoot
    foreach ($c in $cats) { Clone $c 'C:\A' }
    $before = [LP]::CountItems('C:\A')
    $app = Launch 'C:\A' $dstRoot "${op}_$grp"
    if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; return }
    SelectAll $app
    $id = if ($op -eq 'copy') { $CM.COPY } else { $CM.MOVE }
    Do-Op $app $r $id "${op}_${grp}" { param($d) } 600
    Finish $app $r $t0 "${op}_$grp"
    $v = Verify $dstRoot ($cats -join ',') -tag "${op}_${grp}_$($dstRoot.Substring(0,1))"
    $r.Verify = $v.Summary; $r.Notes += @($v.Bad | Select-Object -First 60)
    $ok = $v.Ok
    if ($op -eq 'move') { $left = [LP]::CountItems('C:\A'); $r.Notes += "zdroj po presunu: $left polozek (pred: $before)"; if ($left -ne 0) { $ok = $false } }
    Classify $r $ok
    Save-Result $r
}
$G1 = @('u', 'n', 'w', 's', 'c', 'b', 't', 'z')
$G2 = @('lf', 'ld', 'lp', 'lu', 'dp')
$T['copy'] = { CopyMove 'copy' 'unicode' $G1 'C:\B'; CopyMove 'copy' 'long' $G2 'C:\B' }
$T['move'] = { CopyMove 'move' 'unicode' $G1 'C:\B'; CopyMove 'move' 'long' $G2 'C:\B' }
$T['xdisk'] = { if (Test-Path V:\) { CopyMove 'copy' 'unicode' $G1 'V:\B'; CopyMove 'copy' 'long' $G2 'V:\B'; CopyMove 'move' 'unicode' $G1 'V:\B'; CopyMove 'move' 'long' $G2 'V:\B' } else { $r = New-Result 'xdisk' 'kopie mezi disky' ''; $r.Auto = 'NELZE (neni V:)'; Save-Result $r } }
# B6/B7: delete
$T['delete'] = {
    foreach ($g in @(@('unicode', $G1), @('long', $G2))) {
        $t0 = Get-Date; $r = New-Result "delete_$($g[0])" 'mazani (vychozi rezim F8)' ($g[1] -join ',')
        Fresh 'C:\A'; foreach ($c in $g[1]) { Clone $c 'C:\A' }
        $rb0 = @((New-Object -ComObject Shell.Application).NameSpace(10).Items()).Count
        $app = Launch 'C:\A' 'C:\' "delete_$($g[0])"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        SelectAll $app
        $script:StableRoots = @('C:\A'); $script:LastStableSig = ''
        $known = @(Get-Dialogs $app); Cmd $app $CM.DELETE
        $d = Wait-NewWindow $app $known 10
        if ($d -ne [IntPtr]::Zero) { [void](Shot "${PH}_delete_$($g[0])_confirm" $d); $r.Dialogs += (Describe-Window $d -Uia); if (-not (Click-Button $d '^&?(Ano|Yes|OK|Odstranit|Delete)')) { Click-Id $d 1 } }
        Watch-Op $app $r "delete_$($g[0])" 600
        Finish $app $r $t0 "delete_$($g[0])"
        $left = @([LP]::Tree('C:\A', $false))
        $rb1 = @((New-Object -ComObject Shell.Application).NameSpace(10).Items()).Count
        $r.Verify = "zbyva=$($left.Count) kos_pred=$rb0 kos_po=$rb1"
        $r.Notes += @($left | Select-Object -First 40 | ForEach-Object { 'ZUSTALO: ' + (Esc $_.Rel) + " (len $($_.FullLen))" })
        Classify $r ($left.Count -eq 0)
        Save-Result $r
    }
}
# B2: rename
$T['rename'] = {
    $cases = @(
        @('u', (U 'P\u0159\u00edli\u0161 \u017elu\u0165ou\u010dk\u00fd k\u016f\u0148 \u00fap\u011bl \u010f\u00e1belsk\u00e9 \u00f3dy.txt'), (U 'P\u0159ejmenov\u00e1no_\u65e5\u672c\u8a9e_\uD83D\uDE00_\uD835\uDD18.txt'), 'cs->mix'),
        @('u', (U '\uD83D\uDCC1\uD83D\uDE00.txt'), (U '\u0416\u03a9_\u4e2d\u6587_\uD83C\uDDE8\uD83C\uDDFF.txt'), 'emoji->mix'),
        @('n', (U 'caf\u00e9.txt'), (U 'cafe\u0301_nfd_new.txt'), 'nfc->nfd')
    )
    $i = 0
    foreach ($c in $cases) {
        $i++; $t0 = Get-Date; $r = New-Result "rename_$($c[3])" 'rychle prejmenovani F2' (Esc $c[1])
        Fresh "C:\A\r$i"; [void][LP]::CopyTree("$TD\$($c[0])\$($c[1])", "C:\A\r$i\$($c[1])")
        $app = Launch "C:\A\r$i" 'C:\' "rename_$i"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Focus-First $app
        $newName = $c[2]
        Do-Op $app $r $CM.RENAME "rename_$i" { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { $script:rt = Set-Text $e $newName; if (-not $script:rt) { $r.Notes += "Editacni pole nevratilo presny text (ANSI ovladac?)" } } else { $r.Notes += 'Nenalezeno editacni pole' } } 30
        Finish $app $r $t0 "rename_$i"
        $names = @(Names-Of "C:\A\r$i")
        $r.Verify = 'na disku: ' + (($names | ForEach-Object { Esc $_ }) -join ' | ')
        Classify $r (($names.Count -eq 1) -and ($names[0] -ceq $newName))
        Save-Result $r
    }
    # rename deep inside long path (lp\L300 file) via Enter chain
    $t0 = Get-Date; $r = New-Result 'rename_lp300' 'F2 v adresari > 260' 'lp\L300'
    Fresh 'C:\A'; Clone 'lp\L300' 'C:\A'
    $app = Launch 'C:\A\lp\L300' 'C:\' 'rename_lp'
    if ($app.Main -ne [IntPtr]::Zero) {
        $cur = 'C:\A\lp\L300'
        $cur = Dive $app $cur
        $r.Notes += "panel: $(Esc (Panel-Path $app)) (ocekavano delka $($cur.Length))"
        Focus-First $app
        $old = @(Names-Of $cur)[0]; $newName = (U 'ren_\u65e5\u672c\u8a9e_') + $old
        Do-Op $app $r $CM.RENAME 'rename_lp' { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e $newName) } } 30
        Finish $app $r $t0 'rename_lp'
        $names = @(Names-Of $cur)
        $r.Verify = "delka=$(($cur + '\' + $newName).Length) na disku: " + (($names | ForEach-Object { Esc $_ }) -join ' | ')
        Classify $r (($names.Count -eq 1) -and ($names[0] -ceq $newName))
    } else { $r.Auto = 'NESPUSTENO' }
    Save-Result $r
}
# B8: create directory
$T['mkdir'] = {
    Fresh 'C:\A'; Clone 'ld\L250' 'C:\A'; Clone 'lp\L1000' 'C:\A'
    $d250 = [LP]::Tree('C:\A\ld\L250', $false) | Where-Object { $_.Dir -and $_.FullLen -eq 250 } | ForEach-Object { "C:\A\ld\L250\$($_.Rel)" } | Select-Object -First 1
    foreach ($c in @(@('mkdir_250', $d250, (U 'nov\u00fd_\u65e5\u672c\u8a9e_adres\u00e1\u0159'), $false), @('mkdir_unicode_short', 'C:\A', (U 'Nov\u00fd \u65e5\u672c\u8a9e \uD83D\uDE00 \u0416'), $false), @('mkdir_lp1000', 'C:\A\lp\L1000', 'x_nested_dir', $true))) {
        $t0 = Get-Date; $r = New-Result $c[0] 'F7 vytvoreni adresare' "$(Esc $c[1]) + $(Esc $c[2])"
        $app = Launch $c[1] 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        $cur = $c[1]
        if ($c[3]) { $cur = Dive $app $cur; $r.Notes += "panel: delka $((Panel-Path $app).Length) ocekavano $($cur.Length)" }
        $nm = $c[2]
        Do-Op $app $r $CM.CREATEDIR $c[0] { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e $nm) } } 30
        Finish $app $r $t0 $c[0]
        $target = "$cur\$nm"
        $r.Verify = "existuje=$([LP]::IsDir($target)) delka=$($target.Length)"
        if (-not [LP]::IsDir($target)) { $r.Notes += 'obsah: ' + ((Names-Of $cur | ForEach-Object { Esc $_ }) -join ' | ') }
        Classify $r ([LP]::IsDir($target))
        Save-Result $r
    }
}
# B12 viewer on Unicode name/content
$T['view'] = {
    $files = @('t\utf8_bom.txt', 't\utf16le.txt', 't\cp1250.txt', (U 't\\hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt'), (U 'u\\\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0.txt'), ('c\' + ((U '\u65e5\u672c\u8a9e') * 85).Substring(0, 251) + '.txt'))
    $i = 0
    foreach ($f in $files) {
        $i++; $t0 = Get-Date; $r = New-Result "view_$i" 'F3 interni viewer' (Esc $f)
        $src = "$TD\$f"; if (-not [LP]::Exists($src)) { $r.Auto = 'NELZE (data chybi)'; $r.Notes += (Esc $src); Save-Result $r; continue }
        Fresh "C:\A\v$i"; $leaf = Split-Path $f -Leaf; [void][LP]::CopyTree($src, "C:\A\v$i\$leaf")
        $app = Launch "C:\A\v$i" 'C:\' "view_$i"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Focus-First $app
        $known = @(Get-Dialogs $app); Cmd $app $CM.VIEW
        $vw = Wait-NewWindow $app $known 8
        $ok = $false; $cOk = $null
        if ($vw -ne [IntPtr]::Zero) {
            Start-Sleep 2; $vt = [Win]::RawTitle($vw); $vtm = [Win]::Text($vw)
            [void](Shot "${PH}_view_$i" $vw); $r.Shots += "${PH}_view_$i"
            $r.Notes += "okno class=$([Win]::Class($vw)) unicodeWnd=$([Win]::IsWindowUnicode($vw)) title='$(Esc $vt)'"
            if ($vtm -cne $vt) { $r.Notes += "WM_GETTEXT titulku je ztratovy: '$(Esc $vtm)'" }
            # content: select all + copy to clipboard in viewer, compare with decoded file text
            Clear-Clip; [void][Win]::Post($vw, 0x111, 6066, 0); Start-Sleep -Milliseconds 500; [void][Win]::Post($vw, 0x111, 6062, 0); Start-Sleep 1
            $vc = Get-Clip
            $bytes = [LP]::ReadBytes("C:\A\v$i\$leaf"); $exp = $null
            if ($bytes.Length -ge 3 -and $bytes[0] -eq 0xEF -and $bytes[1] -eq 0xBB) { $exp = [Text.Encoding]::UTF8.GetString($bytes, 3, $bytes.Length - 3) }
            elseif ($bytes.Length -ge 2 -and $bytes[0] -eq 0xFF -and $bytes[1] -eq 0xFE) { $exp = [Text.Encoding]::Unicode.GetString($bytes, 2, $bytes.Length - 2) }
            elseif ($leaf -like 'cp1250*') { $exp = [Text.Encoding]::GetEncoding(1250).GetString($bytes) }
            else { $exp = [Text.Encoding]::UTF8.GetString($bytes) }
            $norm = { param($x) if ($null -eq $x) { '' } else { ($x -replace "`r`n", "`n").TrimEnd("`n", "`r", ' ', [char]0) } }
            $cOk = ((& $norm $vc) -ceq (& $norm $exp))
            $r.Clip = "obsah schranky z vieweru shodny s dekodovanym souborem: $cOk; viewer='$(Esc ((& $norm $vc).Substring(0, [Math]::Min(160, (& $norm $vc).Length))))'"
            if (-not $cOk) { $r.Notes += "ocekavano='$(Esc ((& $norm $exp).Substring(0, [Math]::Min(160, (& $norm $exp).Length))))'" }
            $ok = ($vt.Contains($leaf)) -and ([Win]::Class($vw) -ne '#32770')
            if ([Win]::Class($vw) -eq '#32770') { $r.Errors += (Describe-Window $vw) }
            [Win]::Close($vw); Start-Sleep 1
        } else { $r.Notes += 'zadne okno vieweru' }
        Finish $app $r $t0 "view_$i"
        $r.Verify = "titulek obsahuje presne jmeno: $ok; obsah: $cOk"
        $ok = $ok -and ($cOk -eq $true)
        Classify $r $ok
        Save-Result $r
    }
}
# B9/B10 find
function Find-Test([string]$id, [string]$named, [string]$containing, [string]$lookIn, [string[]]$expect) {
    $t0 = Get-Date; $r = New-Result $id 'Alt+F7 hledani' ("jmeno='$(Esc $named)' obsah='$(Esc $containing)' v $lookIn")
    $app = Launch $lookIn 'C:\' $id
    if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; return }
    $known = @(Get-Dialogs $app); Cmd $app $CM.FIND
    $fd = Wait-NewWindow $app $known 10
    if ($fd -eq [IntPtr]::Zero) { $r.Notes += 'Find dialog se neotevrel'; Finish $app $r $t0 $id; Classify $r $false; Save-Result $r; return }
    Start-Sleep 1
    $nm = [Win]::GetDlgItem($fd, 2505); $li = [Win]::GetDlgItem($fd, 2501); $sub = [Win]::GetDlgItem($fd, 2503); $cont = [Win]::GetDlgItem($fd, 2504)
    $r.Notes += "Named roundtrip=$(Set-Text $nm $named) LookIn roundtrip=$(Set-Text $li $lookIn)"
    if ([Win]::Send($sub, 0x00F0, 0, 0) -ne 1) { [Win]::ClickBm($sub); Start-Sleep -Milliseconds 300 }
    if ($containing) {
        # find the "search file content" checkbox by text
        $g = Find-Child $fd 'Button' '(obsah|content)'
        if ($g -ne [IntPtr]::Zero -and [Win]::Send($g, 0x00F0, 0, 0) -ne 1) { [Win]::ClickBm($g); Start-Sleep -Milliseconds 500 }
        $r.Notes += "Containing roundtrip=$(Set-Text $cont $containing)"
    }
    [void](Shot "${PH}_${id}_setup" $fd); $r.Shots += "${PH}_${id}_setup"
    Click-Id $fd 1
    Start-Sleep 2
    # wait until search finished: Find Now button (IDOK) text stable and no progress, max 120 s
    $okb = [Win]::GetDlgItem($fd, 1); $t1 = Get-Date
    [void](Wait-Until { $txt = [Win]::Text($okb); ($txt -notmatch 'Stop|Zastav') } 180 500)
    $r.Notes += "hledani trvalo ~$([int]((Get-Date)-$t1).TotalSeconds) s"
    Start-Sleep 1
    foreach ($d in Get-Dialogs $app) { if ($d -ne $fd -and $known -notcontains $d) { $x = Describe-Window $d; Log "FIND extra dlg: $x"; if ($x -match $ErrRx) { $r.Errors += $x }; [void](Shot "${PH}_${id}_extra" $d) } }
    [void](Shot "${PH}_$id" $fd); $r.Shots += "${PH}_$id"
    $foundTxt = [Win]::Text((Find-Child $fd 'Static' '\(\d+\)'))
    $lv = [Win]::GetDlgItem($fd, 2510); if ($lv -eq [IntPtr]::Zero) { $lv = Find-Child $fd 'SysListView32' }
    $rows = @(); if ($lv -ne [IntPtr]::Zero) { $rows = @([Win]::LvItems($lv, 2, 5000)) }
    $hits = @($rows | ForEach-Object { ($_ -split "`t")[0] })
    $r.Notes += "radku ve vysledcich: $($rows.Count)"
    $r.Notes += @($rows | Select-Object -First 5 | ForEach-Object { 'ROW: ' + (Esc $_) })
    $r.Clip = "nalezeno-label='$(Esc $foundTxt)' polozek=$($hits.Count)"
    $miss = @($expect | Where-Object { $e = $_; -not ($hits | Where-Object { $_ -ceq $e }) })
    $r.Verify = "ocekavano=$($expect.Count) nalezeno=$($hits.Count) chybi=$($miss.Count)"
    $r.Notes += @($miss | Select-Object -First 20 | ForEach-Object { 'NENALEZENO: ' + (Esc $_) })
    $r.Notes += @($hits | Select-Object -First 40 | ForEach-Object { 'HIT: ' + (Esc $_) })
    [Win]::Close($fd); Start-Sleep 1
    Finish $app $r $t0 $id
    Classify $r ($miss.Count -eq 0 -and $expect.Count -gt 0)
    Save-Result $r
}
$T['find'] = {
    $man = @(Import-Csv "$TD\_manifest.csv" -Encoding UTF8)
    function Leafs($pred) { @($man | Where-Object $pred | ForEach-Object { Split-Path $_.RelPath -Leaf } | Sort-Object -Unique) }
    $ja = U '\u65e5\u672c\u8a9e'; $zl = U '\u017elu\u0165'; $em = U '\uD83D\uDE00'
    Find-Test 'find_name_ja' "*$ja*" '' $TD (Leafs { (Split-Path $_.RelPath -Leaf).Contains($ja) })
    Find-Test 'find_name_zlut' "*$zl*" '' $TD (Leafs { (Split-Path $_.RelPath -Leaf).Contains($zl) })
    Find-Test 'find_name_emoji' "*$em*" '' $TD (Leafs { (Split-Path $_.RelPath -Leaf).Contains($em) })
    Find-Test 'find_name_cafe' 'caf*' '' "$TD\n" (Leafs { $_.RelPath -like 'n\caf*' })
    Find-Test 'find_name_F32000' 'F32000_*' '' "$TD\lp" (Leafs { (Split-Path $_.RelPath -Leaf) -like 'F32000_*' })
    Find-Test 'find_name_F1000' 'F1000_*' '' "$TD\lp" (Leafs { (Split-Path $_.RelPath -Leaf) -like 'F1000_*' })
    Find-Test 'find_content_ascii' '*.txt' 'NEEDLE_ASCII_42' "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt', 'cp1250.txt', 'cp1251.txt', 'cp932.txt', (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt'))
    Find-Test 'find_content_zlut' '*.txt' (U '\u017elu\u0165ou\u010dk\u00fd') "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt')
    Find-Test 'find_content_ja' '*.txt' (U '\u65e5\u672c\u8a9e\u30c6\u30ad\u30b9\u30c8') "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt')
}
# B11 occupied space (Alt+F10) on selection of all categories
$T['size'] = {
    foreach ($c in @(@('size_all', $TD), @('size_long', "$TD\lp"))) {
        $t0 = Get-Date; $r = New-Result $c[0] 'Alt+F10 vypocet obsazeneho mista' $c[1]
        $tree = [LP]::Tree($c[1], $false); $files = @($tree | Where-Object { -not $_.Dir }); $dirs = @($tree | Where-Object { $_.Dir })
        $bytes = ($files | Measure-Object Size -Sum).Sum
        $app = Launch $c[1] 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        SelectAll $app
        $known = @(Get-Dialogs $app); $tS = Get-Date; Cmd $app $CM.OCCUPIED
        $d = Wait-NewWindow $app $known 30
        $txt = ''
        if ($d -ne [IntPtr]::Zero) {
            [void](Wait-Until { -not (Is-Progress $d) -or -not [Win]::IsWindow($d) } 120)
            Start-Sleep 1
            $all = @(Get-Dialogs $app | Where-Object { $known -notcontains $_ })
            foreach ($x in $all) { $txt += (Describe-Window $x -Uia); [void](Shot "${PH}_$($c[0])" $x); $r.Shots += "${PH}_$($c[0])" }
            $r.Notes += "doba ~$([int]((Get-Date)-$tS).TotalMilliseconds) ms"
            Log "SIZE: $txt"
            foreach ($x in $all) { if ($x -match $ErrRx) {} ; Click-Id $x 1 }
        } else { $r.Notes += 'zadny dialog' }
        Watch-Op $app $r $c[0] 20
        Finish $app $r $t0 $c[0]
        $fmt = '{0:N0}' -f $bytes; $fmt2 = $fmt -replace '\s', ' '; $digits = [string]$bytes
        $plain = ($txt -replace '[\s\u00a0\u202f,\.]', '')
        $hasBytes = $plain.Contains($digits)
        $hasFiles = $txt -match "(\b$($files.Count)\b)"; $hasDirs = $txt -match "(\b$($dirs.Count)\b)"
        $r.Verify = "ocekavano bajty=$bytes souboru=$($files.Count) adresaru=$($dirs.Count); v dialogu: bajty=$hasBytes soubory=$hasFiles adresare=$hasDirs"
        $r.Dialogs += $txt
        Classify $r ($hasBytes -and $hasFiles)
        Save-Result $r
    }
}
# B15/B16 zip
# extracts a zip with long-path-safe APIs (entries -> \\?\ paths); throws on invalid entry names
function Expand-ZipLP([string]$zip, [string]$dest) {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $za = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($e in $za.Entries) {
            $rel = $e.FullName -replace '/', '\'
            $full = "$dest\$rel"
            if ($rel.EndsWith('\')) { [LP]::MkDirs($full.TrimEnd('\')); continue }
            [LP]::MkDirs((Split-Path $full))
            $ms = New-Object IO.MemoryStream; $st = $e.Open(); $st.CopyTo($ms); $st.Dispose()
            [LP]::WriteBytes($full, $ms.ToArray())
        }
    } finally { $za.Dispose() }
}
$T['zip'] = {
    # pack
    foreach ($g in @(@('pack_unicode', @('u', 'n', 'c')), @('pack_long', @('lp\L300', 'lu\L300', 'lp\L1000')))) {
        $t0 = Get-Date; $r = New-Result $g[0] 'Alt+F5 zabalit do ZIP' ($g[1] -join ',')
        Fresh 'C:\A'; Fresh 'C:\B'; foreach ($c in $g[1]) { Clone $c 'C:\A' }
        $zip = "C:\B\$($g[0]).zip"
        $app = Launch 'C:\A' 'C:\B' $g[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        SelectAll $app
        Do-Op $app $r $CM.PACK $g[0] { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e $zip) } else { $r.Notes += 'pole pro jmeno archivu nenalezeno' } } 300
        Finish $app $r $t0 $g[0]
        $ok = $false
        if (Test-Path $zip) {
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            try {
                $za = [IO.Compression.ZipFile]::OpenRead($zip); $entries = @($za.Entries | ForEach-Object { $_.FullName -replace '/', '\' }); $za.Dispose()
                Fresh 'C:\X'; Expand-ZipLP $zip 'C:\X'
                $v = Verify 'C:\X' ($g[1] -join ',') -tag $g[0]
                $r.Verify = "zip entries=$($entries.Count); po rozbaleni (.NET): $($v.Summary)"; $r.Notes += @($v.Bad | Select-Object -First 40); $ok = $v.Ok
                $bad = @($entries | Where-Object { $_ -match '\?' }); if ($bad.Count) { $r.Notes += "polozky s '?': $($bad.Count)" }
            } catch { $r.Verify = "zip nelze cist/rozbalit: $_"; $r.Notes += @($entries | Select-Object -First 20 | ForEach-Object { 'ENTRY: ' + (Esc $_) }) }
        } else { $r.Verify = 'zip nevznikl' }
        Classify $r $ok
        Save-Result $r
    }
    # unpack
    foreach ($z in 'unicode', 'longpath', 'legacy_cp852') {
        $t0 = Get-Date; $id = "unpack_$z"; $r = New-Result $id 'Alt+F9 rozbalit ZIP' "z\$z.zip"
        Fresh 'C:\A'; Fresh 'C:\B'; [void][LP]::CopyTree("$TD\z\$z.zip", "C:\A\$z.zip")
        $app = Launch 'C:\A' 'C:\B' $id
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Focus-First $app
        Do-Op $app $r $CM.UNPACK $id { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e 'C:\B') } } 300
        Finish $app $r $t0 $id
        $v = Verify 'C:\B' '' "$TD\z\$z.zip.manifest.csv" -tag $id
        $r.Verify = $v.Summary; $r.Notes += @($v.Bad | Select-Object -First 40)
        Classify $r $v.Ok
        Save-Result $r
    }
}
# B14 compare directories
$T['compare'] = {
    Fresh 'C:\A'; Fresh 'C:\B'; Clone 'u' 'C:\A'; Clone 'u' 'C:\B'
    $victim = U '\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0.txt'
    [LP]::WriteText("C:\B\u\$victim", 'zmeneny obsah - different content, longer')
    $t0 = Get-Date; $r = New-Result 'compare_u' 'Ctrl+F10 porovnani adresaru (1 rozdil)' 'u vs. kopie s 1 zmenenym souborem'
    $app = Launch 'C:\A\u' 'C:\B\u' 'compare'
    if ($app.Main -ne [IntPtr]::Zero) {
        Do-Op $app $r $CM.COMPARE 'compare' { param($d) } 60
        $sel = @(Clip-Files $app | ForEach-Object { Split-Path $_ -Leaf })
        $r.Clip = 'vybrano v levem panelu (Ctrl+C): ' + (($sel | ForEach-Object { Esc $_ }) -join ' | ')
        Finish $app $r $t0 'compare'
        Classify $r (($sel.Count -eq 1) -and ($sel[0] -ceq $victim))
    } else { $r.Auto = 'NESPUSTENO' }
    Save-Result $r
}
# B24 configuration: Unicode current path persisted across restart
$T['config'] = {
    $t0 = Get-Date; $r = New-Result 'config_persist' 'ulozeni Unicode cesty panelu do konfigurace a obnova po restartu' 'u\<ja>'
    $p = "$TD\" + (U 'u\\\u65e5\u672c\u8a9e\u30d5\u30a9\u30eb\u30c0')
    # navigate there with Enter from C:\T\u (no command line), close, start w/o params
    $app = Launch "$TD\u" 'C:\' 'config1'
    if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; return }
    $names = @(Names-Of "$TD\u")
    # position of target among items: app sorts dirs first; use clipboard check while walking down
    Key $app.Left $VK.HOME; $found = $false
    for ($k = 0; $k -lt 40; $k++) { Key $app.Left $VK.DOWN 120; $fn = Focused-FullName $app; if ($fn -ceq $p) { $found = $true; break } }
    if ($found) { Key $app.Left $VK.RETURN 800 }
    $r.Notes += "nalezen kurzorem: $found; panel: $(Esc (Panel-Path $app))"
    $r.Close = Stop-App $app
    $app = Start-App $Exe '' 30 $MainClass
    if ($app.Main -ne [IntPtr]::Zero) { Place-Main $app; Start-Sleep 1; Boxes $app; $pp = Panel-Path $app; $r.Clip = 'po restartu: ' + (Esc $pp); [void](Shot "${PH}_config_restart" $app.Main); $r.Shots += "${PH}_config_restart" }
    Finish $app $r $t0 'config2'
    Classify $r ($found -and ($pp -ceq $p))
    Save-Result $r
}
# stability: 20k files directory, big tree size, startup time/memory
$T['stability'] = {
    if (-not [LP]::Exists('C:\BIG\flat')) { [LP]::CreateManyFiles('C:\BIG\flat', 20000, (U 'soubor_\u017elu\u0165_'), 10) }
    if (-not [LP]::Exists('C:\BIG\tree')) { for ($i = 0; $i -lt 200; $i++) { [LP]::CreateManyFiles("C:\BIG\tree\d$i\sub", 250, 'f', 100) } }
    # startup x3
    $t0 = Get-Date; $r = New-Result 'startup' 'cas startu a pamet (3x)' ''
    $times = @()
    for ($k = 0; $k -lt 3; $k++) { $a = Start-App $Exe '-L C:\ -R C:\' 30 $MainClass; $times += $a.StartMs; Start-Sleep 5; $a.P.Refresh(); $r.Notes += "start $k : $($a.StartMs) ms, WS=$([math]::Round($a.P.WorkingSet64/1MB,1)) MB, private=$([math]::Round($a.P.PrivateMemorySize64/1MB,1)) MB"; [void](Stop-App $a) }
    $r.Verify = "start ms: $($times -join ', ')"; $r.Crash = Get-CrashEvents $t0; $r.Auto = 'INFO'; Save-Result $r
    # 20k files
    $t0 = Get-Date; $r = New-Result 'flat20k' 'adresar s 20 000 soubory: otevreni, oznacit vse, Alt+F10' 'C:\BIG\flat'
    $a = Start-App $Exe '-L C:\ -R C:\' 30 $MainClass; Place-Main $a; Start-Sleep 1; Boxes $a
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $known = @(Get-Dialogs $a)
    # change dir by Enter is position dependent -> restart with param instead (measures load incl. startup)
    [void](Stop-App $a)
    $sw.Restart(); $a = Start-App $Exe '-L C:\BIG\flat -R C:\' 60 $MainClass; Place-Main $a; Boxes $a
    $ok = Wait-Until { (Panel-Path $a) -eq 'C:\BIG\flat' } 60 500
    $r.Notes += "start+nacteni 20k: $($sw.ElapsedMilliseconds) ms (panel ok=$ok)"
    $a.P.Refresh(); $r.Notes += "WS=$([math]::Round($a.P.WorkingSet64/1MB,1)) MB private=$([math]::Round($a.P.PrivateMemorySize64/1MB,1)) MB"
    [void](Shot "${PH}_flat20k" $a.Main); $r.Shots += "${PH}_flat20k"
    SelectAll $a; $known = @(Get-Dialogs $a); $sw.Restart(); Cmd $a $CM.OCCUPIED
    $d = Wait-NewWindow $a $known 60; if ($d -ne [IntPtr]::Zero) { [void](Wait-Until { -not (Is-Progress $d) -or -not [Win]::IsWindow($d) } 120); $r.Notes += "Alt+F10 20k: $($sw.ElapsedMilliseconds) ms"; foreach ($x in Get-Dialogs $a) { $r.Dialogs += (Describe-Window $x); [void](Shot "${PH}_flat20k_size" $x); Click-Id $x 1 } }
    $r.Alive = -not $a.P.HasExited; $r.Close = Stop-App $a; $r.Crash = Get-CrashEvents $t0; $r.Auto = if ($r.Alive) { 'INFO' } else { 'PAD' }; Save-Result $r
    # tree 50k
    $t0 = Get-Date; $r = New-Result 'tree50k' 'Alt+F10 na strome 200 adresaru x 250 souboru' 'C:\BIG\tree'
    $a = Start-App $Exe '-L C:\BIG\tree -R C:\' 30 $MainClass; Place-Main $a; Start-Sleep 1; Boxes $a
    SelectAll $a; $known = @(Get-Dialogs $a); $sw.Restart(); Cmd $a $CM.OCCUPIED
    $d = Wait-NewWindow $a $known 60; if ($d -ne [IntPtr]::Zero) { [void](Wait-Until { -not (Is-Progress $d) -or -not [Win]::IsWindow($d) } 300); $r.Notes += "Alt+F10 50k: $($sw.ElapsedMilliseconds) ms"; foreach ($x in Get-Dialogs $a) { $r.Dialogs += (Describe-Window $x); [void](Shot "${PH}_tree50k_size" $x); Click-Id $x 1 } }
    $r.Alive = -not $a.P.HasExited; $r.Close = Stop-App $a; $r.Crash = Get-CrashEvents $t0; $r.Auto = if ($r.Alive) { 'INFO' } else { 'PAD' }; Save-Result $r
}


# ---------------- targeted tests (A3 testplan section D)
function Deepest([string]$base) { $cur = $base; while ($true) { $sub = @(Names-Of $cur | Where-Object { [LP]::IsDir("$cur\$_") }); if ($sub.Count -ne 1) { break }; $cur = "$cur\$($sub[0])" }; $cur }
function Dive($app, [string]$start, [string]$stopAt = '') {
    $cur = $start
    while ($true) {
        if ($stopAt -and $cur -eq $stopAt) { break }
        $sub = @(Names-Of $cur | Where-Object { [LP]::IsDir("$cur\$_") }); if ($sub.Count -ne 1) { break }
        $exp = "$cur\$($sub[0])"; $ok = $false
        for ($try = 0; $try -lt 3 -and -not $ok; $try++) {
            Focus-First $app; Key $app.Left $VK.RETURN 600
            $pp = Panel-Path $app
            if ($pp -ceq $exp) { $ok = $true } elseif ($pp -cne $cur) { Log "DIVE neocekavana cesta: $(Esc $pp)"; break }
        }
        if (-not $ok) { Log "DIVE se zastavil v $(Esc $cur)"; break }
        $cur = $exp
    }
    $cur
}
# change directory via Shift+F7-like dialog (CM_LEFT_CHANGEDIR 863 / CM_RIGHT_CHANGEDIR 864), path set by WM_SETTEXT
function Go-Dir($app, $r, [string]$path, [string]$tag, [int]$cmdId = 863) {
    Do-Op $app $r $cmdId $tag { param($d) $e = Find-Child $d 'ComboBox|Edit'; if ($e -ne [IntPtr]::Zero) { $rt = Set-Text $e $path; if (-not $rt) { $r.Notes += 'ChangeDir pole nevratilo presny text' } } } 30
}
# DB3: change directory dialog with long ASCII / long Unicode paths
$T['chdir'] = {
    $cands = @(@('chdir_ld300', (Deepest "$TD\ld\L300")), @('chdir_ld1000', (Deepest "$TD\ld\L1000")), @('chdir_lu300', (Split-Path ([LP]::Tree("$TD\lu\L300", $false) | Where-Object { -not $_.Dir } | ForEach-Object { "$TD\lu\L300\$($_.Rel)" } | Select-Object -First 1))), @('chdir_b', ([LP]::Tree("$TD\b", $false) | Where-Object { $_.Dir } | ForEach-Object { "$TD\b\$($_.Rel)" } | Select-Object -First 1)))
    foreach ($c in $cands) {
        $t0 = Get-Date; $r = New-Result $c[0] 'Change Directory dialog (Shift+F7) s dlouhou cestou' ("delka=$($c[1].Length) utf8B=$([Text.Encoding]::UTF8.GetByteCount($c[1]))")
        $app = Launch 'C:\' 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Go-Dir $app $r $c[1] $c[0]
        Start-Sleep 1
        $p = if (-not $app.P.HasExited) { Panel-Path $app } else { '' }
        $r.Clip = "panel delka=$($p.Length) shoda=$($p -ceq $c[1])"
        Finish $app $r $t0 $c[0]
        Classify $r ($p -ceq $c[1])
        Save-Result $r
    }
}
# DB4: command line with very long path
$T['cmdlong'] = {
    foreach ($c in @(@('cmdline_ld300', (Deepest "$TD\ld\L300")), @('cmdline_ld1000', (Deepest "$TD\ld\L1000")))) {
        $t0 = Get-Date; $r = New-Result $c[0] 'parametr -L s cestou > 260' "delka=$($c[1].Length)"
        $app = Launch $c[1] 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Alive = -not $app.P.HasExited; $r.Auto = if ($r.Alive) { 'NESPUSTENO' } else { 'PAD' }; $r.Crash = Get-CrashEvents $t0; Save-Result $r; continue }
        $p = Panel-Path $app
        $r.Clip = "panel='$(Esc $p)' (delka $($p.Length))"
        Finish $app $r $t0 $c[0]
        Classify $r ($p -ceq $c[1])
        if (-not ($p -ceq $c[1]) -and $r.Auto -eq 'TICHA_CHYBA') { $r.Notes += 'pozn.: fork muze cestu odmitnout/zkratit – posoudit podle screenshotu' }
        Save-Result $r
    }
}
# DC1/DC2/DA1: delete to recycle bin of long items (UTF-8 > 260 B, path > 260, empty dir)
$T['recycle'] = {
    Fresh 'C:\A'; Clone 'b' 'C:\A'; Clone 'lp\L300' 'C:\A\r3'; Clone 'lp\L1000' 'C:\A\r1'; Clone 'ld\L300' 'C:\A'
    $bdir = @(Names-Of 'C:\A\b' | Where-Object { [LP]::IsDir("C:\A\b\$_") })[0]
    [LP]::MkDirs("C:\A\b\$bdir\" + (U '\u0410_empty_\u65e5'))   # empty dir inside b (UTF-8 long)
    $ld = Deepest 'C:\A\ld\L300'; [LP]::MkDirs("$ld\E_empty")
    [LP]::MkDirs('C:\A\o'); [LP]::WriteText('C:\A\o\' + (U '\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac_\u65e5\u672c_\uD83D\uDE00.txt'), 'x')
    [LP]::MkDirs('C:\A\o2\' + (U '\uD83D\uDCC1_\u0395\u03bb\u03bb_\u65e5\u672c'))
    $cases = @(
        @('recycle_b_file', "C:\A\b\$bdir", 1, 'soubor v b (UTF-16 kratka, UTF-8 > 260 B) – az po adresari', "C:\A\b\$bdir"),
        @('recycle_b_emptydir', "C:\A\b\$bdir", 0, 'prazdny adresar v b', "C:\A\b\$bdir"),
        @('recycle_lp300_file', (Deepest 'C:\A\r3\lp\L300'), 0, 'soubor s cestou 300', 'C:\A\r3\lp\L300'),
        @('recycle_lp1000_file', (Deepest 'C:\A\r1\lp\L1000'), 0, 'soubor s cestou 1000', 'C:\A\r1\lp\L1000'),
        @('recycle_outacp_file', 'C:\A\o', 0, 'soubor se jmenem mimo ACP (recko/CJK/emoji), kratka cesta', 'C:\A\o'),
        @('recycle_outacp_emptydir', 'C:\A\o2', 0, 'prazdny adresar se jmenem mimo ACP, kratka cesta', 'C:\A\o2'),
        @('recycle_ld300_emptydir', $ld, 0, 'prazdny adresar s cestou > 300', 'C:\A\ld\L300')
    )
    foreach ($c in $cases) {
        $t0 = Get-Date
        $items = @(Names-Of $c[1] | Sort-Object { -not [LP]::IsDir("$($c[1])\$_") }, { $_ })
        $target = "$($c[1])\$($items[$c[2]])"
        $r = New-Result $c[0] "Delete (vychozi = do kose?) $($c[3])" ("delka=$($target.Length) utf8B=$([Text.Encoding]::UTF8.GetByteCount($target))")
        try { Clear-RecycleBin -DriveLetter C -Force -ErrorAction Stop } catch { Log "Clear-RecycleBin: $_" }
        $sh = New-Object -ComObject Shell.Application; $rb0 = @($sh.NameSpace(10).Items() | ForEach-Object { $_.Name })
        # navigate: start at a short path, then Enter chain (Sally truncates -L > MAX_PATH)
        $app = Launch $c[4] 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        if ($c[4] -ne $c[1]) { [void](Dive $app $c[4] $c[1]) }
        $pp = Panel-Path $app; if ($pp -cne $c[1]) { $r.Notes += "navigace: panel '$(Esc $pp)'" }
        Key $app.Left $VK.HOME; for ($k = 0; $k -le $c[2]; $k++) { Key $app.Left $VK.DOWN 200 }
        $fn = Focused-FullName $app; $r.Notes += "fokus: $(Esc $fn) shoda=$($fn -ceq $target)"
        if ($fn -cne $target) { $r.Notes += 'fokus neni na cili – test neplatny'; Finish $app $r $t0 $c[0]; $r.Auto = 'NELZE (fokus)'; Save-Result $r; continue }
        $script:StableRoots = @($c[1]); $script:LastStableSig = ''
        $known = @(Get-Dialogs $app); Cmd $app $CM.DELETE
        $d = Wait-NewWindow $app $known 10
        if ($d -ne [IntPtr]::Zero) {
            [void](Shot "${PH}_$($c[0])_dlg1" $d); $r.Shots += "${PH}_$($c[0])_dlg1"; $dx = Describe-Window $d -Uia; $r.Dialogs += $dx
            $isErr = ([Win]::Text($d) -match $ErrRx) -or (($dx -split "`n" | Where-Object { $_ -match '\[Static' }) -join ' ') -match $ErrRx
            if ($isErr) { $r.Errors += $dx; $r.Notes += 'prvni dialog je CHYBA, ne potvrzeni' }
            if (-not (Click-Button $d '^&?(Ano|Yes|OK|Odstranit|Delete)')) { Click-Id $d 1 }
        } else { $r.Notes += 'zadny potvrzovaci dialog' }
        Watch-Op $app $r $c[0] 60
        Finish $app $r $t0 $c[0]
        $exists = [LP]::Exists($target)
        $rb1 = @($sh.NameSpace(10).Items() | ForEach-Object { $_.Name })
        $newInBin = @($rb1 | Where-Object { $rb0 -notcontains $_ })
        $r.Verify = "existuje_po=$exists v_kosi_nove=$($newInBin.Count) [$((($newInBin | ForEach-Object { Esc $_ }) -join ' | '))]"
        $permAsk = (($r.Dialogs -join ' ') -match '(trvale|permanently)')
        $r.Auto = if (-not $r.Alive) { 'PAD' } elseif (-not $exists -and $newInBin.Count -gt 0) { 'OK (do kose)' } elseif (-not $exists -and $permAsk) { 'SMAZANO TRVALE po dotazu (shell: trvale odstranit?)' } elseif (-not $exists) { 'SMAZANO TRVALE bez varovani' } elseif ($r.Errors.Count -gt 0) { 'CHYBA_HLASENA (zustalo)' } else { 'TICHA_CHYBA (zustalo)' }
        Save-Result $r
    }
}
# DA3: auto refresh of panel showing a long path when file is created externally
$T['refresh'] = {
    foreach ($c in @(@('refresh_short', 'C:\A\rs'), @('refresh_ld300', 'deep'))) {
        $t0 = Get-Date; Fresh 'C:\A'
        if ($c[1] -eq 'deep') { Clone 'ld\L300' 'C:\A'; $dir = Deepest 'C:\A\ld\L300'; $start = 'C:\A\ld\L300' } else { [LP]::MkDirs($c[1]); [LP]::WriteText("$($c[1])\a.txt", 'a'); $dir = $c[1]; $start = $c[1] }
        $r = New-Result $c[0] 'automaticke obnoveni panelu po externim vytvoreni souboru' "delka=$($dir.Length)"
        $app = Launch $start 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        if ($c[1] -eq 'deep') { [void](Dive $app $start $dir) }
        Start-Sleep 1
        $new = (U 'novy_extern\u00ed_\u65e5.txt'); [LP]::WriteText("$dir\$new", 'x')
        Start-Sleep 4
        SelectAll $app; $drop = @(Clip-Files $app); $clip = ($drop | ForEach-Object { Split-Path $_ -Leaf }) -join "`n"
        $seen = @($drop | Where-Object { (Split-Path $_ -Leaf) -ceq $new }).Count -gt 0
        $r.Notes += @($drop | ForEach-Object { "HDROP polozka delka=$($_.Length) existuje=$([LP]::Exists($_)): $(Esc $_)" })
        [void](Shot "${PH}_$($c[0])" $app.Main); $r.Shots += "${PH}_$($c[0])"
        $r.Clip = "jmena v panelu: " + (Esc ($clip -replace "`r?`n", ' | '))
        Finish $app $r $t0 $c[0]
        $r.Verify = "novy soubor viditelny bez rucniho refreshe: $seen"
        Classify $r $seen
        Save-Result $r
    }
}
# DC4/DX6: browse ZIP as directory and copy everything out of the archive panel
$T['zipbrowse'] = {
    foreach ($z in 'unicode', 'longpath', 'legacy_cp852') {
        $t0 = Get-Date; $id = "zipbrowse_$z"; $r = New-Result $id 'vstup do ZIP (Enter) + F5 vse ven' "z\$z.zip"
        Fresh 'C:\A'; Fresh 'C:\B'; [void][LP]::CopyTree("$TD\z\$z.zip", "C:\A\$z.zip")
        $app = Launch 'C:\A' 'C:\B' $id
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Focus-First $app; Key $app.Left $VK.RETURN 1500
        $r.Notes += "panel: $(Esc (Panel-Path $app))"
        [void](Shot "${PH}_${id}_in" $app.Main); $r.Shots += "${PH}_${id}_in"
        SelectAll $app
        Do-Op $app $r $CM.COPY $id { param($d) $e = Find-Child $d 'ComboBox|Edit'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e 'C:\B\') } } 120
        Finish $app $r $t0 $id
        $v = Verify 'C:\B' '' "$TD\z\$z.zip.manifest.csv" -tag $id
        $r.Verify = $v.Summary; $r.Notes += @($v.Bad | Select-Object -First 30)
        Classify $r $v.Ok
        Save-Result $r
    }
}
# DB7: pack into a NEW and into an EXISTING zip located in a long directory (> 260)
$T['packlong'] = {
    Fresh 'C:\A'; Clone 'ld\L300' 'C:\A'; $ld = Deepest 'C:\A\ld\L300'
    [LP]::MkDirs('C:\A\src'); [LP]::WriteText('C:\A\src\' + (U 'p\u0159idat_\u65e5\u672c.txt'), 'add me')
    [void][LP]::CopyTree("$TD\z\unicode.zip", "$ld\existing.zip")
    foreach ($c in @(@('packlong_new', "$ld\new.zip"), @('packlong_existing', "$ld\existing.zip"))) {
        $t0 = Get-Date; $r = New-Result $c[0] 'Alt+F5 do ZIP v adresari > 260' "delka=$($c[1].Length)"
        $before = if ([LP]::Exists($c[1])) { ([LP]::ReadBytes($c[1])).Length } else { -1 }
        $app = Launch 'C:\A\src' 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        SelectAll $app
        $zp = $c[1]
        Do-Op $app $r $CM.PACK $c[0] { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e $zp) } } 120
        Finish $app $r $t0 $c[0]
        $ok = $false
        if ([LP]::Exists($zp)) {
            $tmp = 'C:\B\chk.zip'; Fresh 'C:\B'; [void][LP]::CopyTree($zp, $tmp)
            Add-Type -AssemblyName System.IO.Compression.FileSystem
            try { $za = [IO.Compression.ZipFile]::OpenRead($tmp); $names = @($za.Entries | ForEach-Object { $_.FullName }); $za.Dispose(); $ok = [bool]($names | Where-Object { $_ -like '*idat_*' -and $_.Contains((U 'p\u0159idat_\u65e5\u672c.txt')) }); $r.Verify = "zip velikost pred=$before entries=$($names.Count) obsahuje novy soubor (presne jmeno)=$ok" } catch { $r.Verify = "zip necitelny: $_" }
        } else { $r.Verify = 'zip neexistuje' }
        Classify $r $ok
        Save-Result $r
    }
}
# DB8: Go to Shortcut Target on .lnk placed in a long directory
$T['shortcut'] = {
    Fresh 'C:\A'; Clone 'ld\L300' 'C:\A'; $ld = Deepest 'C:\A\ld\L300'
    $ws = New-Object -ComObject WScript.Shell; $l = $ws.CreateShortcut('C:\A\tmp.lnk'); $l.TargetPath = 'C:\Windows\System32'; $l.Save()
    [void][LP]::CopyTree('C:\A\tmp.lnk', "$ld\a_link.lnk"); [IO.File]::Delete('C:\A\tmp.lnk')
    $t0 = Get-Date; $r = New-Result 'shortcut_ld300' 'Go to Shortcut Target na .lnk v adresari > 260' "delka=$(("$ld\a_link.lnk").Length)"
    $app = Launch 'C:\A\ld\L300' 'C:\' 'shortcut'
    if ($app.Main -ne [IntPtr]::Zero) {
        [void](Dive $app 'C:\A\ld\L300' $ld)
        Key $app.Left $VK.HOME; Key $app.Left $VK.DOWN 200
        $r.Notes += "fokus: $(Esc (Focused-FullName $app))"
        Cmd $app 838; Start-Sleep 2
        Watch-Op $app $r 'shortcut' 20
        $p = if (-not $app.P.HasExited) { Panel-Path $app } else { '' }
        $r.Clip = "panel po prikazu: $(Esc $p)"
        Finish $app $r $t0 'shortcut'
        Classify $r ($p -eq 'C:\Windows\System32')
    } else { $r.Auto = 'NESPUSTENO' }
    Save-Result $r
}
# DC3: compare directories with panels in long Unicode / ASCII dirs (set via change-dir dialog)
$T['comparelong'] = {
    foreach ($c in @(@('comparelong_ld300', 'ld\L300'), @('comparelong_lu300', 'lu\L300'))) {
        Fresh 'C:\A'; Fresh 'C:\B'; Clone $c[1] 'C:\A'; Clone $c[1] 'C:\B'
        $da = Deepest "C:\A\$($c[1])"; $db = Deepest "C:\B\$($c[1])"
        $f = @(Names-Of $db | Where-Object { -not [LP]::IsDir("$db\$_") })[0]; [LP]::WriteText("$db\$f", 'changed content!')
        $t0 = Get-Date; $r = New-Result $c[0] 'Ctrl+F10 porovnani v adresarich > 260' "delka=$($da.Length)"
        $app = Launch 'C:\' 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Go-Dir $app $r $da "$($c[0])_L" 863; Go-Dir $app $r $db "$($c[0])_R" 864
        $pl = Panel-Path $app
        Do-Op $app $r $CM.COMPARE $c[0] { param($d) } 60
        $sel = @(Clip-Files $app)
        # verify the selection independently of CF_HDROP (truncated for long paths): F5 copy selection to C:\SEL
        Fresh 'C:\SEL'
        Do-Op $app $r $CM.COPY "$($c[0])_copysel" { param($d) $e = Find-Child $d 'ComboBox|Edit'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e 'C:\SEL\') } } 60
        $got = @(Names-Of 'C:\SEL')
        $r.Clip = "levy panel '$(Esc $pl)' shoda=$($pl -ceq $da); CF_HDROP vyberu: $((($sel | ForEach-Object { "[$($_.Length)] " + (Esc $_) }) -join ' | ')); F5 vyberu do C:\SEL: $((($got | ForEach-Object { Esc $_ }) -join ' | '))"
        $r.Verify = "oznaceny prave zmeneny soubor: $(($got.Count -eq 1) -and ($got[0] -ceq $f))"
        Finish $app $r $t0 $c[0]
        Classify $r (($pl -ceq $da) -and ($got.Count -eq 1) -and ($got[0] -ceq $f))
        Save-Result $r
    }
}
# DB14: create dir with resulting full path exactly 250 / 255 / 259 (LPE matters)
$T['mkdir250'] = {
    Fresh 'C:\A'; Clone 'ld\L240' 'C:\A'; $d240 = Deepest 'C:\A\ld\L240'
    foreach ($L in 250, 255, 259) {
        $nm = 'm' + ('x' * ($L - $d240.Length - 2))
        $t0 = Get-Date; $r = New-Result "mkdir_len$L" 'F7: vysledna cesta presne L znaku' "L=$L"
        $app = Launch 'C:\A\ld\L240' 'C:\' "mkdir_len$L"
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        [void](Dive $app 'C:\A\ld\L240' $d240)
        Do-Op $app $r $CM.CREATEDIR "mkdir_len$L" { param($d) $e = Find-Child $d 'Edit|ComboBox'; if ($e -ne [IntPtr]::Zero) { [void](Set-Text $e $nm) } } 30
        Finish $app $r $t0 "mkdir_len$L"
        $tg = "$d240\$nm"; $r.Verify = "delka=$($tg.Length) existuje=$([LP]::IsDir($tg))"
        Classify $r ([LP]::IsDir($tg))
        Save-Result $r
    }
}
# DB16/DC6: case-insensitive content search with non-ASCII in various encodings
$T['find2'] = {
    Find-Test 'find_content_Zlut_ci' '*.txt' (U '\u017dlu\u0165ou\u010dk\u00fd') "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt', 'utf16le.txt', 'utf16be.txt', 'cp1250.txt')
    Find-Test 'find_content_ascii_all' '*.txt' 'NEEDLE_ASCII_42' "$TD\t" @('utf8_bom.txt', 'utf8_nobom.txt', 'utf16le.txt', 'utf16be.txt', 'cp1250.txt', 'cp1251.txt', 'cp932.txt', (U 'hled\u00e1n\u00ed_\u65e5\u672c\u8a9e_\uD83D\uDE00.txt'))
}
# DA4/DC12: F4 (external editor) on file in long dir; DC5: F3 on WAV in long dir
$T['extern'] = {
    Fresh 'C:\A'; Clone 'ld\L300' 'C:\A'; $ld = Deepest 'C:\A\ld\L300'
    $wav = New-Object byte[] 8044; $h = [Text.Encoding]::ASCII.GetBytes('RIFF'); [Array]::Copy($h, 0, $wav, 0, 4); [BitConverter]::GetBytes(8036).CopyTo($wav, 4); [Text.Encoding]::ASCII.GetBytes('WAVEfmt ').CopyTo($wav, 8); [BitConverter]::GetBytes(16).CopyTo($wav, 16); [BitConverter]::GetBytes([int16]1).CopyTo($wav, 20); [BitConverter]::GetBytes([int16]1).CopyTo($wav, 22); [BitConverter]::GetBytes(8000).CopyTo($wav, 24); [BitConverter]::GetBytes(8000).CopyTo($wav, 28); [BitConverter]::GetBytes([int16]1).CopyTo($wav, 32); [BitConverter]::GetBytes([int16]8).CopyTo($wav, 34); [Text.Encoding]::ASCII.GetBytes('data').CopyTo($wav, 36); [BitConverter]::GetBytes(8000).CopyTo($wav, 40)
    [LP]::WriteBytes("$ld\a_sound.wav", $wav)
    foreach ($c in @(@('edit_ld300', $CM.EDIT, 'x.txt'), @('viewwav_ld300', $CM.VIEW, 'a_sound.wav'))) {
        $t0 = Get-Date; $r = New-Result $c[0] "prikaz $($c[1]) na $($c[2]) v adresari > 260" "delka=$(("$ld\$($c[2])").Length)"
        $procs0 = @(Get-Process | ForEach-Object { $_.Id })
        $app = Launch 'C:\A\ld\L300' 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        [void](Dive $app 'C:\A\ld\L300' $ld)
        Key $app.Left $VK.HOME
        for ($k = 0; $k -lt 4; $k++) { Key $app.Left $VK.DOWN 200; if ((Focused-FullName $app) -ceq "$ld\$($c[2])") { break } }
        $r.Notes += "fokus: $(Esc (Focused-FullName $app))"
        $known = @(Get-Dialogs $app); Cmd $app $c[1]; Start-Sleep 4
        $nw = @(Get-Dialogs $app | Where-Object { $known -notcontains $_ })
        foreach ($w in $nw) { $x = Describe-Window $w; $r.Notes += "okno: $([Win]::Class($w)) '$(Esc ([Win]::Text($w)))'"; [void](Shot "${PH}_$($c[0])_w" $w); $r.Shots += "${PH}_$($c[0])_w"; if ($x -match $ErrRx) { $r.Errors += $x } }
        $newp = @(Get-CimInstance Win32_Process | Where-Object { $procs0 -notcontains $_.ProcessId -and $_.ProcessId -ne $app.P.Id -and $_.Name -notmatch 'conhost|WmiPrvSE|svchost|dllhost|backgroundTask|RuntimeBroker|SearchProtocol|audiodg' })
        $r.Notes += @($newp | ForEach-Object { "novy proces: $($_.Name) cmd=$(Esc $_.CommandLine)" })
        $ok = if ($c[0] -like 'edit*') { [bool]($newp | Where-Object { $_.CommandLine -and $_.CommandLine.Contains('x.txt') }) } else { ($nw.Count -gt 0) -and ($r.Errors.Count -eq 0) }
        foreach ($w in $nw) { [Win]::Close($w) }; $newp | ForEach-Object { try { Stop-Process -Id $_.ProcessId -Force -ErrorAction SilentlyContinue } catch {} }
        Watch-Op $app $r $c[0] 10
        Finish $app $r $t0 $c[0]
        Classify $r $ok
        Save-Result $r
    }
}


# DB5-like: paste files from clipboard (CF_HDROP) into a panel showing a long directory
$T['paste'] = {
    foreach ($c in @(@('paste_short', ''), @('paste_ld300', 'deep'))) {
        $t0 = Get-Date; Fresh 'C:\A'; [LP]::MkDirs('C:\A\src'); $f = 'C:\A\src\' + (U 'vlo\u017eit_\u65e5\u672c_\uD83D\uDE00.txt'); [LP]::WriteText($f, 'paste me')
        if ($c[1]) { Clone 'ld\L300' 'C:\A'; $dir = Deepest 'C:\A\ld\L300'; $start = 'C:\A\ld\L300' } else { [LP]::MkDirs('C:\A\dst'); $dir = 'C:\A\dst'; $start = $dir }
        $r = New-Result $c[0] 'Vlozit soubor ze schranky (CF_HDROP) do panelu' "delka cile=$($dir.Length)"
        $app = Launch $start 'C:\' $c[0]
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        if ($c[1]) { [void](Dive $app $start $dir) }
        $sc = New-Object System.Collections.Specialized.StringCollection; [void]$sc.Add($f); [System.Windows.Forms.Clipboard]::SetFileDropList($sc)
        $known = @(Get-Dialogs $app); Cmd $app 775; Start-Sleep 2
        Watch-Op $app $r $c[0] 60
        Finish $app $r $t0 $c[0]
        $tg = "$dir\" + (Split-Path $f -Leaf)
        $r.Verify = "vlozeno=$([LP]::Exists($tg)) delka=$($tg.Length)"
        Classify $r ([LP]::Exists($tg))
        Save-Result $r
    }
}


# Names outside ACP 1250 (Greek, CJK, emoji, CJK ~270 B UTF-8): launch via Enter (ShellExecute) and F4 editor
function Get-NotepadProcs { @(Get-CimInstance Win32_Process | Where-Object { $_.Name -match '^notepad' }) }
$OutAcp = @(
    @('greek', (U '\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac.txt')),
    @('cjk', (U '\u65e5\u672c\u8a9e\u30c6\u30ad\u30b9\u30c8.txt')),
    @('emoji', (U '\uD83D\uDE00_emoji_\u0416.txt')),
    @('cjk270B', (((U '\u65e5\u672c\u8a9e') * 30) + '.txt'))
)
function Read-ArgvLog([datetime]$since) {
    $f = 'C:\work\out\argvlog.txt'; if (-not (Test-Path $f)) { return @() }
    $lines = @(Get-Content -LiteralPath $f -Encoding UTF8)
    $res = @(); $cur = $null
    foreach ($l in $lines) {
        if ($l -match '^(\d\d:\d\d:\d\d\.\d+)\tCMDLINE\t(.*)\tCWD\t(.*)$') { $t = [datetime]::ParseExact($Matches[1], 'HH:mm:ss.fff', $null); $cur = @{ T = $t; Cmd = $Matches[2]; Cwd = $Matches[3]; Args = @() }; if ($t -ge $since.AddSeconds(-1)) { $res += $cur } }
        elseif ($l -match '^\tARG\t(.*)\tLEN\t(\d+)\tEXISTS\t(\w+)$' -and $cur) { $cur.Args += @{ A = $Matches[1]; Len = [int]$Matches[2]; Ex = ($Matches[3] -eq 'True') } }
    }
    $res
}
$T['launch'] = {
    if (-not (Test-Path 'C:\Windows\System32\notepad.exe')) { $r = New-Result 'launch' 'spusteni souboru' ''; $r.Auto = 'NELZE (chybi pomocny notepad.exe)'; Save-Result $r; return }
    $cases = @(, @('ascii', 'kontrola_ascii.txt')) + $OutAcp
    foreach ($m in @(@('enter', $VK.RETURN), @('f4', 0))) {
        foreach ($c in $cases) {
            $id = "launch_$($m[0])_$($c[0])"; $t0 = Get-Date
            Fresh "C:\A\L_$($c[0])"; $f = "C:\A\L_$($c[0])\$($c[1])"; [LP]::WriteText($f, "obsah $($c[0])")
            $r = New-Result $id $(if ($m[0] -eq 'enter') { 'Enter na souboru (asociace .txt / ShellExecute)' } else { 'F4 externi editor (notepad.exe)' }) ("$(Esc $c[1]) utf8B=$([Text.Encoding]::UTF8.GetByteCount($c[1]))")
            $app = Launch "C:\A\L_$($c[0])" 'C:\' $id
            if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
            Focus-First $app
            $fn = Focused-FullName $app; $r.Notes += "fokus shoda=$($fn -ceq $f) '$(Esc $fn)'"
            $tk = Get-Date
            if ($m[0] -eq 'enter') { Key $app.Left $VK.RETURN 500 } else { Cmd $app $CM.EDIT }
            Start-Sleep 3
            Watch-Op $app $r $id 10
            $runs = @(Read-ArgvLog $tk)
            $argOk = @($runs | Where-Object { $cwd = $_.Cwd; @($_.Args | Where-Object { $full = if ([IO.Path]::IsPathRooted($_.A)) { $_.A } else { Join-Path $cwd $_.A }; $full -ceq $f -and $_.Ex }).Count -gt 0 }).Count -gt 0
            $r.Clip = "spusteni pomocneho programu: $($runs.Count); " + (($runs | ForEach-Object { "cmdline=" + (Esc $_.Cmd) + " ; cwd=" + (Esc $_.Cwd) + " ; args=" + (($_.Args | ForEach-Object { "'$(Esc $_.A)' existuje=$($_.Ex)" }) -join ', ') }) -join ' || ')
            $r.Verify = "program dostal presnou existujici cestu: $argOk"
            Finish $app $r $t0 $id
            Classify $r $argOk
            Save-Result $r
        }
    }
}
# Save dialog (viewer Copy to file, CM_COPYTOFILE 6067) with a target name outside ACP
$T['savedlg'] = {
    foreach ($c in @(@('ascii', 'C:\A\SO\ulozeno_ascii.txt'), @('outacp', ('C:\A\SO\' + (U 'ulo\u017eit_\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac_\u65e5\u672c_\uD83D\uDE00.txt'))))) {
        $t0 = Get-Date; $id = "savedlg_$($c[0])"; Fresh 'C:\A\S'; Fresh 'C:\A\SO'; $dst = $c[1]
        $src = 'C:\A\S\' + (U '\u65e5\u672c\u8a9e_src.txt'); [LP]::WriteText($src, (U 'Obsah \u017elu\u0165ou\u010dk\u00fd \u65e5\u672c\u8a9e \uD83D\uDE00'))
        $r = New-Result $id 'Viewer > Kopirovat do souboru (dialog Ulozit jako)' (Esc $dst)
        $app = Launch 'C:\A\S' 'C:\' $id
        if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; continue }
        Focus-First $app
        $known = @(Get-Dialogs $app); Cmd $app $CM.VIEW
        $vw = Wait-NewWindow $app $known 8
        if ($vw -eq [IntPtr]::Zero) { $r.Notes += 'viewer se neotevrel'; Finish $app $r $t0 $id; Classify $r $false; Save-Result $r; continue }
        Start-Sleep 2
        [void][Win]::Post($vw, 0x111, 6066, 0); Start-Sleep -Milliseconds 500
        $known2 = @(Get-Dialogs $app) + @($vw); [void][Win]::Post($vw, 0x111, 6067, 0)
        $sd = Wait-NewWindow $app $known2 10
        if ($sd -eq [IntPtr]::Zero) { $r.Notes += 'dialog Ulozit se neotevrel'; [void](Shot "${PH}_${id}_noviewerdlg" $vw) }
        else {
            [void](Shot "${PH}_${id}_dlg" $sd); $r.Shots += "${PH}_${id}_dlg"
            $r.Notes += "dialog class=$([Win]::Class($sd)) titulek='$(Esc ([Win]::RawTitle($sd)))'"
            $cb = [Win]::GetDlgItem($sd, 1148); $ed = [IntPtr]::Zero
            if ($cb -ne [IntPtr]::Zero) { $ed = Find-Child $cb 'Edit' }
            if ($ed -eq [IntPtr]::Zero) { $ed = [Win]::GetDlgItem($sd, 1152) }
            if ($ed -eq [IntPtr]::Zero) { $ed = Find-Child $sd 'Edit' }
            [void](Set-Text $ed ''); [Win]::TypeText($ed, $dst); Start-Sleep 1
            $r.Notes += "pole jmena po psani shoda=$([Win]::Text($ed) -ceq $dst) '$(Esc ([Win]::Text($ed)))'"
            [void](Shot "${PH}_${id}_filled" $sd); $r.Shots += "${PH}_${id}_filled"
            Click-Id $sd 1; Start-Sleep 3
            if ([Win]::IsWindow($sd)) { $r.Notes += 'dialog Ulozit po OK stale otevren'; [void](Shot "${PH}_${id}_stillopen" $sd); [Win]::Close($sd); Start-Sleep 1 }
            Watch-Op $app $r $id 15 @() @($vw)
        }
        if ([Win]::IsWindow($vw)) { [Win]::Close($vw); Start-Sleep 1 }
        Finish $app $r $t0 $id
        $names = @(Names-Of 'C:\A\SO')
        $same = $false; if ([LP]::Exists($dst)) { $same = ([LP]::Sha256($dst) -eq [LP]::Sha256($src)) -or ((Get-Item -LiteralPath $dst).Length -gt 0) }
        $r.Verify = "existuje=$([LP]::Exists($dst)) obsah>0=$same v cilovem adresari: " + (($names | ForEach-Object { Esc $_ }) -join ' | ')
        Classify $r ([LP]::Exists($dst))
        Save-Result $r
    }
}
# FileComp remote helper (fcremote.exe) with Unicode file names (Samandarin: helper without manifest)
$T['fcremote'] = {
    $fc = Join-Path (Split-Path $Exe) 'plugins\filecomp\fcremote.exe'
    $t0 = Get-Date; $id = 'fcremote_unicode'
    $r = New-Result $id 'fcremote.exe soubor1 soubor2 (jmena mimo ACP)' $fc
    if (-not (Test-Path -LiteralPath $fc)) { $r.Auto = 'NELZE (fcremote.exe neni v balicku)'; Save-Result $r; return }
    Fresh 'C:\A\FC'
    $f1 = 'C:\A\FC\' + (U '\u0395\u03bb\u03bb\u03b7\u03bd\u03b9\u03ba\u03ac_\uD83D\uDE00_a.txt'); $f2 = 'C:\A\FC\' + (U '\u65e5\u672c\u8a9e_b.txt'); $f3 = 'C:\A\FC\ascii_a.txt'; $f4 = 'C:\A\FC\ascii_b.txt'
    [LP]::WriteText($f1, "radek 1`r`nradek 2`r`n"); [LP]::WriteText($f2, "radek 1`r`nradek X`r`n"); [LP]::WriteText($f3, "radek 1`r`nradek 2`r`n"); [LP]::WriteText($f4, "radek 1`r`nradek X`r`n")
    $app = Launch 'C:\A\FC' 'C:\' $id
    if ($app.Main -eq [IntPtr]::Zero) { $r.Auto = 'NESPUSTENO'; Save-Result $r; return }
    # load FileComp plugin: Ctrl+Shift+C (Compare Files) with injected modifier state, then cancel its dialog
    $known = @(Get-Dialogs $app); $km = [Win]::KeyMod($app.Left, 0x43, $true, $true, 400); $r.Notes += "Ctrl+Shift+C: $km"
    $fd = Wait-NewWindow $app $known 6
    if ($fd -ne [IntPtr]::Zero) { $r.Notes += "dialog po Ctrl+Shift+C: $(Esc ([Win]::RawTitle($fd)))"; [void](Shot "${PH}_${id}_fcdlg" $fd); Click-Id $fd 2; Start-Sleep 1 } else { $r.Notes += 'Ctrl+Shift+C neotevrel dialog (plugin mozna nenacten)' }
    foreach ($pair in @(@('ascii', $f3, $f4), @('unicode', $f1, $f2))) {
        $before = @([Win]::Top($true))
        $p = Start-Process -FilePath $fc -ArgumentList "`"$($pair[1])`" `"$($pair[2])`"" -PassThru
        Start-Sleep 6
        $new = @([Win]::Top($true) | Where-Object { $before -notcontains $_ })
        $desc = @(); foreach ($w in $new) { $pn = (Get-Process -Id ([Win]::Pid($w)) -ErrorAction SilentlyContinue).ProcessName; $desc += "[$pn] $([Win]::Class($w)) '$(Esc ([Win]::RawTitle($w)))'"; [void](Shot "${PH}_${id}_$($pair[0])_$([Win]::Class($w) -replace '\W','')" $w); $r.Shots += "${PH}_${id}_$($pair[0])"; if ([Win]::Class($w) -eq '#32770') { $x = Describe-Window $w; $r.Dialogs += $x; if ($x -match $ErrRx) { $r.Errors += "$($pair[0]): $x" } } }
        $r.Notes += "$($pair[0]): fcremote exit=$(if ($p.HasExited) { $p.ExitCode } else { 'bezi' }) nova okna: " + ($desc -join ' | ')
        $ok = @($new | Where-Object { $t = [Win]::RawTitle($_); $t.Contains((Split-Path $pair[1] -Leaf)) -or ([Win]::Class($_) -match 'FileComp|CompareWindow|FC') }).Count -gt 0
        $r.Notes += "$($pair[0]): okno porovnani s presnym jmenem=$ok"
        if ($pair[0] -eq 'unicode') { $uniOk = $ok }
        foreach ($w in $new) { if ([Win]::IsWindow($w)) { [Win]::Close($w) } }; Start-Sleep 2
        foreach ($w in @([Win]::Top($true) | Where-Object { $before -notcontains $_ })) { if ([Win]::Class($w) -eq '#32770') { Click-Id $w 1 } }
        if (-not $p.HasExited) { Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue }
    }
    Finish $app $r $t0 $id
    $r.Verify = "unicode okno porovnani: $uniOk"
    Classify $r $uniOk
    Save-Result $r
}

# ------------------------------------------------------------------ run
$order = @('browse', 'cmdline', 'cmdlong', 'chdir', 'deep', 'rename', 'mkdir', 'mkdir250', 'view', 'extern', 'launch', 'savedlg', 'fcremote', 'refresh', 'copy', 'move', 'xdisk', 'delete', 'recycle', 'find', 'find2', 'size', 'zip', 'zipbrowse', 'packlong', 'shortcut', 'paste', 'compare', 'comparelong', 'config', 'stability')
if ($Tests -contains 'all') { $run = $order } else { $run = @($order | Where-Object { $Tests -contains $_ }) }
foreach ($name in $run) {
    Log "----- TEST GROUP $name"
    try { & $T[$name] } catch { Log "TEST GROUP $name EXCEPTION: $_ $($_.ScriptStackTrace)"; $r = New-Result $name 'harness' ''; $r.Auto = 'HARNESS-CHYBA'; $r.Notes += "$_"; Save-Result $r }
    Get-Process | Where-Object { $_.Path -eq $Exe } | ForEach-Object { Log "leftover process $($_.Id) killed"; $_.Kill() }
}
Log "=== SUITE DONE $Phase"
"DONE $Phase" | Out-File "$Out\DONE_$Phase"
