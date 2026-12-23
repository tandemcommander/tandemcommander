<#
.SYNOPSIS
    Takes a picture of a window for a GUI probe; the picture never shows the
    screen of the person working on this computer.

.DESCRIPTION
    The surface of a window starts as a copy of the real screen, also on the
    hidden desktop of the probes, and everything the window does not paint
    keeps it - in a copy from the window DC and in PrintWindow. This helper
    fills the surface grey first, so what nobody painted is grey (128,128,128).
    It is the only way a probe takes a picture: tools\check_probe_captures.py
    fails the build for a script that calls PrintWindow, GetWindowDC, GetDC or
    CopyFromScreen itself. Contract:
    specs\543-probe-capture-privacy\contracts\probe-capture.md.

    Dot-source it in a probe (Windows PowerShell 5.1) and use
        [TcProbeCapture]::Neutralize($hwnd)   once when the window appears, when
                                              the scenario must not see a repaint later
        [TcProbeCapture]::Window($hwnd)       the window as Windows renders it
        [TcProbeCapture]::Surface($hwnd)      what it painted, without a repaint
        [TcProbeCapture]::Client($hwnd)       the client area of a window or control
        Save-ProbeCapture -Hwnd $hwnd -Path x.png [-Mode Window|Surface|Client]
    A picture that cannot be guaranteed is refused: null, or false.

    Other languages run it as a script with -Hwnd and -Path (on the same
    desktop): exit code 0 = saved, 1 = refused.

.PARAMETER Hwnd
    The window handle as a number (decimal or 0x...).
.PARAMETER Path
    The PNG file to write.
.PARAMETER Mode
    Window (default), Surface or Client.
.EXAMPLE
    . "$PSScriptRoot\..\..\..\tools\probe_capture.ps1"
    if (-not (Save-ProbeCapture -Hwnd $dlg -Path "$OutDir\dialog.png")) { "FAIL no picture" }
#>
param([string]$Hwnd, [string]$Path, [ValidateSet('Window', 'Surface', 'Client')][string]$Mode = 'Window')

if (-not ('TcProbeCapture' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition ([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'probe_capture.cs')))
}

function Save-ProbeCapture {
    param([Parameter(Mandatory = $true)][IntPtr]$Hwnd, [Parameter(Mandatory = $true)][string]$Path,
        [ValidateSet('Window', 'Surface', 'Client')][string]$Mode = 'Window')
    $bmp = [TcProbeCapture]::$Mode($Hwnd)
    if ($null -eq $bmp) { return $false }
    try { $bmp.Save($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path), [System.Drawing.Imaging.ImageFormat]::Png) }
    finally { $bmp.Dispose() }
    return $true
}

if ($Hwnd -and $Path) {
    $n = if ($Hwnd -match '^0x') { [Convert]::ToInt64($Hwnd, 16) } else { [long]$Hwnd }
    if (Save-ProbeCapture -Hwnd ([IntPtr]$n) -Path $Path -Mode $Mode) { exit 0 }
    [Console]::Error.WriteLine("probe_capture: refused, the window $Hwnd could not be prepared")
    exit 1
}
