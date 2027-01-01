<#
.SYNOPSIS
    Feature 572: the SFTP plug-in with OpenSSL in the program against a real OpenSSH server.
.DESCRIPTION
    Portable edition (settings of its own, lib550.ps1) on the hidden desktop (tools\run_on_hidden_desktop.ps1).
    Needs Docker and the image tandem-sftp-test; own containers tc572-gui-* on 127.0.0.1, removed at the end.
    1. -Old (the portable 0.8.0) connects to a server with an RSA, an ECDSA and an Ed25519 host key and stores it as trusted.
    2. -Exe with these settings: no question about the key; the plug-in is unloaded in the Plugins Manager (its module is
       gone from the process), loads again and connects again, still without a question.
    3. A bookmark with a key: Ed25519 (PKCS#8 with a passphrase), a server that takes RSA keys only with SHA-1 (the message
       names SHA-1, then the password is asked for and used), a DSA key (its type is named).
    A Debug build shows the box "Detected memory leaks!" when the plug-in left a block behind; any such box fails the row.
.EXAMPLE
    powershell -File tools\run_on_hidden_desktop.ps1 -Log %TEMP%\tc572\gui.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\572-sftp-openssl\probe\sftp572_probe.ps1 -Exe <...>_portable\tandemcommander.exe -Old <...>_portable\tandemcommander.exe -OutDir %TEMP%\tc572\gui_out -Data %TEMP%\tc572\gui_data"
#>
param([Parameter(Mandatory = $true)][string]$Exe, [Parameter(Mandatory = $true)][string]$Old,
      [Parameter(Mandatory = $true)][string]$OutDir, [Parameter(Mandatory = $true)][string]$Data)
