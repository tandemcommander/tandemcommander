# Implementation Plan: Look at the photos on a phone - large folders, viewing, opening, thumbnails

**Branch**: `562-phone-view-thumbnails` | **Date**: 2026-12-28 | **Spec**: [spec.md](spec.md)

## Summary

1. **Every request to a device leaves the main thread.** A new layer (`wpdsession.*`) gives each device a worker thread with a connection of its own;
   the main thread waits for it with the standard wait window, paints its windows meanwhile and can stop waiting. A request that does not end is left
   behind with its thread; the next one gets a new thread and a new connection. The file operations of 433 use the same layer through `CWpdObjects`.
2. **Listing**: ids in batches, properties in bulk (`IPortableDevicePropertiesBulk`), one by one where the driver has none. A folder is read whole into
   memory in `ChangePath`; `ListCurrentPath` only hands it over. A cancel keeps the listing the panel has.
3. **F3 and Enter**: a whole copy in the program's disk cache, read-only, under a safe local name; then the viewer or the associated program.
4. **Thumbnails**: plug-in interface 114 (two methods appended to `CPluginDataInterfaceAbstract`); Portables answers from `WPD_RESOURCE_THUMBNAIL`.
5. **Simulated device**: a control file with delays, requests that never return, a lost device, no bulk; previews; a log of requests; real devices stay out.

Maintainer decisions followed: an opened file is only for reading, nothing is written back (3); previews in *Thumbnails* only, *Tiles* unchanged (4); a
picture without a ready thumbnail keeps its type icon, the whole picture is never read for one (4); a cancelled listing returns to the previous folder,
never a part (2).

## Technical Context

**Language/Version**: C++20 (MSVC v143), Windows Portable Devices API, WIC for the previews
**Primary Dependencies**: none new (WIC is a part of Windows)
**Storage**: temporary copies in the program's disk cache (`%TEMP%`), as for the other file systems
**Testing**: `saltests` (`salwpdrules.h`), hidden-desktop probe `probe/wpd562_probe.ps1` with the portable Debug edition, regression `wpd433_probe.ps1`
**Target Platform**: Windows 11 x64
**Project Type**: desktop application, plug-in `portables` and the core's panel
**Performance Goals**: 3,000 files at 20 ms per request: a tenth of the former time or less with bulk reading
**Constraints**: plug-in interface append-only; only the simulated device is used; no thread is ever terminated
**Scale/Scope**: the plug-in, five places of the core (listing, icon thread, drawing, encapsulation, version), 11 languages for the new texts

## Constitution Check

| Principle | |
|---|---|
| I. Build reproducibility | no new component |
| II. Backward compatibility | the core calls the new methods only for plug-ins built for 114 or later |
| III. Incremental modernization | one new layer in the plug-in; its operations keep their form |
| IV. Windows | documented interfaces only |
| V. Plug-in architecture | append-only, contract [plugin-api-114.md](contracts/plugin-api-114.md) |
| VI. UI consistency | the standard wait window, the messages of the plug-in |

No violation. Re-checked after the design: the same.

## Project Structure

```text
src/plugins/portables/wpdsession.h/.cpp   lanes (worker threads), tasks, the waiting, the connection, listing in bulk
src/plugins/portables/wpdobjects.*        the primitives of 433 run on a lane
src/plugins/portables/device.*            device list read on lanes; items keep their device
src/plugins/portables/fxfs.*              ChangePath reads, shortens in one place, keeps the listing on a cancel
src/plugins/portables/wpdfs*.*            enumerators in memory; ViewFile, ExecuteItem, thumbnails
src/plugins/portables/wpdview.h/.cpp      temporary copies, previews
src/plugins/portables/wpdfake.cpp         control file, log, bulk, previews (Debug)
src/plugins/shared/spl_com.h, spl_vers.h  interface 114
src/plugins.h, fileswn1/3/4/b.cpp         thumbnails of a file system in the panel
src/common/salwpdrules.h, src/saltests/   the pure rules and their tests
```
