# Prints the code-page facts of this process (run inside the Sandbox and on the host).
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Nls40
{
    [DllImport("kernel32.dll")] public static extern uint GetACP();
    [DllImport("kernel32.dll")] public static extern uint GetOEMCP();
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)] public static extern int GetLocaleInfoW(uint lcid, uint type, StringBuilder data, int n);
    [DllImport("kernel32.dll")] public static extern uint GetUserDefaultLCID();
    [DllImport("kernel32.dll")] public static extern ushort GetUserDefaultUILanguage();
    public static string Info(uint type) { var sb = new StringBuilder(64); GetLocaleInfoW(0x0400, type, sb, 64); return sb.ToString(); }
}
'@
$o = @()
$o += "ACP=$([Nls40]::GetACP()) OEMCP=$([Nls40]::GetOEMCP()) userLCID=0x{0:X4} UIlang=0x{1:X4}" -f [Nls40]::GetUserDefaultLCID(), [Nls40]::GetUserDefaultUILanguage()
$o += "LOCALE_IDEFAULTANSICODEPAGE=" + [Nls40]::Info(0x1004) + " LOCALE_IDEFAULTCODEPAGE(OEM)=" + [Nls40]::Info(0x000B)
$o | Out-File -Encoding ascii $args[0]
