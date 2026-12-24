<#
.SYNOPSIS
    Feature 550: pictures and painting times of the file panel of one build (portable edition), judged by judge550.py.
.DESCRIPTION
    Runs on the hidden desktop (tools\run_on_hidden_desktop.ps1). Data: fixture550.py. For every theme: the states of a
    row, the view modes, quick search, the separate column Ext, Full Row Select, an archive, a folder whose icons are
    read in the background, an SFTP folder (local server, 127.0.0.1), a change of the theme while running, 125 / 150 %.
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [string]$Data = 'D:\tc550_fx',
      [string]$Themes = 'dark,default', [string]$Only = '', [int]$Port = 2250,
      [string]$Srv = 'D:\tc550_fx\srv1')
. (Join-Path $PSScriptRoot 'lib550.ps1')
$StartDir = $Data + '\right'
$Left = $Data + '\left'
$MARK = 0x2D
function Want([string]$n) { return (-not $Only -and $n -ne 'perf') -or ($Only.Split(',') -contains $n) }
function List([int]$Id) { return (Get-LeftList $Id) }
function Panel([int]$Id) { return [Drv098f]::GetParent((List $Id)) }
function KeyN([int]$Id, [int]$Vk, [int]$N) { for ($i = 0; $i -lt $N; $i++) { Key $Id $Vk } }
function Mode([int]$Id, [int]$Cmd) { Post-Cmd (Get-Main $Id) $Cmd; Sync $Id; Start-Sleep -Milliseconds 1100 }
function Kids-Log([int]$Id, [string]$Name) {
    $p = Panel $Id; $r = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($p, [ref]$r)
    foreach ($c in [Drv098f]::Kids($p)) {
        $q = New-Object Drv098f+RECT; [void][Drv098f]::GetWindowRect($c, [ref]$q)
        Out ("KID {0} {1} {2} {3} {4} {5}" -f $Name, ([Drv098f]::Cls($c) -replace ' ', '_'), ($q.Left - $r.Left), ($q.Top - $r.Top), ($q.Right - $r.Left), ($q.Bottom - $r.Top))
    }
}
function States([int]$Id, [string]$Pre) {
    # rows: .. Alpha Beta Hidden archive.zip hidden.txt letter.txt page.html picture.png program.exe secret.txt sheet.csv
    Key $Id 0x24; KeyN $Id 0x28 2; Key $Id $MARK          # Beta selected, the cursor on Hidden
    KeyN $Id 0x28 4; Key $Id $MARK                        # page.html selected
    Key $Id 0x24; Key $Id 0x28; Start-Sleep -Milliseconds 300
    Shoot (List $Id) ($Pre + '_cursor')                   # the cursor on Alpha
    Key $Id 0x28; Start-Sleep -Milliseconds 200
    Shoot (List $Id) ($Pre + '_cursel')                   # the cursor on the selected Beta
    Key $Id 0x24; KeyN $Id 0x28 2; Key $Id $MARK; KeyN $Id 0x28 4; Key $Id $MARK; Key $Id 0x24
}
$server = $null
try {
    Make-Master
    foreach ($th in $Themes.Split(',')) {
        $cfg = @{ 'Theme Mode' = $(if ($th -eq 'dark') { 'dword:00000001' } else { 'dword:00000000' }); 'Hide Hidden and System Files and Directories' = 'dword:00000000' }
        if (Want 'main') {
            $id = Start-With $cfg $Left 0 $true
            try {
                Mode $id 2982; Start-Sleep -Milliseconds 800
                States $id ($th + '_det')
                Shoot (Panel $id) ($th + '_panel'); Kids-Log $id ($th + '_panel')
                [void][Drv098f]::PostMessageW((List $id), 0x0102, [IntPtr][int][char]'p', [IntPtr]1); Start-Sleep -Milliseconds 900
                Shoot (List $id) ($th + '_quick')
                Key $id 0x1B; Start-Sleep -Milliseconds 400
                foreach ($m in @(@('brief', 2981), @('icons', 2983), @('thumbs', 2984), @('tiles', 2985))) { Mode $id $m[1]; Start-Sleep -Milliseconds 700; Key $id 0x24; Shoot (List $id) ($th + '_' + $m[0]) }
                Mode $id 2982
                [void](Do-ChangeDir $id ($Left + '\archive.zip')); Start-Sleep -Milliseconds 1200
                Shoot (List $id) ($th + '_archive')
                [void](Do-ChangeDir $id ($Data + '\many')); Start-Sleep -Milliseconds 800
                Mode $id 2983; Start-Sleep -Milliseconds 5000; Key $id 0x24
                Shoot (List $id) ($th + '_many')
                Key $id 0x23; Start-Sleep -Milliseconds 2500; Shoot (List $id) ($th + '_manyend')
                # the theme changed while running, there and back
                [void](Do-ChangeDir $id $Left); Start-Sleep -Milliseconds 900; Key $id 0x24; Start-Sleep -Milliseconds 300
                Shoot (Panel $id) ($th + '_live0')
                $two = if ($th -eq 'dark') { @(2943, 2944) } else { @(2944, 2943) }
                Post-Cmd (Get-Main $id) $two[0]; Sync $id; Start-Sleep -Milliseconds 2500; Shoot (Panel $id) ($th + '_live1')
                Post-Cmd (Get-Main $id) $two[1]; Sync $id; Start-Sleep -Milliseconds 2500; Shoot (Panel $id) ($th + '_live2')
            }
            finally { Stop-P $id }
        }
        if (Want 'perf') {
            $id = Start-With $cfg ($Data + '\many')
            try {
                foreach ($m in @(@('icons', 2983), @('detailed', 2982))) {
                    Mode $id $m[1]; Start-Sleep -Milliseconds 5000; Key $id 0x24; $times = @()
                    [void][P550]::Paint((List $id), 10)
                    for ($i = 0; $i -lt 15; $i++) { $times += [P550]::Paint((List $id), 40) }
                    Out ("PAINT {0}_{1} {2}" -f $th, $m[0], (($times | Sort-Object | ForEach-Object { $_.ToString('0.000', [Globalization.CultureInfo]::InvariantCulture) }) -join ' '))
                }
            }
            finally { Stop-P $id }
        }
        if (Want 'full') {
            $c2 = $cfg.Clone(); $c2['Full Row Select'] = 'dword:00000001'
            $id = Start-With $c2 $Left 0 $true
            try { Mode $id 2982; Start-Sleep -Milliseconds 800; States $id ($th + '_full') } finally { Stop-P $id }
        }
        if (Want 'tree') {
            $id = Start-With $cfg $Left
            try { Mode $id 2980; Start-Sleep -Milliseconds 1500; Kids-Log $id ($th + '_tree'); Shoot (Panel $id) ($th + '_tree') } finally { Stop-P $id }
        }
        if (Want 'dpi') {
            foreach ($dpi in 120, 144) {
                $id = Start-With $cfg $Left $dpi
                try { Mode $id 2982; Start-Sleep -Milliseconds 900; Shoot (List $id) ('{0}_dpi{1}' -f $th, $dpi); Mode $id 2983; Start-Sleep -Milliseconds 900; Shoot (List $id) ('{0}_dpi{1}_icons' -f $th, $dpi) } finally { Stop-P $id }
            }
        }
        if (Want 'sftp') {
            if (-not $server) {
                $server = Start-Process -FilePath 'python' -ArgumentList @(('"{0}"' -f (Join-Path $PSScriptRoot '..\..\279-sftp-drop-folder-again\probe\dropsftp.py')), $Port, ('"{0}"' -f $Srv), ('"{0}"' -f (Join-Path $OutDir 'sftp.log'))) -WindowStyle Hidden -PassThru
                Start-Sleep -Milliseconds 2500
            }
            $id = Start-With $cfg $Left
            try {
                Mode $id 2982
                [void](Do-ChangeDir $id ("sftp://tctest@127.0.0.1:$Port/"))
                $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
                while ($sw.Elapsed.TotalSeconds -lt 40 -and $quiet.Elapsed.TotalSeconds -lt 4) {
                    $done = $false
                    foreach ($h in @(Get-Tops $id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) })) {
                        $pw = Find-Ctl $h 630
                        if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, 'tandem123', 5000); Click-Ok $h; $done = $true; break }
                        $b = Buttons $h | Where-Object { @(644, 643) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
                        if ($b) { Click $b; $done = $true; break }
                    }
                    if ($done) { $quiet.Restart(); Start-Sleep -Milliseconds 900 } else { Start-Sleep -Milliseconds 250 }
                }
                Out ('SFTP ' + $th + ' location ' + (Get-Loc $id))
                Start-Sleep -Milliseconds 700
                Shoot (List $id) ($th + '_sftp')
            }
            finally { Stop-P $id }
        }
    }
    Out 'DONE'
}
finally {
    if ($server -and -not $server.HasExited) { Stop-Process -Id $server.Id -Force }
    foreach ($s in $Started) { if (Test-Alive $s) { Kill-Mine $s } }
    [IO.File]::WriteAllLines(($OutDir + '\log_' + (Split-Path -Leaf (Split-Path -Parent $Exe)) + '.txt'), [string[]]$script:Lines.ToArray())
}
