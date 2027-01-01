# Plugin Architecture

## Plugin System Overview

Open Salamander uses a DLL-based plugin architecture where each plugin is a dynamically loaded library that communicates with the host application through a well-defined C++ abstract interface (virtual method tables).

### File Types

- **`.spl` (Salamander Plugin Library)** -- The compiled plugin DLL. Despite the custom extension, these are standard Windows DLLs built as `ConfigurationType=DynamicLibrary`. The extension is set via `<TargetExt>.spl</TargetExt>` in the shared property sheets.
- **`.slg` (Salamander Language)** -- Resource-only DLLs containing localized strings, dialogs, and other UI resources. Each plugin has a corresponding `lang_<plugin>` project that produces the `.slg` file.

### Dual-Project Pattern

Every plugin consists of two Visual Studio projects:

| Project | Output | Purpose |
|---------|--------|---------|
| `<name>.vcxproj` | `<name>.spl` | Plugin code and logic |
| `lang_<name>.vcxproj` | `lang_<name>.slg` | Localized resources (strings, dialogs) |

This separation allows shipping multiple language packs without recompiling plugin code. The plugin loads its language module at startup via `CSalamanderPluginEntryAbstract::LoadLanguageModule()`, which searches for an `.slg` file matching the current Salamander UI language.

---

## Plugin API Headers

All plugin API headers reside in `src/plugins/shared/` and form the Open Salamander SDK. They use 4-byte structure packing (`#pragma pack(4)`) to ensure binary compatibility regardless of project settings.

| Header | Purpose |
|--------|---------|
| `spl_base.h` | Core plugin interface. Defines `CPluginInterfaceAbstract` (the main interface every plugin must implement), `CSalamanderPluginEntryAbstract` (passed to the entry point), FUNCTION_xxx capability flags, LOADINFO_xxx constants, and safe memory/string wrappers. |
| `spl_com.h` | Common types and the directory abstraction. Defines `CQuadWord` (64-bit file sizes), `CSalamanderDirectoryAbstract` (directory tree representation), and the `SalamanderVersion` global. |
| `spl_gen.h` | General-purpose Salamander services via `CSalamanderGeneralAbstract`. Provides message boxes, file operations, path manipulation, clipboard, progress dialogs, password manager, viewer helpers, and hundreds of utility methods available to all plugin types. |
| `spl_arc.h` | Archiver plugin interface. Defines `CPluginInterfaceForArchiverAbstract` with methods for listing archive contents, extracting, packing, deleting, and unpacking files within archives. |
| `spl_view.h` | Viewer plugin interface. Defines `CPluginInterfaceForViewerAbstract` with the `ViewFile()` method for opening files in custom viewer windows, including file locking and cache integration. |
| `spl_menu.h` | Menu extension interface. Defines `CSalamanderBuildMenuAbstract` for plugins that add items to the Salamander menu (menu items, submenus, icons, hotkeys). |
| `spl_fs.h` | File system plugin interface. Defines `CPluginFSInterfaceAbstract` and `CSalamanderForViewFileOnFSAbstract` for plugins that implement virtual file systems (FTP, network shares, etc.) with disk-cache support. |
| `spl_gui.h` | GUI toolkit interface. Defines window messages (WM_USER+200..399 range), toolbar messages, and abstractions for menus, toolbars, and other UI elements that plugins can use. |
| `spl_thum.h` | Thumbnail loader interface. Defines `CSalamanderThumbnailMakerAbstract` for plugins that generate thumbnail previews, with support for image transformations (rotation, mirroring) and progressive loading. |
| `spl_file.h` | Safe file operations interface. Defines `CSalamanderSafeFileAbstract` providing error-handled file I/O (open, create, read, write, seek) with automatic retry/skip/cancel dialogs and handle recovery on network failures. |
| `spl_crypt.h` | Cryptography interface. Provides AES encryption and SHA1 hashing via Salamander's built-in libraries. Defines key/salt/MAC length macros for AES modes 1-3. |
| `spl_zlib.h` | ZLIB compression interface. Simplified wrapper around zlib for deflate/inflate operations, exposed as `CSalZLIB` with standard flush modes and error codes. |
| `spl_bzip2.h` | BZIP2 compression interface. Simplified wrapper around bzip2 for compress/decompress operations with standard action types and error codes. |
| `spl_vers.h` | Version information. Defines `VERSINFO_SALAMANDER_MAJOR` (currently 5), minor version numbers, platform strings (`x86`/`x64`), and macros for generating version strings in both plugin code and `.rc` resource files. |

