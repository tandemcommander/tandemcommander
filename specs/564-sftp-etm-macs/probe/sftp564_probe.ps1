<#
.SYNOPSIS
    Feature 564: the SFTP plug-in in the program against a real OpenSSH set as in GitHub issue #46.
.DESCRIPTION
    Portable edition (settings of its own, lib550.ps1) on the hidden desktop (tools\run_on_hidden_desktop.ps1).
    Needs Docker and the image tandem-sftp-test; own containers tc564-gui-<tag>-* on 127.0.0.1, removed at the end.
    For the MACs of the issue with AES-CTR and with chacha20-poly1305: connect by the address and the password, the
    panel, Copy down, Copy up (6 MB, RekeyLimit 1M; SHA-256 on both sides). Then a server without a common MAC.
    -Expect before: the build before the feature must show its message and no folder.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc564\log.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\564-sftp-etm-macs\probe\sftp564_probe.ps1 -Exe %TEMP%\tc564\after_portable\tandemcommander.exe -OutDir %TEMP%\tc564\out_after -Data %TEMP%\tc564\data_after"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$OutDir,
      [Parameter(Mandatory = $true)][string]$Data, [ValidateSet('fixed', 'before')][string]$Expect = 'fixed')
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$ISSUE = 'hmac-sha2-256-etm@openssh.com,hmac-sha2-512-etm@openssh.com,umac-128-etm@openssh.com'
$NOMAC = 'The server offers no message authentication code \(MAC\) this program supports'
$Data = [IO.Path]::GetFullPath($Data); $StartDir = $Data
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
$Tag = $Expect
$fails = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if (-not $Ok) { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Docker-Run { $p = $ErrorActionPreference; $ErrorActionPreference = 'Continue'; try { return @(& docker.exe @args 2>&1 | ForEach-Object { "$_" }) } finally { $ErrorActionPreference = $p } }
function Start-Sshd([string]$Name, [string]$Cipher, [string]$Macs) {
    [void](Docker-Run run -d --rm --name $Name -p '127.0.0.1::22' tandem-sftp-test /usr/sbin/sshd -D -e -o LogLevel=DEBUG1 -o 'RekeyLimit=1M' -o "Ciphers=$Cipher" -o "MACs=$Macs")
    [void](Docker-Run exec $Name sh -c 'mkdir -p /data/down /data/up; head -c 6000000 /dev/urandom > /data/down/big.bin; chown -R tctest /data')
    return [int](@(Docker-Run port $Name 22/tcp)[0] -split ':')[-1]
}
function Boxes([int]$Id) { return @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) }) }
# answers the dialogs until none came for 4 s; returns the texts of the messages
function Answer-All([int]$Id, [string]$Shot) {
    $texts = @(); $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 60 -and $quiet.Elapsed.TotalSeconds -lt 4) {
        $done = $false
        foreach ($h in (Boxes $Id)) {
            $ids = @(Buttons $h | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if ($ids.Count -eq 0 -or ($ids.Count -eq 1 -and $ids[0] -eq 2)) { continue } # progress
            Start-Sleep -Milliseconds 400
            $d = WinDesc $h
            $done = $true
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { Close-Win $h; break } # shown again after a failure
            $pw = Find-Ctl $h 630
            if ($pw -ne [IntPtr]::Zero) { [void][Drv098f]::SetText($pw, 'tandem123', 5000); Click-Ok $h; break }
            $key = Buttons $h | Where-Object { @(644, 643) -contains [Drv098f]::GetDlgCtrlID($_) } | Select-Object -First 1
            if ($key) { Click $key; break }
            $texts += $d
            if ($d -match 'SFTP Error|connect') { Shoot $h $Shot }
            Click-Ok $h
            break
        }
        if ($done) { $quiet.Restart(); Start-Sleep -Milliseconds 800 } else { Start-Sleep -Milliseconds 200 }
    }
    Sync $Id
    return $texts
}
function Sha([string]$File) { if (Test-Path -LiteralPath $File) { return (Get-FileHash -LiteralPath $File -Algorithm SHA256).Hash.ToLower() }; return '(no file)' }
$names = @()
try {
    [void][IO.Directory]::CreateDirectory($Data)
    Make-Master
    foreach ($c in @(@('ctr', 'aes256-ctr'), @('chacha', 'chacha20-poly1305@openssh.com'))) {
        $name = "tc564-gui-$Tag-" + $c[0]; $names += $name
        $port = Start-Sshd $name $c[1] $ISSUE
        $local = Join-Path $Data $c[0]; [void][IO.Directory]::CreateDirectory($local); [void][IO.Directory]::CreateDirectory("$local\src")
        $StartDir = $local                                   # the right panel
        $id = Start-With @{} $local
        try {
            [void](Do-ChangeDir $id "sftp://tctest@127.0.0.1:$port/data/down")
            $texts = @(Answer-All $id ($c[0] + '_connect')); $loc = Get-Loc $id
            if ($Expect -eq 'before') {
                Check ($c[0] + ' before') ($loc -notlike 'sftp:*' -and ($texts -join ' ') -match 'Unable to exchange encryption keys') ("panel at '{0}'; {1}" -f (Split-Path -Leaf $loc), ($texts -join ' || '))
                continue
            }
            Check ($c[0] + ' connect') ($loc -like 'sftp:*/data/down*' -and -not $texts.Count) ("panel at '{0}'; messages: {1}" -f ($loc -replace ':\d+/', ':<port>/'), ($texts -join ' || '))
            Shoot (Get-LeftList $id) ($c[0] + '_panel')
            Key $id 0x24; Key $id 0x28                       # '..', then big.bin
            Post-Cmd (Get-Main $id) 727; Start-Sleep -Milliseconds 700
            $texts = @(Answer-All $id ($c[0] + '_down') | Where-Object { $_ -match 'rror' })
            $there = (@(Docker-Run exec $name sha256sum /data/down/big.bin)[0] -split ' ')[0]
            $mine = Sha "$local\big.bin"
            Check ($c[0] + ' download') ($mine -eq $there) ("6,000,000 bytes, SHA-256 the same {0}; errors: {1}" -f ($mine -eq $there), ($texts -join ' || '))
        }
        finally { Stop-P $id }
        if ($Expect -eq 'before') { continue }
        $up = "$local\src\sent.bin"; $bytes = New-Object byte[] 6000000; (New-Object Random 564).NextBytes($bytes); [IO.File]::WriteAllBytes($up, $bytes)
        $id = Start-With @{} "$local\src"
        try {
            Key $id 0x09                                     # the right panel goes to the server, back to the left one
            [void](Do-ChangeDir $id "sftp://tctest@127.0.0.1:$port/data/up")
            $texts = @(Answer-All $id ($c[0] + '_connect2'))
            Key $id 0x09; Key $id 0x24; Key $id 0x28
            Post-Cmd (Get-Main $id) 727; Start-Sleep -Milliseconds 700
            $texts += @(Answer-All $id ($c[0] + '_up') | Where-Object { $_ -match 'rror' })
            $there = (@(Docker-Run exec $name sha256sum /data/up/sent.bin)[0] -split ' ')[0]
            Check ($c[0] + ' upload') ((Sha $up) -eq $there) ("6,000,000 bytes, SHA-256 the same {0}; errors: {1}" -f ((Sha $up) -eq $there), ($texts -join ' || '))
        }
        finally { Stop-P $id }
        $log = Docker-Run logs $name
        Check ($c[0] + ' server') (@($log -match 'NEWKEYS received').Count -gt 6) ('{0} key exchanges; {1}' -f @($log -match 'NEWKEYS received').Count, (@($log -match 'kex: client->server')[0] -replace '^debug1: ', ''))
    }
    if ($Expect -ne 'before') {
        $name = "tc564-gui-$Tag-none"; $names += $name
        $port = Start-Sshd $name 'aes256-ctr' 'umac-128-etm@openssh.com'
        $id = Start-With @{} $Data
        try {
            [void](Do-ChangeDir $id "sftp://tctest@127.0.0.1:$port/")
            $texts = @(Answer-All $id 'none_message'); $loc = Get-Loc $id
            Check 'no common MAC' (($texts -join ' ') -match $NOMAC -and $loc -notlike 'sftp:*') ($texts -join ' || ')
        }
        finally { Stop-P $id }
    }
}
catch { $fails++; Out ('FAIL  ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($s in $Started) { if (Test-Alive $s) { Kill-Mine $s } }
    foreach ($n in $names) { [void](Docker-Run rm -f $n) }
}
Out ('FAILED: ' + $fails)
exit $fails
