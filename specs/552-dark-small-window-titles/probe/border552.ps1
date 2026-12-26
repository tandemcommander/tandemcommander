# Feature 552: does the dark attribute reach the frame of a window without a title bar? (run it through tools\run_on_hidden_desktop.ps1)
. (Join-Path $PSScriptRoot "..\..\..\tools\probe_capture.ps1")
Add-Type -ReferencedAssemblies System.Windows.Forms,System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Windows.Forms; using System.Runtime.InteropServices;
public class W552 : Form {
  public int S, X; public W552(int s, int x) { S = s; X = x; BackColor = Color.FromArgb(45,45,45); }
  protected override CreateParams CreateParams { get { var c = base.CreateParams; c.Style = S; c.ExStyle = X; c.Width = 300; c.Height = 90; return c; } }
  [DllImport("dwmapi.dll")] public static extern int DwmSetWindowAttribute(IntPtr h, int a, ref int v, int cb);
}
'@
foreach ($k in @(@('exec', -2139095040, 1), @('splash', -2139095040, 0x80), @('caption', 13107200, 0x81))) { foreach ($d in 0, 1) {
  $w = New-Object W552 $k[1], $k[2]
  $h = $w.Handle; $v = $d; [void][W552]::DwmSetWindowAttribute($h, 20, [ref]$v, 4)
  $w.Show(); [Windows.Forms.Application]::DoEvents(); Start-Sleep -Milliseconds 300; [Windows.Forms.Application]::DoEvents()
  $b = [TcProbeCapture]::Window($h)
  if ($null -eq $b) { "$($k[0]) dark=$d refused $([TcProbeCapture]::Refusal)"; continue }
  $row = (0..4 | ForEach-Object { '{0:X6}' -f ($b.GetPixel($_, [int]($b.Height*0.7)).ToArgb() -band 0xFFFFFF) }) -join ' '
  $col = (0..6 | ForEach-Object { '{0:X6}' -f ($b.GetPixel(40, $_).ToArgb() -band 0xFFFFFF) }) -join ' '
  "$($k[0]) dark=$d size $($b.Width)x$($b.Height) left: $row | top: $col"; $w.Close() } }