### Key Interfaces and Capability Flags

A plugin declares its capabilities via `FUNCTION_xxx` flags passed to `SetBasicPluginData()`:

```
FUNCTION_PANELARCHIVERVIEW   0x0001  -- Can list archive contents in a panel
FUNCTION_PANELARCHIVEREDIT   0x0002  -- Can modify archive contents
FUNCTION_CUSTOMARCHIVERPACK  0x0004  -- Custom packing support
FUNCTION_CUSTOMARCHIVERUNPACK 0x0008 -- Custom unpacking support
FUNCTION_CONFIGURATION       0x0010  -- Has a configuration dialog
FUNCTION_LOADSAVECONFIGURATION 0x0020 -- Persists configuration to registry
FUNCTION_VIEWER              0x0040  -- Provides a file viewer
FUNCTION_FILESYSTEM          0x0080  -- Implements a virtual file system
FUNCTION_DYNAMICMENUEXT      0x0100  -- Adds dynamic menu items
```

Based on these flags, Salamander calls the corresponding `GetInterfaceForXxx()` methods on `CPluginInterfaceAbstract`:
- `GetInterfaceForArchiver()` returns `CPluginInterfaceForArchiverAbstract*`
- `GetInterfaceForViewer()` returns `CPluginInterfaceForViewerAbstract*`
- `GetInterfaceForMenuExt()` returns `CPluginInterfaceForMenuExtAbstract*`
- `GetInterfaceForFS()` returns `CPluginFSInterfaceAbstract*`
- `GetInterfaceForThumbLoader()` returns `CPluginInterfaceForThumbLoaderAbstract*`

---

## Plugin Build Configuration

### Property Sheet Hierarchy

Each plugin `.vcxproj` imports a chain of MSBuild property sheets. For example, the ZIP plugin (Debug|Win32) imports:

```
x86.props                    -- Platform-specific settings (ShortPlatform macro)
  plugin_base.props          -- Common plugin settings (output dir, .spl extension, etc.)
    plugin_debug.props       -- Debug-specific settings (no optimization, ASLR disabled)
  zip.props                  -- Plugin-specific overrides
```

Release builds substitute `plugin_release.props` for `plugin_debug.props`.

### plugin_base.props -- Common Settings

Defined in `src/plugins/shared/vcxproj/plugin_base.props`:

- **Output directory**: `$(OPENSAL_BUILD_DIR)tandemcommander\$(Configuration)_$(ShortPlatform)\plugins\$(ProjectName)\`
- **Target extension**: `.spl`
- **Compiler flags**: `/MP` (multi-process compilation), `/J` (default char is unsigned)
- **Include path**: `..\..\shared` (the shared plugin SDK headers)
- **Preprocessor**: `_MT;WIN32;_WINDOWS;_USRDLL`
- **Precompiled header**: `precomp.h`
- **Linker**: Links `comctl32.lib`, references `..\$(ProjectName).def` for module definition
- **Manifest generation**: Disabled (`GenerateManifest=false`, `EmbedManifest=false`)
- **Import library**: Ignored (`IgnoreImportLibrary=true`) since plugins are loaded dynamically

### plugin_debug.props -- Debug Settings

- **Optimization**: Disabled
- **Preprocessor**: `_DEBUG;TRACE_ENABLE;MHANDLES_ENABLE;_CRTDBG_MAP_ALLOC;_ALLOW_RTCc_IN_STL`
- **Runtime library**: MultiThreadedDebugDLL (`/MDd`)
- **Smaller type check**: Enabled
- **ASLR disabled**: `<RandomizedBaseAddress>false</RandomizedBaseAddress>`
- **Fixed base address**: Loaded from `baseaddr_$(ShortPlatform).txt` keyed by project name

### plugin_release.props -- Release Settings

- **Optimization**: MaxSpeed (`/O2`), intrinsic functions, function-level linking
- **Preprocessor**: `NDEBUG`
- **Runtime library**: MultiThreadedDLL (`/MD`)
- **ASLR enabled**: `<RandomizedBaseAddress>true</RandomizedBaseAddress>`
- **Link-time code generation**: Enabled (whole-program optimization)
- **COMDAT folding and reference elimination**: Enabled
- **Code signing**: Post-build step runs `sign_with_retry.cmd` on the output

### Visual C++ Runtime (application-local, feature 077)

The Release tree ships `vcruntime140.dll`, `vcruntime140_1.dll`,
`msvcp140.dll` and `concrt140.dll` next to `tandemcommander.exe`
(`build.cmd release` copies them from the Visual Studio installation that
built the product; see `03-build-pipeline.md`). Because the loader searches
the application directory first and a DLL name already loaded is reused
process-wide, **every plugin runs on the shipped runtime, never on a
system-wide copy, even a newer one**. (Since feature 560 the four files are
found through `src\manifest_release.xml`; the program's folder is not searched
for anything else.) Consequences for plugin authors:

- build plugins with a toolset **no newer than the shipped runtime**
  (14.40 for 0.1.x; the exact version is the file version of the tree's
  `vcruntime140.dll`). A plugin that needs a newer `msvcp140.dll` export
  fails to load even on a machine that has the newer redistributable
  installed;
- a plugin must not ship its own copy of these DLLs in `plugins\<name>\`
  (ignored for the already-loaded names, and it could shadow the
  application's copy for others);
- `tools\check_runtime_deps.py` fails the build if a shipped plugin imports
  a runtime DLL that is not in the tree root (for example
  `msvcp140_atomic_wait.dll`); add the file to the list in
  `src\vcxproj\copy_vc_runtime.cmd` and to `src\manifest_release.xml` in that
  case (`tools\check_dll_loads.py` compares the two).

### Module Definition (.def) Files

Each plugin has a `.def` file (e.g., `src/plugins/zip/zip.def`) that controls DLL exports:

```
LIBRARY ZIP.SPL