$New = [IO.Path]::GetFullPath($Exe); $Old = [IO.Path]::GetFullPath($Old)
. (Join-Path $PSScriptRoot '..\..\550-dark-calmer-panel\probe\lib550.ps1')
$Data = [IO.Path]::GetFullPath($Data); $StartDir = $Data
if (Test-Path -LiteralPath $Data) { Write-Output 'NOT RUN: -Data must be a new folder'; exit 3 }
$K = 'HKEY_CURRENT_USER\Software\Tandem Commander\Settings'
$fails = 0; $names = @(); $Leaks = 0
function Check([string]$Name, [bool]$Ok, [string]$Facts) { if (-not $Ok) { $script:fails++ }; Out ('{0}  {1}: {2}' -f $(if ($Ok) { 'PASS' } else { 'FAIL' }), $Name, $Facts) }
function Docker-Run { $p = $ErrorActionPreference; $ErrorActionPreference = 'Continue'; try { return @(& docker.exe @args 2>&1 | ForEach-Object { "$_" }) } finally { $ErrorActionPreference = $p } }
function Use-Program([string]$Path) { $script:Exe = $Path; $script:Reg = Join-Path (Split-Path -Parent $Path) 'settings\tandemcommander.reg' }
function Start-Sshd([string]$Name, [string[]]$Options) {
    $script:names += $Name; $o = @($Options | ForEach-Object { '-o'; $_ })
    [void](Docker-Run run -d --rm --name $Name -p '127.0.0.1::22' tandem-sftp-test /usr/sbin/sshd -D -e -o LogLevel=DEBUG1 @o)
    return [int](@(Docker-Run port $Name 22/tcp)[0] -split ':')[-1]
}
# a key of ssh-keygen, allowed on the server; its private file comes to -Data
function New-Key([string]$Name, [string]$Arguments, [string]$After = 'true') {
    [void](Docker-Run exec $Name sh -c "mkdir -p /home/tctest/.ssh; cd /tmp; ssh-keygen -q $Arguments -f k; cat k.pub >> /home/tctest/.ssh/authorized_keys; $After; chown -R tctest /home/tctest/.ssh; chmod 700 /home/tctest/.ssh; chmod 600 /home/tctest/.ssh/authorized_keys")
    [void](Docker-Run cp ($Name + ':/tmp/k') (Join-Path $Data ($Name + '.key')))
    return (Join-Path $Data ($Name + '.key'))
}
# answers the dialogs until none came for 3 s: Asked = questions about the host key, Texts = the messages
function Answer-All([int]$Id, [string]$Shot, [string]$Secret = 'tandem123') {
    $r = @{ Asked = 0; Secrets = 0; Texts = @() }
    $sw = [Diagnostics.Stopwatch]::StartNew(); $quiet = [Diagnostics.Stopwatch]::StartNew()
    while ($sw.Elapsed.TotalSeconds -lt 50 -and $quiet.Elapsed.TotalSeconds -lt 3) {
        $done = $false
        foreach ($h in @(Get-Tops $Id | Where-Object { [Drv098f]::Cls($_) -eq '#32770' -and [Drv098f]::IsWindowEnabled($_) -and [Drv098f]::IsWindowVisible($_) })) {
            $ids = @(Buttons $h | ForEach-Object { [Drv098f]::GetDlgCtrlID($_) })
            if ($ids -contains 2605) { continue } # the Plugins Manager itself
            if ($ids.Count -eq 0 -or ($ids.Count -eq 1 -and $ids[0] -eq 2 -and [Drv098f]::Txt($h) -ne 'Heap Message')) { continue } # progress
            Start-Sleep -Milliseconds 300
            $done = $true; $d = WinDesc $h
            if ($d -match 'Detected memory leaks') { $script:Leaks++; $r.Texts += $d; Click (@(Buttons $h)[0]); break }
            if ([Drv098f]::Txt($h) -eq 'Change Directory') { Close-Win $h; break } # shown again after a failure
            $pw = Find-Ctl $h 630
            if ($pw -ne [IntPtr]::Zero) { $r.Secrets++; if ($r.Secrets -gt 2) { Close-Win $h } else { [void][Drv098f]::SetText($pw, $Secret, 5000); Click-Ok $h }; break }
            $trust = Buttons $h | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 643 } | Select-Object -First 1
            if ($trust) { $r.Asked++; Click $trust; break }
            $r.Texts += $d; if ($Shot) { Shoot $h $Shot }
            Click-Ok $h
            break
        }
        if ($done) { $quiet.Restart(); Start-Sleep -Milliseconds 600 } else { Start-Sleep -Milliseconds 150 }
    }
    Sync $Id
    return $r
}
function Loaded([int]$Id) { return @((Get-Process -Id $Id).Modules | Where-Object { $_.ModuleName -ieq 'sftp.spl' }).Count -gt 0 }
# the Plugins Manager: the line of the SFTP plug-in, Unload
if (-not ('P572' -as [type])) {
    Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices;
public static class P572
{
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr SendMessageW(IntPtr h, uint m, IntPtr w, IntPtr l);
    [DllImport("user32.dll")] public static extern bool IsWindowEnabled(IntPtr h);
}
'@
}
function Unload-Sftp([int]$Id) {
    $d = Open-ByCmd $Id $script:CmPlugins
    if ($d -eq [IntPtr]::Zero) { throw 'the Plugins Manager did not open' }
    $seen = @()
    $list = [Drv098f]::Kids($d) | Where-Object { [Drv098f]::Cls($_) -eq 'SysListView32' } | Select-Object -First 1
    $button = [Drv098f]::Kids($d) | Where-Object { [Drv098f]::GetDlgCtrlID($_) -eq 2605 } | Select-Object -First 1 # Find-Ctl leaves disabled ones out
    $was = $false
    [void][P572]::SendMessageW($list, 0x0007, [IntPtr]::Zero, [IntPtr]::Zero)
    $n = [int][P572]::SendMessageW($list, 0x1004, [IntPtr]::Zero, [IntPtr]::Zero)
    Key-To $list 0x24; Start-Sleep -Milliseconds 400
    for ($i = 0; $i -lt $n; $i++) {
        $seen += ('{0}>{1}{2}' -f $i, [int][P572]::SendMessageW($list, 0x100C, [IntPtr](-1), [IntPtr]2), $(if ([P572]::IsWindowEnabled($button)) { '*' } else { '' }))
        if ([P572]::IsWindowEnabled($button)) {
            $before = Loaded $Id
            Click $button; Start-Sleep -Milliseconds 700
            $a = Answer-All $Id 'unload'; $seen += ('line {0}: loaded {1}; {2}' -f $i, $before, ($a.Texts -join ' || '))
            if ($before -and -not (Loaded $Id)) { $was = $true; break }
        }
        Key-To $list 0x28; Start-Sleep -Milliseconds 400
    }
    if (-not $was) { Shoot $d 'manager'; Out ("      {0} lines; {1}" -f $n, ($seen -join ' | ')) }
    foreach ($b in @(Buttons $d)) { if (@(1, 2) -contains [Drv098f]::GetDlgCtrlID($b)) { Click $b; break } }
    Start-Sleep -Milliseconds 500
    return $was
}
function Key-To([IntPtr]$L, [int]$Vk) { [void][Drv098f]::Send($L, 0x0100, $Vk, 1, 30000); [void][Drv098f]::Send($L, 0x0101, $Vk, 0xC0000001, 30000) }
function Bookmark([int]$Port, [string]$File) {
    $b = "$K\Plugins Configuration\SFTP"
    return ("`r`n[$b\Bookmarks]`r`n`r`n[$b\Bookmarks\1]`r`n`"Name`"=`"T572`"`r`n`"Address`"=`"127.0.0.1`"`r`n`"Port`"=dword:{0:x8}`r`n`"User`"=`"tctest`"`r`n`"Auth Method`"=dword:00000001`r`n`"Save Password`"=dword:00000000`r`n`"Key File`"=`"{1}`"`r`n`r`n" -f $Port, $File.Replace('\', '\\'))
}
$m = [regex]::Match([IO.File]::ReadAllText((Join-Path $PSScriptRoot '..\..\..\src\resource.rh2')), '#define CM_PLUGINS\s+(\d+)')
if (-not $m.Success) { Write-Output 'NOT RUN: CM_PLUGINS not found'; exit 3 }
$CmPlugins = [int]$m.Groups[1].Value
try {
    [void][IO.Directory]::CreateDirectory($Data)
    # --- 1 and 2: a server stored by 0.8.0
    $port = Start-Sshd 'tc572-gui-three' @()
    $keys = @(Docker-Run exec tc572-gui-three sh -c 'ls /etc/ssh/ssh_host_*_key.pub') | ForEach-Object { ($_ -split '_')[2] }
    $addr = "sftp://tctest@127.0.0.1:$port/data"
    Use-Program $Old; Make-Master
    $id = Start-With @{} $Data
    try {
        [void](Do-ChangeDir $id $addr); $a = Answer-All $id 'old'; $loc = Get-Loc $id
        Check '0.8.0 stores the server' ($a.Asked -eq 1 -and $loc -like 'sftp:*') ("host keys of the server: {0}; asked {1}; connected {2}; {3}" -f ($keys -join ', '), $a.Asked, ($loc -like 'sftp:*'), ($a.Texts -join ' || '))
    }
    finally { Stop-P $id }
    $stored = [IO.File]::ReadAllText($script:Reg)
    $type = [regex]::Match($stored, '(?m)^"Key Type"="([^"]*)"').Groups[1].Value
    Use-Program $New; Make-Master
    $part = [regex]::Split($stored, '(?m)^(?=\[)') | Where-Object { $_ -match '^\[[^\]]*\\Plugins Configuration\\SFTP(\\Known Hosts[^\]]*)?\]' }
    $script:Master = $script:Master.TrimEnd() + "`r`n`r`n" + (($part | Where-Object { $_ -match 'Known Hosts' }) -join '') + "`r`n"
    $id = Start-With @{} $Data
    try {
        [void](Do-ChangeDir $id $addr); $a = Answer-All $id 'known'; $loc = Get-Loc $id
        Check 'known server: no question' ($a.Asked -eq 0 -and $a.Secrets -eq 1 -and $loc -like 'sftp:*' -and $part.Count) ("stored type {0}; asked about the key {1}; connected {2}; {3}" -f $type, $a.Asked, ($loc -like 'sftp:*'), ($a.Texts -join ' || '))
        [void](Do-ChangeDir $id $Data); [void](Answer-All $id 'leave')
        $was = Unload-Sftp $id
        Check 'unloaded' ($was -and $script:Leaks -eq 0) ("module gone {0}; reports of leaks {1}" -f $was, $script:Leaks)
        [void](Do-ChangeDir $id $addr); $a = Answer-All $id 'again'; $loc = Get-Loc $id
        Check 'loaded again, connected again' ($a.Asked -eq 0 -and $loc -like 'sftp:*') ("asked {0}; connected {1}; {2}" -f $a.Asked, ($loc -like 'sftp:*'), ($a.Texts -join ' || '))
    }
    finally { Stop-P $id }
    # --- 3: keys
    $plain = $script:Master
    foreach ($c in @(
        @('ed25519', @(), '-t ed25519 -m PKCS8 -N tandem123', 'true', $true, ''),
        @('sha1only', @('PubkeyAcceptedAlgorithms=ssh-rsa', 'HostKeyAlgorithms=ecdsa-sha2-nistp256'), '-t rsa -b 2048 -N ''''', 'true', $true, 'accepts RSA keys only with SHA-1 signatures'),
        @('dsa', @(), '-t ed25519 -N ''''', '(echo -----BEGIN DSA PRIVATE KEY-----; echo MIIB; echo -----END DSA PRIVATE KEY-----) > k', $false, 'is of the type ssh-dss, which is not supported'))) {
        $name = 'tc572-gui-' + $c[0]
        $port = Start-Sshd $name $c[1]; $file = New-Key $name $c[2] $c[3]
        $script:Master = $plain.TrimEnd() + "`r`n" + (Bookmark $port $file)
        $id = Start-With @{} $Data
        try {
            [void](Do-ChangeDir $id "sftp://tctest@127.0.0.1:$port/data"); $a = Answer-All $id ('message_' + $c[0]); $loc = Get-Loc $id
            $text = ($a.Texts -join ' || '); $in = $loc -like 'sftp:*'
            Check ('key ' + $c[0]) ($in -eq $c[4] -and ((-not $c[5] -and -not $text) -or ($c[5] -and $text -match $c[5]))) ("connected {0}; passphrase asked {1}; {2}" -f $in, $a.Secrets, $text)
        }
        finally { Stop-P $id }
    }
    Check 'no report of leaks' ($script:Leaks -eq 0) ("{0} boxes" -f $script:Leaks)
}
catch { $fails++; Out ('FAIL  ' + $_.Exception.Message + ' @ ' + $_.ScriptStackTrace) }
finally {
    foreach ($s in $Started) { if (Test-Alive $s) { Kill-Mine $s } }
    foreach ($n in $names) { [void](Docker-Run rm -f $n) }
}
Out ('FAILED: ' + $fails)
exit $fails
