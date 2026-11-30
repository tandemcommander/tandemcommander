# Research - 433 Portables file operations

## R1. Why nothing works (measured at 2e06e1a5, by reading)

- `src/plugins/portables/wpdfs.h`: `CWpdFS::SUPPORTED_SERVICES = 0U`; `TFxPluginFSInterface::GetSupportedServices`
  returns it `| FS_SERVICE_GETFSICON`. The framework's `CFxPluginFSInterface::Delete`, `CopyOrMoveFromFS`,
  `CopyOrMoveFromDiskToFS`, `CreateDir`, `QuickRename` (`fxfs.cpp`) are `_ASSERTE(0); return FALSE;` stubs.
- Core consequences: `src/fileswn8.cpp` (copy from a disk panel, target panel = plug-in FS): no
  `FS_SERVICE_COPYFROMDISKTOFS` → `path[0] = 0` ("no copy/move from disk to FS") - the dialog opens with an
  empty target and OK gives a path error box (the screenshot of issue #36). `src/mainwnd1.cpp` enables
  Copy / Move / Delete of a plug-in panel only by the services → disabled in the device panel.
- No WPD device on the build machine (`Get-PnpDevice -Class WPD`: all "Unknown"), not elevated - no USB
  storage or VHD can be attached to get a WPD volume.

Decision: implement the services in the plug-in; verify with a simulated device in the Debug build.

## R2. The WPD calls (Microsoft's WpdApiSample, ContentTransfer.cpp / ContentEnumeration.cpp)

| Operation | Call |
|---|---|
| list a folder | `IPortableDeviceContent::EnumObjects(0, parentId, NULL, &enum)` + `IPortableDeviceProperties::GetValues(id, keys)` (name: `WPD_OBJECT_ORIGINAL_FILE_NAME`, else `WPD_OBJECT_NAME`; `WPD_OBJECT_CONTENT_TYPE`; `WPD_OBJECT_SIZE`) - the plug-in's enumerators already do this |
| read a file | `IPortableDeviceContent::Transfer(&res)`; `res->GetStream(id, WPD_RESOURCE_DEFAULT, STGM_READ, &optimal, &stream)`; `Read` until 0 bytes |
| write a file | values `WPD_OBJECT_PARENT_ID`, `WPD_OBJECT_SIZE` (exact), `WPD_OBJECT_ORIGINAL_FILE_NAME`, `WPD_OBJECT_NAME`; `CreateObjectWithPropertiesAndData(values, &stream, &optimal, NULL)`; `Write` in chunks; `IPortableDeviceDataStream::Commit(STGM_DEFAULT)`; `GetObjectID` |
| create a folder | values parent, name, original file name, `WPD_OBJECT_CONTENT_TYPE = WPD_CONTENT_TYPE_FOLDER`, `WPD_OBJECT_FORMAT = WPD_OBJECT_FORMAT_PROPERTIES_ONLY`; `CreateObjectWithPropertiesOnly(values, &newId)` |
| delete | `IPortableDevicePropVariantCollection` with the id (VT_LPWSTR); `Delete(PORTABLE_DEVICE_DELETE_NO_RECURSION, coll, &results)`; `S_FALSE` → the per-object `VT_ERROR` in `results` |
| rename | `IPortableDeviceProperties::SetValues(id, {WPD_OBJECT_ORIGINAL_FILE_NAME = new})`; `S_FALSE` → per-key error in the result values |

- **Write properties**: name + exact size only, no content type / format (what the MediaDevices library sends
  to Android phones, which accept it; a wrong media type is refused by some devices). Recorded as an
  assumption; the real-phone check is owed to a person.
- **Delete without recursion**: `PORTABLE_DEVICE_DELETE_WITH_RECURSION` is optional for drivers; the plug-in
  walks the tree itself and deletes a folder only when it is empty - also the project's rule (133: a folder
  is removed only when everything in it is known to be gone).
- **Identity**: WPD object ids are the driver's handles, not names; a rename keeps the id. The safe overwrite
  on the device relies on it (rename the old object aside, write the new one, delete the old by its id).
