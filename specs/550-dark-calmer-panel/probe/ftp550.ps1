<#
.SYNOPSIS
    Feature 550: both wait windows of the FTP client and the buttons of dialogs (core and plug-in), one build.
.DESCRIPTION
    Hidden desktop, portable edition, local server slowftp550.py. Every wait window is photographed again and again
    while its texts change (what it painted, without asking for a repaint), then once repainted whole.
    Buttons: Quick Rename (core) and the welcome message of the FTP plug-in - at rest, focused, pressed, disabled.
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir, [string]$Data = 'D:\tc550_fx',
      [string]$Themes = 'dark,default', [int]$Port = 2260, [string]$Dpis = '0,120,144,192', [switch]$NoFtp)
. (Join-Path $PSScriptRoot 'lib550.ps1')
$StartDir = $Data + '\right'
$Left = $Data + '\left'
$WaitCls = 'WinLib Universal Window'
function Dlgs([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) }) }
function Btn-Shots([IntPtr]$Dlg, [string]$Name) {
    $i = 0
    $all = @(Buttons $Dlg | Where-Object { ([P550]::GetWindowLongW($_, -16) -band 15) -le 1 })
    foreach ($b in $all) { [void][Drv098f]::Send($b, 0x00F4, $(if ($i -eq 0) { 1 } else { 0 }), 1, 3000); $i++ }  # the first is the default one
    Start-Sleep -Milliseconds 500; $i = 0
    foreach ($b in $all) { Shoot $b ("{0}_{1}_rest" -f $Name, $i); $i++ }
    Shoot $Dlg ($Name + '_dialog') 'Client'
    $i = 0
    foreach ($b in $all) {
        [void][Drv098f]::Send($b, 0x00F3, 1, 0, 3000); Start-Sleep -Milliseconds 350; Shoot $b ("{0}_{1}_pressed" -f $Name, $i); [void][Drv098f]::Send($b, 0x00F3, 0, 0, 3000)
        # hot: the mouse is not there, so the button takes it back at its next check - photographed at once
        [void][Drv098f]::Send($b, 0x0200, 0, 0x00050005, 3000); Shoot $b ("{0}_{1}_hot" -f $Name, $i)
        [void][P550]::EnableWindow($b, $false); Start-Sleep -Milliseconds 350; Shoot $b ("{0}_{1}_disabled" -f $Name, $i); [void][P550]::EnableWindow($b, $true)
        $i++
    }
}
# $Controls: the listing's window has them, the window of the login has none - so each is told from the other
function Watch-Wait([int]$Id, [string]$Name, [double]$Seconds, [bool]$Controls) {
    $sw = [Diagnostics.Stopwatch]::StartNew(); $n = 0; $w = [IntPtr]::Zero; $cls = ''; $texts = @{}
    while ($sw.Elapsed.TotalSeconds -lt $Seconds) {
        if ($w -eq [IntPtr]::Zero -or -not [Drv098f]::IsWindow($w)) {
            $c = @(Get-Tops $Id | Where-Object { @($MainClass, '#32770') -notcontains [Drv098f]::Cls($_) })
            if (-not $c.Count) { if ($n) { break }; Start-Sleep -Milliseconds 15; continue }
            $w = $c[0]; $has = [bool]@([Drv098f]::Kids($w)).Count
            if ($has -ne $Controls) { $w = [IntPtr]::Zero; if ($n) { break }; Start-Sleep -Milliseconds 15; continue }
            $cls = [Drv098f]::Cls($w)
        }
        $b = [TcProbeCapture]::Client($w)
        if ($b) { $b.Save((Join-Path $OutDir ('{0}_{1:000}.png' -f $Name, $n)), [Drawing.Imaging.ImageFormat]::Png); $b.Dispose(); $n++ }
        foreach ($k in [Drv098f]::Kids($w)) { $t = [Drv098f]::GetText($k, 500); if ($t) { $texts[[string][Drv098f]::GetDlgCtrlID($k)] = Esc $t } }
        if ($n -eq 12) { Shoot $w ($Name + '_window') 'Window' }
        Start-Sleep -Milliseconds 60
    }
    Out ("WAIT {0} frames {1} class '{2}' title/texts {3}" -f $Name, $n, $cls, (($texts.Keys | Sort-Object | ForEach-Object { $_ + '=' + $texts[$_] }) -join ' | '))
}
$server = $null
try {
    Make-Master
    foreach ($th in $Themes.Split(',')) {
        $cfg = @{ 'Theme Mode' = $(if ($th -eq 'dark') { 'dword:00000001' } else { 'dword:00000000' }) }
        foreach ($dpi in ($Dpis.Split(',') | ForEach-Object { [int]$_ })) {
            $id = Start-With $cfg $Left $dpi
            try {
                Key $id 0x24; Key $id 0x28; Key $id 0x28; Key $id 0x28
                $dlg = Open-ByCmd $id 754
                if ($dlg -eq [IntPtr]::Zero) { Out 'Quick Rename did not open' } else { Btn-Shots $dlg ('{0}_btn{1}_core' -f $th, $dpi); Close-Win $dlg }
                if ($dpi -or $NoFtp) { continue }
                if (-not $server) {
                    $server = Start-Process -FilePath 'python' -ArgumentList @('-I', ('"{0}"' -f (Join-Path $PSScriptRoot 'slowftp550.py')), ('"{0}"' -f $Left), $Port, ('"{0}"' -f (Join-Path $OutDir 'ftp.log')), '6', '7') -WindowStyle Hidden -PassThru
                    Start-Sleep -Milliseconds 1500
                }
                [void](Do-ChangeDir $id "ftp://u:p@127.0.0.1:$Port/")
                Watch-Wait $id ($th + '_login') 12 $false
                Watch-Wait $id ($th + '_list') 14 $true
                Start-Sleep -Milliseconds 1500
                $h = @(Dlgs $id) | Select-Object -First 1  # the plug-in's own dialog: the welcome message of the server
                if ($h) { Out ('plug-in dialog: ' + [Drv098f]::Txt($h)); Btn-Shots $h ('{0}_btn0_ftp' -f $th) } else { Out 'NO plug-in dialog' }
                for ($i = 0; $i -lt 4; $i++) { foreach ($h in (Dlgs $id)) { Close-Win $h }; Start-Sleep -Milliseconds 500 }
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
