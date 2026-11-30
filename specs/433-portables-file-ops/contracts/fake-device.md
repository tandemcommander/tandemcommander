# Contract - the simulated portable device (Debug build only)

Compiled only when `_DEBUG` is defined (`src/plugins/portables/wpdfake.cpp`); the Release plug-in contains
no trace of it. Switched on per process by the environment variable `TC_WPD_FAKE_DEVICE` = an existing
folder (absolute path). Nothing is stored; nothing leaves the machine.

## What the program sees

- One more device in the Portable Devices root, PnP id `tcfake:device`, friendly name **TC Fake Device**,
  manufacturer "Tandem Commander", model "Simulated device", type phone.
- It has one storage **Internal storage** (functional object, category STORAGE) whose content is the folder.
- Files and folders under it are objects with ids `o1`, `o2`, ... handed out on first sight and kept for
  the process life; a rename keeps the id (as a real MTP handle).

## Interfaces implemented (the rest return `E_NOTIMPL`)

| Interface | Methods |
|---|---|
| `IPortableDevice` | `Open`, `Content`, `Close`, `Cancel`, `GetPnPDeviceID` |
| `IPortableDeviceContent` | `EnumObjects`, `Properties`, `Transfer`, `CreateObjectWithPropertiesOnly` (folders), `CreateObjectWithPropertiesAndData` (files), `Delete` (`NO_RECURSION` refuses a non-empty folder), `Cancel` |
| `IPortableDeviceProperties` | `GetValues`, `SetValues` (`WPD_OBJECT_ORIGINAL_FILE_NAME` = rename, refused when the name exists) |
| `IPortableDeviceResources` | `GetStream` (`WPD_RESOURCE_DEFAULT`, read) |
| `IPortableDeviceDataStream` | `Write`, `Commit` (refused unless exactly `WPD_OBJECT_SIZE` bytes arrived; refused when the name exists), `GetObjectID`, `Release` without commit discards |
| `IEnumPortableDeviceObjectIDs` | `Next`, `Reset`, `Skip`, `Clone` (`E_NOTIMPL`) |

## Failure seams (by the object's name)

| Name prefix | Effect |
|---|---|
| `~failread` | its read stream fails after the first chunk (`E_FAIL`) |
| `~failwrite` | the commit of a new object of that name fails (`E_FAIL`), nothing is created |
| `~norename` | a rename of that object is refused (`E_ACCESSDENIED`) |
| `~nodelete` | a delete of that object is refused (`E_ACCESSDENIED`) |
| `~shortread` | its read stream ends after the first chunk with `S_OK` and no data (a device stopping early without an error) |
| `~badsize` | the object reports `WPD_OBJECT_SIZE` one byte too big |
| `~failprops` | its properties cannot be read (`GetValues` fails) |

`WPD_DEVICE_PROTOCOL` is "MTP: 1.00", or the value of the environment variable `TC_WPD_FAKE_PROTOCOL`
("MSC:" = a mass-storage device such as a USB stick).
