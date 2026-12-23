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
        [TcProbeCapture]::RenderedClient($hwnd)  the same with composed content (WebView2)
        Save-ProbeCapture -Hwnd $hwnd -Path x.png [-Mode Window|Surface|Client|RenderedClient]
    A picture that cannot be guaranteed is refused: null, or false;
    [TcProbeCapture]::Refusal says why.

    Other languages run it as a script with -Hwnd and -Path (on the same
    desktop): exit code 0 = saved, 1 = refused, 2 = wrong arguments.
    -Hwnd  the window handle as a number (decimal or 0x...)
    -Path  the file to write: PNG, or a 32-bit BMP when the name ends with .bmp
    -Mode  Window (default), Surface, Client or RenderedClient

.EXAMPLE
    . "$PSScriptRoot\..\..\..\tools\probe_capture.ps1"
    if (-not (Save-ProbeCapture -Hwnd $dlg -Path "$OutDir\dialog.png")) { "FAIL no picture" }
#>

# no param(): dot-sourcing it would overwrite the caller's $Path and $Mode
if (-not ('TcProbeCapture' -as [type])) {
    Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition ([IO.File]::ReadAllText((Join-Path $PSScriptRoot 'probe_capture.cs')))
}

function Save-ProbeCapture {
    param([Parameter(Mandatory = $true)][IntPtr]$Hwnd, [Parameter(Mandatory = $true)][string]$Path,
        [ValidateSet('Window', 'Surface', 'Client', 'RenderedClient')][string]$Mode = 'Window')
    $bmp = [TcProbeCapture]::$Mode($Hwnd)
    if ($null -eq $bmp) { return $false }
    $format = if ($Path -like '*.bmp') { [System.Drawing.Imaging.ImageFormat]::Bmp } else { [System.Drawing.Imaging.ImageFormat]::Png }
    try { $bmp.Save($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($Path), $format) }
    finally { $bmp.Dispose() }
    return $true
}

function Invoke-ProbeCaptureCommand([object[]]$Arguments) {
    $o = @{ '-Mode' = 'Window' }
    for ($i = 0; $i + 1 -lt $Arguments.Count; $i += 2) { $o[[string]$Arguments[$i]] = [string]$Arguments[$i + 1] }
    if (($Arguments.Count % 2) -or -not $o['-Hwnd'] -or -not $o['-Path'] -or $o.Count -ne 3) {
        [Console]::Error.WriteLine('usage: probe_capture.ps1 -Hwnd <n> -Path <png> [-Mode Window|Surface|Client|RenderedClient]')
        return 2
    }
    $h = if ($o['-Hwnd'] -match '^0x') { [Convert]::ToInt64($o['-Hwnd'], 16) } else { [long]$o['-Hwnd'] }
    if (Save-ProbeCapture -Hwnd ([IntPtr]$h) -Path $o['-Path'] -Mode $o['-Mode']) { return 0 }
    [Console]::Error.WriteLine("probe_capture: refused, window $($o['-Hwnd']): $([TcProbeCapture]::Refusal)")
    return 1
}

if ($MyInvocation.InvocationName -ne '.') { exit (Invoke-ProbeCaptureCommand $args) }
