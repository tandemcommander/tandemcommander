# Fix log - 433 Portables file operations

Backlog item `portable-devices-file-operations` (GitHub issue #36). Branch `433-portables-file-ops`, from `main` at `2e06e1a5`.

## Measurement before (2e06e1a5, by reading)

- `src/plugins/portables/wpdfs.h`: `CWpdFS::SUPPORTED_SERVICES = 0U` - the plug-in advertises only
  `FS_SERVICE_GETFSICON`. The framework's `Delete`, `CopyOrMoveFromFS`, `CopyOrMoveFromDiskToFS`,
  `CreateDir`, `QuickRename` (`fxfs.cpp`) are `_ASSERTE(0); return FALSE;` stubs.
- Reachable from the user action: F5 in a disk panel with the device in the other panel →
  `src/fileswn8.cpp` finds no `FS_SERVICE_COPYFROMDISKTOFS`, leaves the target empty ("no copy/move from disk
  to FS") → the path error box of the issue's screenshot. In the device panel Copy / Move / Delete are
  disabled (`src/mainwnd1.cpp` asks the services).
- No WPD device on the build machine: `Get-PnpDevice -Class WPD` lists only "Unknown" (not present)
  entries; the session is not elevated (no VHD / removable volume can be attached). The probe therefore
  uses a simulated device built into the Debug plug-in (`contracts/fake-device.md`).
- The probe's "before" run on the unchanged build: see *Probe*.

## Decisions

- Scope (spec Clarifications): copy + move both ways, delete, create folder, quick rename on the device;
  device↔device copy, view, properties, attributes are not part of it.
- Safe replace on the disk: temporary file beside the target + `SalReplaceWithTempW` (105).
- Safe replace on the device: rename the old object aside → write the new one → delete the old by its id;
  a failed write renames it back.
- Move: the source goes only after a verified complete copy (sizes); a folder only when emptied.
- Delete: recursive by the plug-in, `PORTABLE_DEVICE_DELETE_NO_RECURSION` per object; a folder that cannot
  be listed whole is not deleted.
- Device names Windows cannot hold: refused (`SalIsValidFileNameComponent`), never altered.

## Work

(continues below)
