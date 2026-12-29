param([switch]$Setup,[string]$Label='x',[string]$Only='')
if($Setup){ 'ok'; exit 0 }
$out='C:\map\out'
$src=@'
using System; using System.IO; using System.Runtime.InteropServices; using System.Windows.Forms; using System.Text; using System.Threading; using System.Drawing;
public class W : Form {
  public static StringBuilder Log=new StringBuilder();
  protected override void WndProc(ref Message m){
    if(m.Msg==0x1A||m.Msg==0x31A||m.Msg==0x15||m.Msg==0x320||m.Msg==0x1D||m.Msg==0x2E0||m.Msg==0x7E){
      string s=""; if(m.Msg==0x1A&&m.LParam!=IntPtr.Zero) s=Marshal.PtrToStringAuto(m.LParam);
      lock(Log) Log.AppendLine(DateTime.Now.ToString("HH:mm:ss.fff")+" msg=0x"+m.Msg.ToString("X")+" w="+((long)m.WParam).ToString("X")+" l='"+s+"' lfMessage="+M.H(96)); }
    base.WndProc(ref m); } }
public class M {
  [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)] public struct LF { public int h,w,e,o,wt; public byte i,u,s,c,op,cp,q,pf; [MarshalAs(UnmanagedType.ByValTStr,SizeConst=32)] public string f; }
  [StructLayout(LayoutKind.Sequential,CharSet=CharSet.Unicode)] public struct NCM { public int cb,bw,sw,sh,cw,ch; public LF cap; public int scw,sch; public LF smcap; public int mw,mh; public LF menu,status,msg; public int pad; }
  [DllImport("user32",CharSet=CharSet.Unicode)] static extern bool SystemParametersInfoW(uint a,uint b,ref NCM n,uint f);
  [DllImport("user32",CharSet=CharSet.Unicode)] static extern bool SystemParametersInfoForDpi(uint a,uint b,ref NCM n,uint f,uint dpi);
  [DllImport("user32",CharSet=CharSet.Unicode,EntryPoint="SystemParametersInfoW")] static extern bool SPILF(uint a,uint b,ref LF n,uint f);
  [DllImport("user32",CharSet=CharSet.Unicode,EntryPoint="SystemParametersInfoForDpi")] static extern bool SPILFD(uint a,uint b,ref LF n,uint f,uint dpi);
  [DllImport("user32")] static extern int GetSystemMetrics(int i);
  [DllImport("user32")] static extern int GetSystemMetricsForDpi(int i,uint d);
  [DllImport("user32")] public static extern IntPtr SendMessageTimeout(IntPtr h,uint m,IntPtr w,[MarshalAs(UnmanagedType.LPWStr)]string l,uint f,uint t,out IntPtr r);
  static NCM N(){ var n=new NCM(); n.cb=Marshal.SizeOf(typeof(NCM)); return n; }
  public static int H(uint dpi){ var n=N(); SystemParametersInfoForDpi(41,(uint)n.cb,ref n,0,dpi); return n.msg.h; }
  public static string All(){ var sb=new StringBuilder(); var n=N(); bool ok=SystemParametersInfoW(41,(uint)n.cb,ref n,0);
    sb.AppendFormat("SPI ok={0} msg={1} {2} w{3} menu={4} status={5} cap={6} smcap={7} capH={8} menuH={9}",ok,n.msg.h,n.msg.f,n.msg.wt,n.menu.h,n.status.h,n.cap.h,n.smcap.h,n.ch,n.mh);
    foreach(uint d in new uint[]{96,120,144,192}){ n=N(); SystemParametersInfoForDpi(41,(uint)n.cb,ref n,0,d); var l=new LF(); SPILFD(31,(uint)Marshal.SizeOf(typeof(LF)),ref l,0,d); sb.AppendFormat("\r\n   dpi{0}: msg={1} menu={2} status={3} cap={4} icon={5} smCYMENU={6}",d,n.msg.h,n.menu.h,n.status.h,n.cap.h,l.h,GetSystemMetricsForDpi(15,d)); }
    var q=new LF(); SPILF(31,(uint)Marshal.SizeOf(typeof(LF)),ref q,0); sb.AppendFormat("\r\n   icon={0} {1} CYMENU={2} CYCAPTION={3} CXSMICON={4} CXVSCROLL={5}",q.h,q.f,GetSystemMetrics(15),GetSystemMetrics(4),GetSystemMetrics(49),GetSystemMetrics(2));
    return sb.ToString(); }
}
'@
Add-Type -TypeDefinition $src -ReferencedAssemblies System.Windows.Forms,System.Drawing
Add-Type -AssemblyName UIAutomationClient,UIAutomationTypes
$log=New-Object Text.StringBuilder
function L($s){ [void]$log.AppendLine($s); [IO.File]::WriteAllText("$out\result.txt",$log.ToString()) }
$t=[Threading.Thread]::new([Threading.ThreadStart]{ })
$rs=[runspacefactory]::CreateRunspace(); $rs.ApartmentState='STA'; $rs.Open(); $ps=[powershell]::Create(); $ps.Runspace=$rs
[void]$ps.AddScript({ $f=New-Object W; $f.Text='probe'; [Windows.Forms.Application]::Run($f) }); [void]$ps.BeginInvoke(); Start-Sleep 3
function State($n){ L "== $n"; L ("TextScaleFactor="+(Get-ItemProperty 'HKCU:\Software\Microsoft\Accessibility' -ErrorAction SilentlyContinue).TextScaleFactor)
 L ([M]::All()); $k=Get-ItemProperty 'HKCU:\Control Panel\Desktop\WindowMetrics'; L ("reg MessageFont h="+$(if($k.MessageFont){[BitConverter]::ToInt32($k.MessageFont,0)})); 
 $c=(powershell -NoProfile -Command "Add-Type -AssemblyName System.Windows.Forms; [Windows.Forms.SystemInformation]::MenuFont.SizeInPoints; [Drawing.SystemFonts]::MessageBoxFont.ToString()") -join ' '; L "new process: $c"
 $m=[W]::Log.ToString(); [void][W]::Log.Clear(); L "messages:`r`n$m" }
