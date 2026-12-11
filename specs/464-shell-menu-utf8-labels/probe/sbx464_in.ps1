<#
Runs INSIDE Windows Sandbox (user session) for feature 464: copies a shared build to the local disk
and runs probe464.ps1 (variant plain-cz, no viewers) on the sandbox's own desktop. Started by
sbx464.ps1 on the host through "wsb exec -r ExistingLogin".
#>
param(
    [Parameter(Mandatory = $true)][string]$Build,
    [Parameter(Mandatory = $true)][string]$Tag,
    [string]$WaitFile,
    [string]$ReadyFile
)
$ErrorActionPreference = 'Continue'
$out = 'C:\out\' + $Tag
[void][IO.Directory]::CreateDirectory($out)
$log = Join-Path $out 'in.log'
$nls = Get-ItemProperty 'HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage'
"start $(Get-Date -Format s) process ACP=$([Text.Encoding]::Default.CodePage) registry ACP=$($nls.ACP) OEMCP=$($nls.OEMCP)" | Out-File $log -Encoding utf8
# what this state's conversions do (the M3 state: GetACP and CP_ACP may disagree)
Add-Type -TypeDefinition @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class Diag464
{
    [DllImport("kernel32.dll")] public static extern uint GetACP();
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] static extern int MultiByteToWideChar(uint cp, uint f, byte[] s, int n, [Out] char[] w, int m);
    public static string Dec(uint cp, byte[] b)
    {
        var w = new char[64]; int n = MultiByteToWideChar(cp, 0, b, b.Length, w, 64);
        var sb = new StringBuilder(); for (int i = 0; i < n; i++) sb.AppendFormat("{0:X4} ", (int)w[i]); return sb.ToString().Trim();
    }
}
'@
$bytes = [byte[]](0x56, 0xE1, 0xF8, 0xED, 0x2C, 0x20, 0xA9)
("GetACP={0} CP_ACP: {1} | 1250: {2} | 65001: {3}" -f [Diag464]::GetACP(), [Diag464]::Dec(0, $bytes), [Diag464]::Dec(1250, $bytes), [Diag464]::Dec(65001, $bytes)) | Out-File (Join-Path $out 'diag.txt') -Encoding utf8
$local = 'C:\tclocal\' + (Split-Path -Leaf $Build)
if (-not (Test-Path $local)) { robocopy $Build $local /E /NFL /NDL /NJH /NJS | Out-Null }
$env:TC40_REPO = 'C:\repo'
$env:TC_PROBE_ALLOW_VISIBLE_DESKTOP = '1'
$a = @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', 'C:\repo\specs\464-shell-menu-utf8-labels\probe\probe464.ps1',
       '-Exe', (Join-Path $local 'tandemcommander.exe'), '-OutDir', $out, '-Variants', 'plain-cz', '-NoViewers')
if ($WaitFile) { $a += @('-WaitFile', $WaitFile, '-ReadyFile', $ReadyFile) }
& powershell @a *>> $log
"end $(Get-Date -Format s) exit=$LASTEXITCODE" | Out-File -Append $log -Encoding utf8
