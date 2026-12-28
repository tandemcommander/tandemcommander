# Research: 562

**R1 - Where a wait is allowed.** Decision: only worker threads talk to the device; one lane (thread + connection) for the panel and the operations, one
for previews and the device's icon. Rationale: a driver call that never returns cannot be ended by anybody but the driver; the only safe answer is to
leave its thread alone. Alternatives: `IPortableDevice::Cancel` alone (a driver may ignore it), `TerminateThread` (leaves locks behind).

**R2 - Apartments.** Decision: the worker is in the MTA and creates, uses and releases all device objects itself; the main thread sees only data. So
nothing crosses an apartment, whether the FTM class exists or not. Alternative: objects shared through `CLSID_PortableDeviceFTM` - then the main thread
would still make requests.

**R3 - Unloading the plug-in with a thread left behind.** `_beginthreadex` of the UCRT holds a reference to the module until the thread ends, so the code
stays mapped. The left thread touches only its own data and the shared state it holds a reference to. Measured by the probe row EXIT-HUNG (the end of the program); unloading the plug-in alone while a request hangs is not measured.

**R4 - Painting while waiting.** The panel keeps its old listing until the new one is complete, therefore `WM_PAINT` can be processed while waiting;
input is not. A window whose thread asks for messages is not "not responding" (`IsHungAppWindow`).

**R5 - Cancel in the core.** `CFilesWindow::ChangeAndListPathOnFS`: when `ChangePath` succeeds and the file system is still on the path the panel shows,
the core keeps the original listing; a forced refresh calls `ListCurrentPath`, which hands over the kept listing. A fresh file system answers FALSE and the
panel stays where it was.

**R6 - Bulk reading.** `QueueGetValuesByObjectList` with 100 ids; an object missing in the answer is asked by `GetValues`; an error or 15 s without any
answer turns bulk off for the connection. The rule of 434 stays: one object that cannot be described makes the listing fail.

**R7 - Cached copies.** Key: `<fs>:<path>|<object id>|<size>|<time>`; without a known size and time the copy is not reused. The disk cache clears the
read-only attribute before it deletes. Its names are limited to one component and `MAX_PATH` bytes with the folder: a long name is shortened at a whole
character and keeps its extension (only the name of the temporary copy).

**R8 - Previews.** `WPD_RESOURCE_THUMBNAIL` through `IPortableDeviceResources::GetStream`, at most 4 MB, decoded by WIC. `WPD_RESOURCE_DEFAULT` is never
opened by this path; the log of the simulated device proves it. The icon thread polls `GetCancelProcessing`; the request itself may stay behind.

**R9 - The type icon in *Thumbnails*.** The icon cache is keyed by name, and one file of each extension carries the extension's icon. A file cannot have
both a preview and that icon under one key; the icon of the extension then gets a key of its own (`\<extension>`, no file name can be that).
