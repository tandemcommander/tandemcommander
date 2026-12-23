# Contract - DPI in the core (feature 536)

1. A core thread that creates windows calls `SalDpiEnterThread()` first. A thread that does not is system aware.
2. A window that is alone on its thread calls `SalDpiSetThreadDpi(SalDpiOfWindow(HWindow))` at its creation and with the new value at `WM_DPICHANGED`.
3. Sizes come from `GetSystemDPI()` / `GetIconSizeForSystemDPI()` / `GetScaleForSystemDPI()` (the calling thread's DPI), window-bound ones from `SalDpiOfWindow(hwnd)`; never from `GetDeviceCaps(LOGPIXELS*)`. Scroll bar and similar metrics: `SalDpiMetric(SM_*)`.
4. A dialog that stores pixel metrics for its layout calls `SalDpiOwnDialogScaling(HWindow)` in `WM_INITDIALOG` and scales them at `WM_DPICHANGED`; other dialogs do nothing.
5. A rectangle handed to a plug-in (viewer placement) is in system coordinates: `SalDpiRectToSystem`.
6. Plug-ins: no change. A plug-in thread is system aware unless it enters the per-monitor mode itself (architecture 11).