try{
State 'start'
Start-Process 'ms-settings:easeofaccess-display'; Start-Sleep 12
$root=[Windows.Automation.AutomationElement]::RootElement
$tc=[Windows.Automation.TreeScope]::Descendants
$slider=$null
for($i=0;$i -lt 10 -and !$slider;$i++){ $slider=$root.FindAll($tc,(New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ControlTypeProperty,[Windows.Automation.ControlType]::Slider)))|select -First 1; if(!$slider){Start-Sleep 3} }
L "slider: $($slider.Current.Name) id=$($slider.Current.AutomationId)"
$win=$root.FindFirst([Windows.Automation.TreeScope]::Children,(New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ClassNameProperty,'ApplicationFrameWindow')))
foreach($v in 125,150,225,100){
 if($slider){
  $p=$slider.GetCurrentPattern([Windows.Automation.RangeValuePattern]::Pattern); $p.SetValue($v); Start-Sleep 1
  $bs=$win.FindAll($tc,(New-Object Windows.Automation.PropertyCondition([Windows.Automation.AutomationElement]::ControlTypeProperty,[Windows.Automation.ControlType]::Button)))
  $names=@($bs|%{$_.Current.AutomationId+':'+$_.Current.Name}); 
  $b=$bs|?{$_.Current.AutomationId -match 'TextScaling|Apply' -or $_.Current.Name -match '^(Apply|Pou)'}|select -First 1
  L "buttons: $($names -join '; ')"
  if($b){ $b.GetCurrentPattern([Windows.Automation.InvokePattern]::Pattern).Invoke(); Start-Sleep 12 }
  State "settings app $v"
 }}
# registry only + broadcast
Set-ItemProperty 'HKCU:\Software\Microsoft\Accessibility' TextScaleFactor 150 -Type DWord -ErrorAction SilentlyContinue
if(!(Test-Path 'HKCU:\Software\Microsoft\Accessibility')){ New-Item 'HKCU:\Software\Microsoft\Accessibility'|Out-Null; Set-ItemProperty 'HKCU:\Software\Microsoft\Accessibility' TextScaleFactor 150 -Type DWord }
Start-Sleep 3; State 'registry only 150'
$r=[IntPtr]::Zero; [void][M]::SendMessageTimeout([IntPtr]0xffff,0x1A,[IntPtr]42,'WindowMetrics',2,5000,[ref]$r); Start-Sleep 3; State 'registry + broadcast'
}catch{ L "ERROR $_ $($_.ScriptStackTrace)" }
[IO.File]::WriteAllText("$out\DONE_a","x")
