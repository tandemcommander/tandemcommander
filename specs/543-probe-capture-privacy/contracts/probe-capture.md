# Contract: the shared probe capture helper (feature 543)

Load: `. "$PSScriptRoot\..\..\..\tools\probe_capture.ps1"` (Windows PowerShell 5.1).

| Member of `[TcProbeCapture]` | Result |
|---|---|
| `Neutralize(hwnd)` | prepares the top-level window: grey surface (read back; filled again until every pixel was seen grey), full repaint. Call once when the window appears if the scenario must not see a later repaint. False = the window did not answer |
| `Window(hwnd[, flags])` | the window as Windows renders it (`PrintWindow`, full content); a `Bitmap`, or null |
| `Surface(hwnd)` | the window's own surface without asking for a repaint when it is still prepared; the DWM frame is grey |
| `Client(hwnd)` | the client area of a window or control, from the surface |
| `RenderedClient(hwnd[, flags])` | the client area as Windows renders it (composed content such as WebView2 too) |
| `WindowCall`, `RenderedClientCall`, `SurfaceCall`, `ClientCall` | the same as delegates, for the C# code of a probe |
| `MaskFrame(hwnd, bitmap)` | greys the DWM frame of a whole-window bitmap; keeps the menu bar |

`flags` are those of `PrintWindow`: 2 (default) as composed, 0 the window paints itself (WM_PRINT). With 0 Windows draws a classic
frame into the surface and removes the mark: the mark is checked before the picture and only the size and the window's events after it, and
the next picture asks the window for a repaint again. `Refusal` is the reason of the last refusal in the process, also one on a worker thread.
A frame is the mark, so `Surface` and `Client` read only the frame and the wanted area, not the whole window. It counts only when it
was read in every row and column of the window that is on a monitor; else the window is prepared before every picture.
Every picture is watched: a window that changed its size or place, was shown or hidden meanwhile is tried again twice, then refused.
With flag 2 a picture that is grey where the surface no longer is comes from before the repaint and is taken again (up to 6 times).

Rules: a pixel nobody painted is (128,128,128), and so is every part of a window outside of the monitors (a maximized window reaches
8 pixels over the edges). A window that cannot be prepared gives null, never a picture.
`Save-ProbeCapture -Hwnd <h> -Path <png> [-Mode Window|Surface|Client|RenderedClient]` saves and returns true / false.
Other languages: `powershell -NoProfile -ExecutionPolicy Bypass -File tools\probe_capture.ps1 -Hwnd <n> -Path <png> [-Mode …]`,
exit 0 = saved, 1 = refused, 2 = wrong arguments.
The screen (`CopyFromScreen`, `GetDC(0)` copies) is never read.