EXPORTS SalamanderPluginEntry
EXPORTS SalamanderPluginGetReqVer
```

Every plugin must export:
- **`SalamanderPluginEntry`** -- The main entry point called by Salamander after loading the DLL. Receives a `CSalamanderPluginEntryAbstract*` and must return a `CPluginInterfaceAbstract*`.
- **`SalamanderPluginGetReqVer`** -- Returns the minimum Salamander version required by the plugin. Plugins that do not export this are treated as built for versions older than 2.5 beta 2.

An optional third export, `SalamanderPluginGetSDKVer`, allows a plugin to declare compatibility with a newer SDK version than the minimum it requires (for backward compatibility with older Salamander builds).

### Base Address Mapping (Debug Builds)

In debug builds, ASLR is disabled and each module is assigned a fixed base address from `src/plugins/shared/baseaddr_x86.txt` (and the x64 equivalent). This makes memory-leak debugging easier because unloaded modules reload at the same address, allowing proper symbol resolution.

Address ranges are organized as:

| Range | Usage |
|-------|-------|
| `0x04000000` | `salamand` (the main executable) |
| `0x20100000` -- `0x29Exxxxx` | Plugin DLLs (each spaced 0x100000 apart) |
| `0x30000000` -- `0x39Cxxxxx` | Language modules (`lang_*`) |

Example assignments:

```
salamand        0x04000000
demoplug        0x20100000
lang_demoplug   0x30100000
zip             0x21100000
lang_zip        0x31100000
ftp             0x23100000    0x001000000   (oversized allocation)
pictview        0x20600000
lang_pictview   0x30600000
```

---

## Complete Plugin Inventory

The source tree contains 28 plugin directories under `src/plugins/` (8 obsolete plugins were removed in feature 007). Each plugin (except `shared`) has a `.vcxproj` and corresponding `lang_` project. Which plugins are compiled and shipped is decided by `plugins.cfg` in the repository root (18 enabled / 10 disabled by default); see `specs/007-plugin-build-policy/`.

### Archive Plugins (15)

| Plugin | Description | Status |
|--------|-------------|--------|
| **7zip** | 7-Zip archive support (uses bundled 7za library) | Buildable |
| **zip** | ZIP archive support (pk3, jar); full read/write | Buildable |
| **tar** | Unix archive formats: tar, tgz, gz, bz, bz2, z, rpm, cpio (read-only) | Buildable |
| **uncab** | Windows Cabinet (.cab) archive extraction | Buildable |
| **unchm** | Compiled HTML Help (.chm) archive browsing (uses bundled chmlib) | Buildable |
| **undelete** | Deleted file recovery from NTFS volumes | Buildable |
| **uniso** | ISO 9660 CD/DVD image browsing | Buildable |
| **unmime** | MIME/EML email message extraction | Buildable |
| **unole** | OLE structured storage (compound document) browsing | Buildable |
| **unrar** | RAR archive extraction | Buildable |

### Viewer Plugins (4)

| Plugin | Description | Status |
|--------|-------------|--------|
| **pictview** | Image viewer with thumbnail generation, TWAIN scanning, and EXIF support (includes salpvenv helper) | Buildable |
| **mmviewer** | Multimedia viewer for audio/video files (WMA parser included) | Buildable |
| **peviewer** | PE (Portable Executable) file viewer -- displays headers, sections, imports/exports | Buildable |

### File Management Plugins (4)

| Plugin | Description | Status |
|--------|-------------|--------|
| **filecomp** | File and directory comparison tool (includes fcremote helper for remote comparison) | Buildable |
| **folders** | Folder size calculation and directory statistics | Buildable |
| **diskmap** | Visual disk space usage map (treemap visualization) | Buildable |
| **renamer** | Batch file renaming with pattern matching and regular expressions | Buildable |

### Utility Plugins (5)

| Plugin | Description | Status |
|--------|-------------|--------|
| **checksum** | File checksum calculation (CRC32, MD5, SHA1, etc.) | Buildable |
| **checkver** | Online version checking for Salamander and plugins | Buildable |
| **dbviewer** | Database file viewer (CSV, DBF, and similar tabular data) | Buildable |
| **regedt** | Windows Registry editor with search functionality | Buildable |
| **automation** | Scripting/automation interface for Salamander | Buildable |

### Network Plugins (4)

| Plugin | Description | Status |
|--------|-------------|--------|
| **ftp** | FTP/FTPS client with file system integration and SSL support | Buildable |
| **nethood** | Windows network neighborhood browser (UNC paths, shares) | Buildable |
| **portables** | Portable device file management (MTP/PTP) | Buildable |

### Demo/Example Plugins (3)

| Plugin | Description | Status |
|--------|-------------|--------|
| **demoplug** | SDK demo: full-featured example showing archiver, viewer, menu, and filesystem interfaces | Buildable |
| **demoview** | SDK demo: minimal file viewer implementation | Buildable |
| **demomenu** | SDK demo: menu extension example | Buildable |

### Special Cases

| Plugin | Description | Status |
|--------|-------------|--------|

### Shared Infrastructure

The `src/plugins/shared/` directory is not a plugin itself but contains:
- All `spl_*.h` SDK headers
- Shared property sheets (`vcxproj/*.props`)
- Base address mapping files (`baseaddr_x86.txt`, `baseaddr_x64.txt`)
- Shared utility code (`mhandles.cpp`, `lukas/utilbase.cpp`)
- Shared libraries (`libs/`)
- Debug helpers (`dbg.h`)

---

## Plugin Interface 104 (UTF-8 + Long Paths)

Plugin interface version 104 (feature `004-long-paths-unicode`)
changed the string contract: all `char*` names/paths crossing the
interface are UTF-8, `CFileData::NameLen` widened from a 9-bit
bitfield to a full 32-bit byte count (ABI/layout break), and paths may
reach the OS maximum (~32k chars). Binaries built for interface <= 103
are refused at load (`PLUGIN_REQVER = 104`) because the layout change
would corrupt memory; the migration path is a rebuild against the 104
SDK - see `doc/plugin-vnext-migration.md` and
`specs/004-long-paths-unicode/contracts/plugin-interface-vnext.md`.

## Plugin Interfaces 105-114 (additions only)

Every version after 104 is a pure append at the end of a core-implemented
class (`CSalamanderGeneralAbstract`; 108: `CSalamanderPluginEntryAbstract`;
112: also `CGUIProgressBarAbstract` and `CSalamanderREGEXPSearchData`;
113, 114: interfaces a plug-in implements, each new method with a default body)
plus new classes, constants and comments, so a plugin built
for 104 or later loads into any later core unchanged. In-tree plugins are
built against the current version and require a core that has it. The
version history is the comment block above `LAST_VERSION_OF_SALAMANDER` in
`src/plugins/shared/spl_vers.h`; each version has a contract file.

| Version | Feature | Adds | Contract |
|---|---|---|---|
| 105 | 036 | theme services for plugin UI (6 methods) | `specs/036-plugin-dark-theme/contracts/plugin-theme-api.md` |
| 106 | 049 | `ThemeSubclassPropSheetFrame` | `specs/049-dark-mode-stabilization/contracts/plugin-theme-api-v106.md` |
| 107 | 088 | unattended close: `IsUnattendedClose`, `SetWindowClosesUnattended`; `SAL_MAX_PATH_UTF8` and `CSalMaxPathBuffer` in `spl_base.h`; corrected buffer sizes in the comments | `specs/088-plugin-interface-107/contracts/plugin-api-v107.md` |
| 108 | 245 | settings import from Altap Salamander / Open Salamander: `CSalamanderPluginEntryAbstract::SetPluginSettingsImport`, `CPluginSettingsImportAbstract` (plugin), `CSalamanderSettingsImportAbstract` (core), `SALIMPORT_*` | `specs/245-settings-import-salamander/contracts/plugin-api-v108.md` |
| 109 | 428 | the portable edition: `IsPortableEdition`, `GetUserDataFolderW` (`SALUSERDATA_WEBVIEW2`, `SALUSERDATA_LOCAL`), `GetInstanceScopeSuffix` | `specs/428-portable-build/contracts/plugin-api-109.md` |
| 110 | 432 | the viewer find state shared with plugin viewers: `GetViewerFindStateW`, `SetViewerFindStateW`, `SALVIEWERFIND_*` (any thread; a term is whole or refused) | `specs/432-viewer-find-state/contracts/plugin-api-110.md` |
| 111 | 449 | services for plug-in windows: `ViewFileW`, `EditFileW`, `OpenCommandShellW`, `CompareFilesW` (any thread; queued, run on the main thread when idle; a path is whole or refused), `GetIconSet` + `SAL_ICONSET_*` | `specs/449-git-client-plugin/contracts/plugin-api-111.md` |
| 112 | 527 | UTF-8 (`…U8`) and UTF-16 (`…W`) variants of the services that take or return code-page text: folder and file dialogs, sizes, times and counts, conversion tables, commands, menu keys, module list, `GetFullName` errors, regular-expression errors, the text of a progress bar | `specs/527-plugin-utf8-services/contracts/plugin-api-112.md` |
| 113 | 528 | paths longer than 259 bytes in plug-in file systems and archives: `GetPathBufferSize`, `ConvertPathToInternalEx` / `ExternalEx`; `GetCurrentPathEx`, `GetRootPathEx`, `ChangePathEx`, `QuickRenameEx`, `CreateDirEx`, `CopyOrMoveFromFSEx`, `CopyOrMoveFromDiskToFSEx`; `GetArchivePathBufferSize`; `SAL_LISTING_MAX_DEPTH` | `specs/528-plugin-long-paths/contracts/plugin-api-113.md` |
| 114 | 562 | thumbnails of the files of a plug-in's file system in the view *Thumbnails*: `CanHaveThumbnail`, `LoadThumbnail` at the end of `CPluginDataInterfaceAbstract` | `specs/562-phone-view-thumbnails/contracts/plugin-api-114.md` |

**Viewer find state (110).** The core keeps one find state for its viewers
(the term, Case sensitive, Whole words, Hex, Regular expression): the Find
Files window copies *Containing* into it before it opens a viewer, the
built-in viewer starts from it and writes a term confirmed in its Find dialog back, the configuration saves
it. A plugin viewer reads it for a new window (`GetViewerFindStateW`, a
buffer of `SALVIEWERFIND_TEXTSIZE` WCHARs always suffices; skip a Hex or
Regular state) and writes its term after a search (`SetViewerFindStateW`,
plain text; the term also enters the built-in viewer's find history). The
Code Viewer does both; call them only when `SalamanderVersion >= 110`.

**Services for plug-in windows (111).** A plug-in with a window of its own
hands files and folders to the program's own services: the F3 viewer
association (`ViewFileW`), the F4 editor (`EditFileW`), the Command Shell
(`OpenCommandShellW`) and File Comparator (`CompareFilesW`, which loads the
plug-in and hands it the names through `fcremote.exe`). Each call copies the
request into a queue (`plugreq111.cpp`, rules in `src/common/salplugreq111.h`)
that the main loop runs in its idle part (rule 421), one request at a time;
no panel's path, focus or selection changes. `GetIconSet` tells a plug-in
window whether to draw Fluent 2 or Classic icons. The Git Client uses them;
call them only when `SalamanderVersion >= 111`.

**Text services in UTF-8 (112).** Interface 104 made names and paths UTF-8, but a
group of services kept texts in the system code page, so letters outside it were
lost and a folder could come back as another folder. Each has a variant with the
suffix `U8` or `W` at the end of its interface; the old service keeps its place,
signature and answer for plug-ins built earlier and is marked in the header
("kept for plug-ins built for an older version; use ..."). The comment
`// encoding:` at every service of the SDK headers (legend in `spl_base.h`) says
what its texts are. Registry key names are still code page only. Since 546 (in interface 113,
no method changed) the program also takes UTF-8 for the names and descriptions of panel columns,
the titles of `DialogError` / `DialogQuestion`, the check box text of the message box, the caption
of `CreateSafeWaitWindow`, the text of an empty panel and of `SetProgress` / `SetProgress2`.
`specs/527-plugin-utf8-services/service-encodings.tsv` is the
same list as a table. A too small buffer is refused, never filled with a cut text;
the exact rule is at each service. Names of conversion tables stored by an earlier
version are recognised by `GetConversionTableU8`. Plug-ins of the tree call only
the new variants - `tools/check_plugin_services.py` fails the build otherwise; a
plug-in that also loads into an older program calls them only when
`SalamanderVersion >= 112`.

**Texts of a plug-in (546).** A plug-in of the tree loads its texts with `LoadStrU8`
(`SplLoadStrU8`), joins them only with UTF-8 and shows them with `src/common/saltextu8.h` or a
wide function; a literal with a letter outside ASCII is `SAL_U8_LITERAL(...)`. A control is
subclassed with `AttachToWindowKeepKind` / `AttachToControl`: a code-page procedure on it loses
letters. `tools/check_cp_texts.py` and the compiler (C4995) refuse the rest.

**Help (548).** The program ships no manual, so no plug-in of the tree has a Help button, a menu entry or a key for one;
`tools/check_help_ways.py` fails the build for a new one (`// help way: <reason>` marks one that must stay). The services stay in
the interface: `OpenHtmlHelp` opens the file named by `SetHelpFileName` when the plug-in installed it in `help\<language>`, otherwise
it returns FALSE without a box; `OpenHtmlHelpForSalamander` always returns FALSE.

**Paths over 259 bytes (113).** Up to 112 a path of a plug-in's file system and a path inside an archive had to
fit `MAX_PATH` bytes. A plug-in now says how long a path it works with: `GetPathBufferSize()` for its file
systems, `GetArchivePathBufferSize()` for archives (default `MAX_PATH`, at most `SAL_MAX_PATH_UTF8`; asked once
after loading). For one that declares more the program calls the `...Ex` methods, which name the size of every
buffer, instead of the old ones; a plug-in built earlier, or one that declares nothing, gets exactly what it got
in 112. Every call is judged by the plug-in that **receives** it (`src/common/salfspathfits.h`,
`src/common/sallistingname.h`): what does not fit is refused before the call, never cut. The whole limit is
32,767 UTF-16 units, a folder of an archive 255, nested at most `SAL_LISTING_MAX_DEPTH` deep (walk a listing in a
loop, not by recursion). Declared: ZIP, 7-Zip, TAR, CAB, disc images; SFTP, FTP, Registry Editor (its own limit of
512 units), Portables, Undelete. The switched-off plug-ins, the samples and Folders keep the old limit.

**Thumbnails of a file system (114).** Only for a listing with icons of the type `pitFromRegistry`. `CanHaveThumbnail` is asked in
the main thread once per file of a new listing and decides by the name alone; `LoadThumbnail` runs in the thread that reads icons and must
return within about 100 ms after `GetCancelProcessing` says so, because a change of the path waits for it. A file without a thumbnail shows
the icon of its type; the other views never ask. A thumbnail is kept over a refresh while name, size and time are the same, so the listing
gives them (`VALID_DATA_SIZE`, `_DATE`, `_TIME`); a changed file is asked for again and never shows the old picture. Used by Portables.

**Portable edition (109).** The portable edition (feature 428) keeps the
whole configuration in a private registry hive the core maps in place of
`HKEY_CURRENT_USER`, so a plugin's `LoadConfiguration` / `SaveConfiguration`
through the core's registry services works unchanged. What a plugin must not
do is find its own places: a file it keeps goes into
`GetUserDataFolderW(SALUSERDATA_LOCAL)` (`%LOCALAPPDATA%\Tandem Commander`, or
`<program>\settings` in the portable edition), a WebView2 environment uses
`GetUserDataFolderW(SALUSERDATA_WEBVIEW2)` (see `11-webview2-integration.md`),
a kernel object shared between processes gets `GetInstanceScopeSuffix()`
appended (copies of the portable edition in different folders never meet),
and a direct `HKEY_CURRENT_USER` write outside the core's services is wrong in
the portable edition (`IsPortableEdition()` - e.g. PictView keeps its
previous-wallpaper backup in a file there). Call them only when
`SalamanderVersion >= 109`.

**Settings import (108).** A plugin that can merge its own settings from an
older program registers a handler in every `SalamanderPluginEntry`
(`SetPluginSettingsImport`, a static object). The wizard calls
`ImportSettings(parent, import, dryRun)` twice: a dry run for the preview
(report every item, change nothing) and the apply (the same decisions, all or
nothing, in memory; the core saves). The plugin reads the old program's key
only through `GetSourceKey` - a read-only view of the core's in-memory copy
(writes return FALSE; `SalRegQueryValueEx` and other direct registry calls do
not work on its handles) - and stores passwords only through
`DecryptSourcePassword` / `EncryptForStorage`, never with weaker protection
than the program's own. In-tree: the FTP client (bookmarks, proxy servers,
user-defined server types). A plugin without a handler is offered only as
"take over its settings as a whole": the core unloads it and replaces its
`Plugins Configuration` subtree.

**Unattended close (107).** When an installer closes the program through
the Restart Manager (feature 080) nobody sits at the machine. A plugin's
`Release(parent, force = FALSE)` must then show nothing
(`IsUnattendedClose()`): release silently or return FALSE. A plugin whose
top-level window holds nothing to lose (a viewer) declares it with
`SetWindowClosesUnattended`; the core then does not decline the installer's
request because of that window. Undeclared plugin windows keep declining.

*What "holds nothing to lose" means* (feature 118, the reading of the 088
contract's "running operation"): work whose interruption changes or loses
data - a file operation, a transfer, a result that exists only in the window
and is meant to be kept - is an operation, and its window is not declared. A
read-only computation whose only product is what the window shows (a
comparison, a disk scan, a verification) is not one; its window may be
declared also while it runs, and `Release` cancels it silently. In-tree
practice: the four viewers (088); File Comparator, Disk Map (map, Log window,
tooltip) and Checksum Verify (118); a Checksum Calculate window only while
every hash type it calculated is saved and unchanged (one save writes one
type; the declaration is withdrawn the moment a save truncates the file of a
saved type, and restored only when that save completes); the
Batch Renamer never (masks, Undo). Every declared window's own dialogs and
message boxes stay undeclared. `Release` during an unattended close closes
declared windows with `CloseAllWindows(FALSE, 5000)` and lets the threads end
with `KillAll(FALSE, 5000)`, never forced, and refuses silently (closing
nothing) when a window that holds work is open at that moment - the core's
decision came before, the window may have appeared since. A plugin that still
loads in cores older than 107 (Disk Map, `SALSDK_COMPATIBLE_WITH_VER` 103)
calls the two services only when `SalamanderVersion >= 107`.

**Path buffers.** A full path or full file name handed to a plugin can be
`SAL_MAX_PATH_UTF8` bytes long. Never receive one into a `MAX_PATH` stack
array; use `CSalMaxPathBuffer`. For a plugin built for an interface older
than 107 the two viewer file-name services deliver only names that fit
`MAX_PATH` (longer ones are stepped over).

**The licence of a plug-in.** A plug-in runs inside the program and shares its data,
which the FSF treats as one combined program. The program is distributed under the GNU GPL
version 3 or later since the release after 0.8.0 (feature 571), so a plug-in that is
distributed for it needs a licence compatible with version 3: "GPL version 2 or later",
version 3, Apache 2.0, MIT or BSD fit, "GPL version 2 only" does not. The headers of the
interface (`src/plugins/shared/spl_*.h`) stay "version 2 or later" like all our source files.

## Plugin Loading Mechanism

Plugin loading is implemented in `src/plugins1.cpp` (`CPluginData::InitDLL`) and `src/plugins2.cpp` (`CPlugins::Load`, `SearchForAddedSPLs`).

### Plugin Registry and Discovery

Salamander discovers plugins through three mechanisms:

1. **Registry persistence** -- `CPlugins::Load()` reads the plugin list from the Windows Registry on startup. Each entry stores the plugin name, DLL path (relative to the `plugins\` subdirectory), supported function flags, version, and other metadata.

2. **Default configuration** -- When no registry data exists (first run), Salamander registers a minimal set of default plugins hardcoded in `CPlugins::Load()`: ZIP and TAR (PAK and Internet Explorer Viewer were part of this set until feature 007 removed those plugins).

3. **plugins.ver auto-installation** -- `SearchForAddedSPLs()` reads the `plugins.ver` file from the application directory. This file contains versioned entries in the format `<version>:<relative_path_to_spl>`. When the file's version number is newer than the last processed version, Salamander auto-installs any new SPL files listed. Additionally, `SearchForSPLs()` recursively scans the `plugins\` subdirectory for any `.spl` files not yet registered.

### DLL Loading Sequence

The loading sequence in `CPluginData::InitDLL()` proceeds as follows:

1. **Path resolution** -- If `DLLName` is a relative path, it is resolved relative to `<exe_dir>\plugins\`. UNC and absolute paths are used as-is.

2. **LoadLibrary** -- The DLL is loaded by its full path with `LoadLibraryExW` and `SAL_DLL_LOAD_OWN` (`src/common/saldllpath.h`, feature 560). On failure, an error message displays the Windows error code.

   Where a plugin's own libraries are looked for: those it imports, in the **plugin's folder** and in System32; those it loads by a bare name (`LoadLibrary("x.dll")`), in System32 and in folders added by `AddDllDirectory` only. The program's folder, the current folder and PATH are not searched. Load your own library by its full path with `LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32`, one of Windows with `LOAD_LIBRARY_SEARCH_SYSTEM32`; `tools/check_dll_loads.py` fails the build for anything else in a shipped plugin.

3. **Entry point resolution** -- `GetProcAddress(DLL, "SalamanderPluginEntry")` retrieves the plugin's entry point. This is the `FSalamanderPluginEntry` function pointer.

4. **Version negotiation** -- `GetProcAddress(DLL, "SalamanderPluginGetReqVer")` retrieves the required version. If the plugin requires a version newer than the current Salamander (`PLUGIN_REQVER`), loading is aborted with a version mismatch error. Optionally, `SalamanderPluginGetSDKVer` can report a higher SDK version for backward-compatible plugins.

5. **Entry point call** -- A `CSalamanderPluginEntry` object is constructed and passed to the entry point function:
   ```cpp
   CPluginInterfaceAbstract* resIface = entry(&salamander);
   ```
   The plugin uses the `salamander` object to call `SetBasicPluginData()` (declaring its name, capabilities, version, extensions, and filesystem name), `LoadLanguageModule()` (loading its `.slg` resource DLL), and obtain interface pointers to Salamander services (`GetSalamanderGeneral()`, etc.).

6. **Interface acquisition** -- After the entry point returns, Salamander queries the returned `CPluginInterfaceAbstract*` for sub-interfaces based on the declared capability flags: `GetInterfaceForArchiver()`, `GetInterfaceForViewer()`, `GetInterfaceForMenuExt()`, `GetInterfaceForFS()`, and `GetInterfaceForThumbLoader()`.

7. **Connection** -- The plugin's `Connect()` method is called, allowing it to register file extension associations, menu items, toolbar buttons, filesystem names, and icon overlays with Salamander.

### Language Module Loading

When a plugin calls `LoadLanguageModule()`, Salamander:
1. Searches for an `.slg` file matching the current UI language
2. If not found, presents the user with a selection dialog for available alternatives
3. Loads the chosen `.slg` by its full path (as step 2 above) as a resource-only DLL
4. Returns the `HINSTANCE` handle for use with `LoadString()`, `DialogBox()`, etc.
5. Automatically frees the language module when the plugin is unloaded

### Plugin Unloading

When a plugin is unloaded (via the Plugins Manager or application shutdown), Salamander calls `CPluginInterfaceAbstract::Release()` to allow the plugin to clean up, then calls `FreeLibrary()` on both the plugin DLL and its language module.
