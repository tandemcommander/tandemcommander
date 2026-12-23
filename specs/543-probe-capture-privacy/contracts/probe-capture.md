# Contract: the shared probe capture helper (feature 543)

Load: `. "$PSScriptRoot\..\..\..\tools\probe_capture.ps1"` (Windows PowerShell 5.1).

| Member of `[TcProbeCapture]` | Result |
|---|---|
| `Neutralize(hwnd)` | prepares the top-level window: grey surface, full repaint. Call once when the window appears if the scenario must not see a later repaint. False = the window did not answer |
| `Window(hwnd)` | the window as Windows renders it (`PrintWindow`, full content); a `Bitmap`, or null |
| `Surface(hwnd)` | the window's own surface without asking for a repaint when it is still prepared; the DWM frame is grey |
| `Client(hwnd)` | the client area of a window or control, from the surface |
| `MaskFrame(hwnd, bitmap)` | greys the DWM frame of a whole-window bitmap; keeps the menu bar |

Rules: a pixel nobody painted is (128,128,128). A window that cannot be prepared gives null, never a picture.
`Save-ProbeCapture -Hwnd <h> -Path <png> [-Mode Window|Surface|Client]` saves and returns true / false.
Other languages: `powershell -NoProfile -ExecutionPolicy Bypass -File tools\probe_capture.ps1 -Hwnd <n> -Path <png> [-Mode …]`,
exit 0 = saved, 1 = refused.
The screen (`CopyFromScreen`, `GetDC(0)` copies) is never read.