- **Sizes**: a move from the device removes the source only when the bytes read equal `WPD_OBJECT_SIZE`
  (a device that reports no size: the source stays and the user is told). A move to the device removes
  the local file only when the new object, read back by its id, reports the local size.

## R3. The plug-in protocol (spl_fs.h, the SFTP plug-in as the project's own pattern)

- `CopyOrMoveFromFS`: mode 1 → `FALSE` (the standard dialog with the core's proposed disk path); mode 2 →
  `FALSE` + `cancelOrHandlePath = TRUE`, `operationMask = FALSE` - the core parses the Windows path
  (creates missing folders after asking, refuses a mask, an FS or archive target with its own message) and
  calls mode 3 with "dir\0\0"; mode 4 → `FALSE` (dialog again); mode 5 (drop) → the target when it is a
  Windows path, else refused.
- `CopyOrMoveFromDiskToFS`: mode 1 → the FS's current path `pd:<path>` as the proposal; modes 2 / 3 → the
  target path is resolved from the string alone (the FS may be a fresh one, opened only for this call);
  a target that is not an existing folder inside a storage → message + `invalidPathOrCancel = TRUE` +
  `FALSE` (the user corrects it); a trailing `*.*` / `*` mask is dropped, any other mask refused.
- `Delete`: mode 1 → `FALSE` (the core asks), mode 2 → delete.
- `CreateDir` / `QuickRename`: mode 1 → `FALSE` (standard dialog), mode 2 → act; on a refusal the name is
  returned for correction.
- Selected items: `GetPanelSelectedItem` / `GetPanelFocusedItem`; `CFileData::PluginData` is the panel's
  `CFxItem` (`CallReleaseForFiles/Dirs` are TRUE in the framework) - a `CWpdBaseContentItem` with its device
  and object id at the content level.
- Feedback: `CreateSafeWaitWindow` / `SetSafeWaitWindowText` / `GetSafeWaitWindowClosePressed`;
  `DialogOverwrite`, `DialogError`, `DialogQuestion` (Skip all / Yes all state kept per operation);
  `PostRefreshPanelFS(this)` for the device panel; `PostChangeOnPathNotification(dir, TRUE)` for a disk
  target or source.

## R4. Local files (rules 105, 097, 222)

- New local file: `CreateFileW(CREATE_NEW)`; existing one (after Yes): a temporary file beside it
  (`SalCreateTempNextToW` pattern of SFTP → the header `salsafereplace.h`), then `SalReplaceWithTempW`.
  A failed read deletes only the temporary / new file.
- A device name is checked with `SalIsValidFileNameComponent` (feature 222: 255 UTF-16 units, reserved
  names, `*?\/<>|":`, trailing dots / spaces) - refused, never changed.
- Paths: UTF-8 (WTF-8) from the core → wide by `SplU8ToW`; the joins are heap strings (`std::wstring`), no
  fixed buffer cuts anything; the core's own 2 * MAX_PATH buffers are measured before they are written.

## R5. Verification without a phone

A simulated device compiled only with `_DEBUG` (`wpdfake.cpp`): when `TC_WPD_FAKE_DEVICE` names a folder,
the device list gets one more device whose `IPortableDevice` / `IPortableDeviceContent` /
`IPortableDeviceProperties` / `IPortableDeviceResources` / `IPortableDeviceDataStream` are the plug-in's own
COM objects over that folder (one storage = the folder). Object ids are handles (`o1`, `o2`, ...) kept
across a rename, so the overwrite sequence is checked as it runs on a device. Failure seams by name
prefix: a read of `~failread*` fails after the first chunk, a commit of `~failwrite*` fails, a rename of
`~norename*` is refused. Property bags are the system's (`CLSID_PortableDeviceValues`, in-process, no
device needed).

Alternatives rejected: a mounted ISO / VHD as WPD volume (needs elevation or a removable disk; and an ISO is
read-only); the Android emulator (it exposes no MTP to the host).

## R6. Translations

New strings in the plug-in's language module (`portables`): the module is refreshed by stop-rules §2.13
(the merge sends the English texts to DeepL, formal register).
