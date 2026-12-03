# Contract: plug-in interface 111 (feature 449)

**Status**: binding for the core and every plug-in built against interface 111.
**Decided by**: the maintainer, clarify Q003 (2026-12-03).

## Version

- `LAST_VERSION_OF_SALAMANDER` 110 → **111** (`src/plugins/shared/spl_vers.h`), history line:
  `111 - after 0.4.0 (feature 449): ViewFileW, EditFileW, OpenCommandShellW, CompareFilesW and
  GetIconSet appended at the end of CSalamanderGeneralAbstract, the SAL_ICONSET_* constants
  added. Pure vtable append - plugins built for 104-110 keep loading and running unchanged. See
  specs/449-git-client-plugin/contracts/plugin-api-111.md`.
- `REQUIRE_LAST_VERSION_OF_SALAMANDER` names interface 111 "first shipped after version 0.4.0".
- `architecture/06-plugin-architecture.md` version table gets the row.

## Methods (appended in this order after `SetViewerFindStateW`)

All five may be called **from any thread**. Paths are wide-character, absolute Windows paths
(`C:\…`, `\\server\share\…`, long paths with or without `\\?\`). A path the core cannot handle
is refused (FALSE), never cut (CLAUDE.md). A call from a thread other than the main thread is
marshalled to the main thread by the core (a copied request posted to the main window); the
call returns as soon as the request is accepted — TRUE means "accepted and the action will be
attempted", errors after that are shown by the core as it shows them for the same action
started in a panel.

```cpp
// Opens 'fullName' with the viewer the user's F3 associations choose for it (Options >
// Viewers), exactly as the Find window's View does for a found file. FALSE: no file name,
// the file does not exist, or the request could not be queued.
virtual BOOL WINAPI ViewFileW(const WCHAR* fullName) = 0;

// Opens 'fullName' with the editor of the user's F4 associations (Options > Editors), as the
// Find window's Edit does. FALSE as ViewFileW.
virtual BOOL WINAPI EditFileW(const WCHAR* fullName) = 0;

// Opens the Command Shell (feature 071, the user's preset, Options > Command Shell) in
// 'folder'. FALSE: not an existing folder, or the request could not be queued.
virtual BOOL WINAPI OpenCommandShellW(const WCHAR* folder) = 0;

// Compares two files in File Comparator, loading the plug-in when it is not loaded. FALSE:
// a file does not exist, File Comparator is not installed / is disabled, or the request could
// not be queued.
virtual BOOL WINAPI CompareFilesW(const WCHAR* first, const WCHAR* second) = 0;

// The icon style chosen in Options > Appearance: SAL_ICONSET_CLASSIC (1) or
// SAL_ICONSET_FLUENT (0). Any thread; never fails.
virtual int WINAPI GetIconSet() = 0;
```

```cpp
#define SAL_ICONSET_FLUENT 0  // the default
#define SAL_ICONSET_CLASSIC 1 // the look of 0.2.0
```

*Amended during implementation (autonomous run, 2026-12-03):* the values are the core's own
(feature 416, `src/common/saliconset.h` - Fluent 0, Classic 1); the first draft had them
swapped, which would have redefined the core's macros with other values.

## Behaviour rules

- **No side effect on the panels**: none of the five changes a panel's path, focus or
  selection.
- **Main thread busy**: a request posted while the main thread is busy (a dialog, an operation)
  runs when it becomes idle (the `SalamanderBusy` rule 421 — decided in the idle part of the main
  loop), in the order of arrival.
- **Plug-ins built for 110 and older** never see the methods; a plug-in that wants to run on an
  older core checks `SalamanderVersion >= 111` before calling them (in-tree plug-ins require the
  current version anyway).
- **Unicode**: names outside the ANSI code page work (UTF-16 in, WTF-8 inside the core).

## Tests

- `saltests`: the request-queue rule (pure: copy, order, refusal of empty / relative paths).
- Probe of 449 I1: View, Edit, Terminal and Compare reached from the Git window on the hidden
  desktop (viewer window appears for a `.txt`, the editor association runs, the Command Shell
  window appears in the repository root, File Comparator opens with both files).
