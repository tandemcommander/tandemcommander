# 449 research 03 — Plug-in integration, entry point, shortcut and start directory (prefix `PLG`)

## Scope of this research

How the Git Client fits into Tandem Commander's plug-in architecture as it is in the tree today
(interface 110): the plug-in entry and menu extension, the ways the user opens the Git window
(Plugins menu, plug-in bar, keyboard shortcut — with a complete inventory of the keys the program
and the shipped plug-ins already own), how the plug-in learns the active panel's path and focused
item and which panel path types it can accept, how plug-ins in the tree run their own top-level
windows and threads (message loops, closing for an update, multiple instances, placement,
configuration storage, the portable edition), what the core offers a plug-in window for the Dark
theme and the Fluent 2 icon set and where the API has gaps, what a plug-in thread can ask the
program to do (view / edit a file, focus it in a panel, change a panel's path, compare in File
Comparator, open the Command Shell), the rules for finding the repository root from a panel path,
and the packaging work (project layout, `plugins.cfg`, solution, translations, icon set,
installer / portable, `PRIVACY.md`, help). The Git process model, the UI layout and Git LFS are
other agents' topics and appear here only where they touch the integration.

## Findings

### F1. Plug-in API baseline (interface 110)

- A plug-in is a DLL `.spl` + language DLL `.slg`; exports `SalamanderPluginEntry` and
  `SalamanderPluginGetReqVer` (`architecture/06-plugin-architecture.md:142-157`). The entry calls
  `SetBasicPluginData(pluginName, functions, version, copyright, description, regKeyName, …)`
  (`src/plugins/shared/spl_base.h:857-860`), `LoadLanguageModule`, and gets
  `CSalamanderGeneralAbstract` (`GetSalamanderGeneral`, `spl_base.h:865`) and
  `CSalamanderGUIAbstract` (`spl_base.h:891`).
- Capability flags relevant to a Git client: `FUNCTION_CONFIGURATION` 0x10,
  `FUNCTION_LOADSAVECONFIGURATION` 0x20, `FUNCTION_DYNAMICMENUEXT` 0x100
  (`spl_base.h:470-474`). No archiver, viewer or file-system role is needed (the maintainer: "no
  visual changes in the file panels for now").
- `LAST_VERSION_OF_SALAMANDER` is **110** (`spl_vers.h:393`); history 105-110 in
  `spl_vers.h:348-391` and `architecture/06:277-294`. Every version after 104 is a pure vtable
  append at the end of a core-implemented class plus a contract file in
  `specs/NNN-*/contracts/`. In-tree plug-ins are built for the current version and require it.
  **Any service the Git Client needs that does not exist yet means interface 111**: append to the
  end of `CSalamanderGeneralAbstract` (last method today: `SetViewerFindStateW`,
  `spl_gen.h:3632`), a contract `specs/449-*/contracts/plugin-api-111.md`, a history line in
  `spl_vers.h`, the table in `architecture/06`, and `REQUIRE_LAST_VERSION_OF_SALAMANDER` text.
- Plug-ins are loaded lazily: a hot key or menu command of a not-yet-loaded plug-in loads it
  (`CPlugins::ExecuteCommand` → `pluginData->InitDLL(parent)`, `src/plugins2.cpp:551-571`); the
  menu items and their hot keys are remembered in the configuration, so the Git Client need **not**
  "load on start".
- Events a plug-in receives (`CPluginInterfaceAbstract::Event`, `spl_base.h:713`):
  `PLUGINEVENT_COLORSCHANGED` 0, `…CONFIGURATIONCHANGED` 1, `…PANELSSWAPPED` 2,
  `…PANELACTIVATED` 3 (param = panel), `…SETTINGCHANGE` 4 (`spl_base.h:481-500`). There is **no
  event for "a panel's path changed"** — the Git window cannot follow panel navigation without a
  new event (relevant only if a "follow the panel" mode is wanted).
- Other plug-in callbacks that matter: `ClearHistory(parent)` (`spl_base.h:722` — the user's
  *Clear History*: a plug-in must forget histories in memory, in open windows and in the saved
  configuration), `AcceptChangeOnPathNotification(path, includingSubdirs)` (`spl_base.h:728` —
  the core forwards every change notification on a path to every loaded plug-in,
  `src/plugins2.cpp:3577-3583`, `src/mainwnd3.cpp:5421`), `Release(parent, force)`
  (`spl_base.h:529`), `LoadConfiguration` / `SaveConfiguration` / `Configuration`
  (`spl_base.h:537-547`).

### F2. Menu extension and hot keys — how a plug-in command is reached

- Static items: `CSalamanderConnectAbstract::AddMenuItem(iconIndex, name, hotKey, id,
  callGetState, state_or, state_and, skillLevel)` in `Connect` (`spl_base.h:355-356`); submenus
  `AddSubmenuStart/End`. Dynamic items (`FUNCTION_DYNAMICMENUEXT`):
  `CPluginInterfaceForMenuExtAbstract::BuildMenu` is called at load and again right before the
  Plugins menu / plug-in bar menu / Keyboard Shortcuts window opens; **IDs must stay stable** so
  that user-assigned hot keys and *Last Command* keep working (`spl_menu.h:105-112`). A dynamic
  menu is how a "Recent repositories ▸" submenu would be built; `PostPluginMenuChanged()`
  (`spl_gen.h:3332`) asks for a rebuild.
- Enable state: by `state_or`/`state_and` over `MENU_EVENT_*` masks (`spl_base.h:247-261`; e.g.
  `MENU_EVENT_DISK` = source is a Windows path, `MENU_EVENT_THIS_PLUGIN_ARCH/FS`, focus/selection
  events) or by `GetMenuItemState` (`spl_menu.h:80`). **A disabled item swallows its hot key
  silently**: `CPlugins::HandleKeyDown` returns TRUE whenever the key is bound
  (`plugins2.cpp:3658-3690`) while `ExecuteCommand` only runs it when the state check passes
  (`plugins2.cpp:560-567`). An item disabled for archive / plug-in FS panels would therefore make
  the shortcut "do nothing" there with no explanation.
- `ExecuteMenuItem(salamander, parent, id, eventMask)` runs **on the main thread**; it returns
  TRUE when the panel selection should be cleared (`spl_menu.h:96-97`) — a "open Git window"
  command returns FALSE.
- Hot key format: `SALHOTKEY(vk, mods)` = LOBYTE vk, HIBYTE `HOTKEYF_CONTROL|SHIFT|ALT`
  (`spl_base.h:270-277`). Since feature 444 F-keys work and must be given **without**
  `HOTKEYF_EXT` (`spl_base.h:274-275`; FEATURE-HISTORY `^- 444-`). `SALHOTKEY_HINT` only shows a
  text after `\t` and is not delivered (`spl_base.h:279-284`).
- Integrity at load (`CPluginData::HotKeysEnsureIntegrity`, `src/plugins1.cpp:4066-4110`): a
  default hot key that `IsSalHotKey` reports as the program's is erased — **unless**
  `IsSalHotKeyKeptAtLoad` (`src/keyboard.cpp:16-27`: Ctrl+Shift+G and Shift+F6, kept for bindings
  made before 312 / 346); a key already held by another plug-in: a plug-in's *predefined* key wins
  over the competitor's (`dirty` branch), otherwise ours is dropped. The Plugins Manager refuses a
  new assignment of any `IsSalHotKey` key.
- **Where the key is delivered** (only inside the main window, never system-wide):
  1. the panel list box sends both `WM_KEYDOWN` and `WM_SYSKEYDOWN` to
     `CFilesWindow::OnSysKeyDown` (`src/filesbx1.cpp:1350-1360`);
  2. first the panel-tab key table when tabs are on (`fileswn0.cpp:1740-1749`,
     `TabKeyCommand` → `SalTabKeyDispatch`, `src/common/saltabs.cpp:202-212`);
  3. then, when *Alt+letter starts quick search* is on (`Configuration.QuickSearchEnterAlt`,
     default FALSE at `src/dialogs4.cpp:379`), **any Alt(+Shift)+key without Ctrl is typed into
     quick search** (`fileswn0.cpp:1752-1768`) — plug-ins never see it;
  4. ... the panel's own keys ...; finally `Plugins.HandleKeyDown` (`fileswn0.cpp:2853-2858`).
     The command line does the same (`src/editwnd.cpp:1133-1137`). `HandleKeyDown` removes the
     pending `WM_SYSCHAR` / `WM_CHAR`, so an Alt+Shift+letter binding does not also open a menu
     (`plugins2.cpp:3664-3671`).
- Ctrl+I runs the last plug-in command (`src/mainwnd4.cpp:1419-1421`, `CM_LAST_PLUGIN_CMD`): once
  the Git window was opened from the menu, Ctrl+I reopens / refocuses it — a free second route.

### F3. Inventory of keys in use (conflict map)

Sources: the program's reserved-key list `IsSalHotKey` (`src/keyboard.cpp:29-1010`, the list the
Plugins Manager and the integrity check use), the accelerator tables `IDA_MAINACCELS1/2`
(`src/salamand.rc:61-127`), the tab-key table (`src/common/saltabs.cpp:202-212`), the letters
handled in `mainwnd4.cpp:1405-1440`, the help page `help/src/hh/salamand/shortcuts_keyboard.htm`,
and every `SALHOTKEY(` in `src/plugins` (grep, 2026-12-03).

**Letters** (per `keyboard.cpp:372-713`): every letter with no modifier (quick search / command
line), with **Shift** (Change Drive menu item letters), with **Alt** (menu mnemonics) and with
**Ctrl** (A select all, C copy, D unselect, E e-mail, F find, **G change directory**, H hidden
files, I last plug-in command, K convert, L drive info, M file list, N smart columns, O owner, P
permissions, Q occupied space, R refresh, S paste shortcut, T go to shortcut / new tab, U swap, V
paste, W reselect / close tab, X cut, Z undo; B, J, Y reserved without a command) belongs to the
program. **Ctrl+Shift**: the program owns only **G** (browser-like *Go to Shortcut*, feature 312;
`saltabs.cpp:209` — no action in the classic mode, active only with *Browser-like tab shortcuts*,
default off `dialogs4.cpp:389`), **T** and **W** (tabs, 078/312). **Alt+Shift+letter** and
**Ctrl+Alt+letter**: no letter is the program's.

**Plug-in defaults** (`SALHOTKEY('x', HOTKEYF_CONTROL | HOTKEYF_SHIFT)`):

| Key | Plug-in (plugins.cfg) | Source |
|---|---|---|
| Ctrl+Shift+A | Automation (off) | `automation/automationplug.cpp:292` |
| Ctrl+Shift+B | PictView — view clipboard bitmap (on) | `pictview/pictview.cpp:1166` |
| Ctrl+Shift+C | File Comparator (on) | `filecomp/filecomp.cpp:692` |
| Ctrl+Shift+D | Disk Map (on) | `diskmap/DiskMapPlugin/DiskMapPlugin.cpp:417` |
| Ctrl+Shift+F | FTP connect (on) | `ftp/ftp.cpp:960` |
| Ctrl+Shift+M | DemoMenu (off) | `demomenu/demomenu.cpp:157` |
| Ctrl+Shift+R | Renamer (on) | `renamer/renamer.cpp:470` |
| Ctrl+Shift+S | SFTP connect (on) | `sftp/sftp.cpp:719` |
| Ctrl+Shift+T | DemoView (off; also the program's tab key) | `demoview/demoview.cpp:255` |
| Ctrl+Shift+U | Undelete (on) | `undelete/undelete.cpp:344` |
| Ctrl+Shift+V | Checksum Verify (on) | `checksum/checksum.cpp:277` |
| Ctrl+Shift+Z | DemoPlug (off) | `demoplug/demoplug.cpp:735` |

The in-tree convention is unanimous: **Ctrl+Shift + the command's initial**. Free Ctrl+Shift
letters: **E, H, I, J, K, L, N, O, P, Q, X, Y** (A, M, Z only by plug-ins that are off by default).

**F-keys** (`keyboard.cpp:763-910`, `salamand.rc:63-108`): free combinations are **Ctrl+F8, Alt+F8,
Ctrl+Shift+F8, Alt+Shift+F8, Shift+F2, Ctrl+Shift+F2, Shift+F11, Shift+F12, Ctrl+Shift+F12,
Ctrl+Shift+F1, Ctrl+Shift+F7, Alt+Shift+F-keys except F10**. Since 444 they work for plug-ins.

**Other programs (hint only):** VS Code opens Source Control with Ctrl+Shift+G; Visual Studio 2022
opens Git Changes with Alt+G, C (legacy Ctrl+0, Ctrl+G) and the Git Repository window with
Ctrl+0, Ctrl+R ([VS keyboard shortcuts](https://learn.microsoft.com/en-us/visualstudio/ide/default-keyboard-shortcuts-in-visual-studio),
[VS blog 2023](https://devblogs.microsoft.com/visualstudio/keyboard-shortcuts-to-master-your-git-flow-in-visual-studio/));
JetBrains IDEs use Alt+9 for the Git tool window and Ctrl+K for Commit. Total Commander, Directory
Opus and Far Manager have no built-in Git window, so there is no file-manager convention to follow.

**Candidates evaluated:**

| Candidate | Conflict proof | Pros | Cons |
|---|---|---|---|
| **Ctrl+Shift+G** | Program's key in browser-like mode (`saltabs.cpp:209`, executed before plug-ins at `fileswn0.cpp:1740-1749`); `IsSalHotKey` → Plugins Manager refuses it; a plug-in *default* survives load only through the 312 back-compat exception (`keyboard.cpp:26`) | VS Code muscle memory, G = Git, matches the Ctrl+Shift convention | Works only while *Browser-like tab shortcuts* is off; with it on the key silently does Go to Shortcut; would need a core change (move 312's key) to be clean |
| **Alt+Shift+G** | Not in `IsSalHotKey` for 'G' (`keyboard.cpp:450-459`), not in any accelerator table, not in the tab table (Alt rows are skipped, `saltabs.cpp:217`), no plug-in uses Alt+Shift | G = Git; no core change; reachable from panel and command line | Breaks the Ctrl+Shift convention; **eaten by quick search when *Alt+letter starts quick search* is on** (`fileswn0.cpp:1752`; option default off); Alt+Shift is the Windows default input-language toggle chord (it fires only when Alt+Shift are released without another key, so Alt+Shift+G does not toggle — to verify on the hidden desktop) |
| Ctrl+Shift+<free letter> (e.g. **Ctrl+Shift+Y**, **Ctrl+Shift+K**, **Ctrl+Shift+H** "History") | Free in `keyboard.cpp` and in every plug-in | Follows the in-tree convention exactly; works in every option combination | No "G" mnemonic; H may be confused with Ctrl+H (hidden files) |
| Ctrl+Alt+G | Free in the program | G mnemonic | **Ctrl+Alt = AltGr** on Czech / Slovak / German / Polish / Hungarian layouts: AltGr+G types a character (Czech `]`) in the command line — a binding would steal it |
| Ctrl+F8 / Alt+F8 | Free (`keyboard.cpp` VK_F8 has only NONE/SHIFT) | Works since 444; no layout issue | No mnemonic; F8 = Delete family — a risky neighbourhood for a mistyped key |

### F4. Learning the panel's path and focused item; panel path types

- `GetPanelPath(panel, buffer, bufferSize, &type, &archiveOrFS, convertFSPathToExternal)`
  (`spl_gen.h:1287-1288`) — **main thread only**, UTF-8 (WTF-8), the buffer must be
  `SAL_MAX_PATH_UTF8` (`CSalMaxPathBuffer`, `architecture/06:365-369`); `type` is
  `PATH_TYPE_WINDOWS` 1 (`c:\path` or UNC), `PATH_TYPE_ARCHIVE` 2 (the archive's Windows path,
  `archiveOrFS` points behind the archive file name), `PATH_TYPE_FS` 3 (`fsname:user-part`)
  (`spl_gen.h:252-254`). `GetLastWindowsPanelPath` gives the last disk path of a panel showing an
  FS (`spl_gen.h:1293`).
- `GetPanelFocusedItem(panel, &isDir)` (`spl_gen.h:1321`, main thread) returns a read-only
  `CFileData` (name UTF-8); `GetPanelSelectedItem` / `GetPanelSelection` exist for selections.
  `PANEL_SOURCE` = the active panel (`spl_gen.h:246`).
- Precedent for archives: the core's own Command Shell opens "a disk directory, for an archive
  panel the folder containing the archive, none for a plug-in file system"
  (`src/cmdshell.cpp:72-77`, feature 071). The Git Client can use the same rule and stay
  consistent with the program.
- Path matrix for the Git Client:

| Panel shows | `type` | Git Client can open? | Note |
|---|---|---|---|
| Local folder `C:\…` (incl. long path > 260) | 1 | yes | pass the path with `git -C`, never as `lpCurrentDirectory` (Windows refuses a starting directory of ≥ 259 characters, FEATURE-HISTORY `^- 071-`) |
| SUBST drive, junction / symlink folder | 1 | yes | identity of the repository = git's toplevel, compared by file identity, not by name (`src/common/salsamefile.h`, rule 103) |
| Mapped network drive / UNC `\\server\share\…` | 1 | yes, slower | git may refuse: "detected dubious ownership" (`safe.directory`) on shares and FAT/exFAT — needs a clear message, never a silent global-config write |
| `\\wsl.localhost\…` | 1 | yes, slow | same ownership issue; WSL git is a different git |
| Cloud-synced folders (OneDrive) | 1 | yes | placeholders: `git status` may hydrate files — other agents |
| Folder of `fld:` (Folders plug-in) | 1 since 425 | yes | 425 turned real folders into disk paths |
| Inside an archive | 2 | **the folder containing the archive** (Command Shell rule) or refuse | the archive's interior is never a working tree |
| FTP / SFTP / RegEdit / Portables / Undelete FS | 3 | **no** — message | `convertFSPathToExternal` gives a URL, not a working tree |
| The `.git` folder itself | 1 | the repository it belongs to | `git rev-parse --show-toplevel` fails there ("must be run in a work tree", measured) — use `--is-inside-git-dir` + `--git-dir` |

### F5. Repository discovery — measured on this machine

- `git rev-parse --show-toplevel --git-dir --git-common-dir --is-inside-work-tree` from
  `src/plugins/filecomp`: **39-61 ms** warm (3 runs), output `D:/Projects/tandemcommander`
  (forward slashes — convert), `--git-common-dir` relative (`../../../.git`). Outside a repository
  (`C:\Windows`): exit 128, `fatal: not a git repository (or any of the parent directories)`,
  55 ms.
- This repository has **10 linked worktrees** (`git worktree list`), one of them **inside**
  `.git` (`.git/tandem-backlog-app/main-worktree`): from there `--show-toplevel` = that worktree,
  `--git-dir` = `.git/worktrees/main-worktree`, `--git-common-dir` = the main `.git`. A naive
  "walk up and stop at the first `.git`" from inside it would work (it has its own `.git` file),
  but "is this path inside some `.git` directory" checks would misfire. **Ask git, do not walk up
  by hand** (git also honours `GIT_CEILING_DIRECTORIES`, `GIT_DISCOVERY_ACROSS_FILESYSTEM`,
  `safe.directory`, gitfile indirections of worktrees and submodules).
- Nested repository / submodule: git returns the **innermost** toplevel;
  `--show-superproject-working-tree` gives the outer one for a submodule (not for an unrelated
  nested repository).
- `GIT_DIR`, `GIT_WORK_TREE`, `GIT_INDEX_FILE`, `GIT_CEILING_DIRECTORIES` inherited from the
  program's environment (a program started from a Git Bash) would redirect every command; the
  environment is the program's own (`salenvdiff.h`, feature 445).

### F6. Plug-in top-level windows and threads in the tree

| Plug-in | Window / thread model | Loop | Update close (107) | Notes |
|---|---|---|---|---|
| File Comparator | `CFilecompThread::Body` per comparison: dialog then `CMainWindow` on the same thread; `ThreadQueue` + `MainWindowQueue` | **wide** (`GetMessageW`, `TranslateAcceleratorW`, `IsDialogMessageW`; `filecomp.cpp:970-978`, 102) — but the main window itself is created as a code-page window | declared at `WM_CREATE` (`mainwnd.cpp:1167`); `Release` refuses while a Compare dialog is open, closes windows with `CloseAllWindows(FALSE, 5000)`, waits for threads in slices (`filecomp.cpp:335-400`, 118/121) | rebuilds chrome on `PLUGINEVENT_COLORSCHANGED` (`filecomp.cpp:715`, `mainwnd.cpp:411`, 427); fcremote receiver |
| Disk Map | one thread per map | code-page `GetMessage` (`DiskMapPlugin.cpp:549`) | declared, withdrawn while inside a menu / box / shell command (`salloopclose.h`, 143) | `PostMenuExtCommand(MENUCMD_FAKE_FOCUS)` for "focus in panel" (`DiskMapPlugin.cpp:65-95`) |
| Renamer | modeless dialog + `CGUIMenuBar` | wide (`IsDialogMessageW`, `rendlg.cpp:2471-2475`) | never declared (masks, Undo) | |
| Checksum | modeless Verify / Calculate | `IsDialogMessage` | Verify declared; Calculate only while every hash is saved (118) | Focus button → `PostMenuExtCommand(CMD_FOCUSFILE, TRUE)` + `FocusNameInPanel` (`checksum/dialogs.cpp:2219-2235`, `checksum.cpp:324-336`) |
| Code Viewer / Markdown Viewer | thread per window, WebView2 | code-page `GetMessage` (`codeview/viewer.cpp:202`) | declared (`viewer.cpp:1164`) | **per-monitor-v2 DPI thread** (424); own dark menu `darkmenu.cpp` (copied twice) |
| RegEdit Find | modeless | wide | declared since 121 | |

Common infrastructure: `CThreadQueue` / `CWindowQueue` with `KillAll(force, wait)`,
`CloseAllWindows`, `BroadcastMessage` (`src/plugins/shared/auxtools.h:35-93`); every plug-in
window has its own thread and message loop; multiple instances are simply more threads.

Closing rules that bind the Git window:
- Normal exit and Plugins Manager unload call `Release(parent, FALSE)`; the plug-in may ask (normal
  exit) or refuse. **Unattended close** (installer, Restart Manager): `IsUnattendedClose()`
  (`spl_gen.h:3565`) — show nothing; close declared windows with `CloseAllWindows(FALSE, 5000)`,
  end threads with `KillAll(FALSE, 5000)`, never forced; refuse silently while a window that
  holds work is open (`architecture/06:336-363`).
- **What "holds nothing to lose" means** (118): an interruption that changes or loses data is an
  operation — a running `commit`, `push`, `pull`, `merge`, `rebase`, `checkout`, `stash`, LFS
  transfer, and **an unsaved typed commit message** are work; a log / status / diff display is
  not. `SetWindowClosesUnattended(hwnd, closes)` (`spl_gen.h:3578`) is a window property, can be
  toggled from any thread.
- A window is never destroyed inside one of its own menus, boxes or shell commands (shell context
  menu of a file!) — count the loops and defer the close (`src/common/salloopclose.h`, 143).

### F7. Configuration storage and the portable edition

- `LoadConfiguration` / `SaveConfiguration` with `CSalamanderRegistryAbstract`
  (`spl_base.h:208-236`, 537-544) under the plug-in's key (`regKeyName` of
  `SetBasicPluginData`). The portable edition maps the registry interface to its private hive, so
  this path works unchanged (`architecture/06:306-319`).
- Files the plug-in keeps (e.g. commit-message drafts, an avatar / graph cache) go to
  `GetUserDataFolderW(SALUSERDATA_LOCAL)` (`spl_gen.h:3597`, `%LOCALAPPDATA%\Tandem Commander` or
  `<program>\settings`); kernel objects shared between processes get `GetInstanceScopeSuffix()`
  (`spl_gen.h:3604`) — e.g. a named mutex for "one Git window per repository" across two copies.
  `CLAUDE.md` rule (428): never a literal `HKEY_CURRENT_USER`; `tools/check_portable_regsites.py`.
- History: a recent-repositories list is history in the sense of `ClearHistory`
  (`spl_base.h:715-722`) and of `SALCFG_SAVEHISTORY` (`spl_gen.h:437`, readable through
  `GetConfigParameter`) — File Comparator deletes its history values when saving is off
  (`filecomp.cpp:645-653`).
- Window placement: plug-ins store their own (`GetWindowPlacement` / `SetWindowPlacement`, e.g.
  `codeview/config.cpp`, `filecomp.cpp:980-1005` starts from the main window's placement); a
  per-monitor-aware thread must map the core's rectangle (`SalDpiMapRect`, 424).
- The Configuration dialog: `FUNCTION_CONFIGURATION` → `Configuration(parent)`; property-sheet
  frames get `ThemeSubclassPropSheetFrame` (`spl_gen.h:3545`), pages `ThemeApplyToDialog`.

### F8. Theme (Dark) and icon-set services available to a plug-in window

Existing (all in `CSalamanderGeneralAbstract`, `spl_gen.h:3487-3545`):

| Call | Since | Thread | Purpose |
|---|---|---|---|
| `IsDarkThemeActive()` | 105 | any | Dark selected and High Contrast off |
| `GetThemeSysColor(i)` / `GetThemeSysColorBrush(i)` | 105 | any | the palette (brushes owned by the core, rebuilt on a switch) |
| `ThemeApplyToDialog(h)` | 105 | owner | dark title bar + child theming; works on any window tree (`EnumChildWindows`, `src/themes.cpp:1365-1380`), subclasses list views so their **headers are painted dark incl. the sort arrow** (`themes.cpp:1120-1150`, 049/407) |
| `ThemeApplyToTopLevel(h)` | 105 | owner | immersive dark title bar |
| `ThemeHandleCtlColor(...)` | 105 | owner | `WM_CTLCOLOR*` |
| `ThemeSubclassPropSheetFrame(h)` | 106 | owner | dark property-sheet frame |
| `GetCurrentColor(SALCOL_*)` | old | any | panel colours (selection, focus) |
| CGUI: `CreateToolBar`, `CreateMenuBar`/`CreateMenuPopup`, `CreateIconList` (`CreateFromRawPNG`, 32-bit images) (`spl_gui.h:2068-2141`) | old | owner | the program's own owner-drawn toolbar and menus (Renamer uses the menu bar) |

- **Live theme switch**: the core's `ColorsChanged` sends `PLUGINEVENT_COLORSCHANGED`
  (`src/salamdr1.cpp:3356`; also when only viewer colours change, `dialogs4.cpp:1860`) — on the
  **main thread**; a plug-in broadcasts a message to its window threads (File Comparator:
  `MainWindowQueue.BroadcastMessage(WM_USER_CFGCHNG, CC_COLORS)`, `filecomp.cpp:715-719`,
  `RefreshThemeChrome`, 427). The comment in `spl_gen.h:3489-3492` ("the application does not push
  live repaints… reopen adopts the new theme") is outdated since 427 — the event is the
  notification. An icon-set switch on the Appearance page also runs `ColorsChanged`
  (416: `ColorsChanged(TRUE, FALSE, TRUE)`), so the same event fires.

Gaps (would be interface 111):
1. **No way to ask which icon set is active** (Fluent 2 / Classic). The value "Toolbar Icon Set"
   lives in the core configuration (`saliconset.h:8-14`), there is no `SALCFG_*` for it and no
   `PLUGINEVENT` says "icon set changed". Candidate: `GetIconSet()` returning
   `SAL_ICONSET_FLUENT|CLASSIC`, or a `SALCFG_ICONSET` id for `GetConfigParameter` (an id is an
   API addition too: older cores answer FALSE — usable without a version check).
2. **No SVG rendering service.** The core rasterizes the set's SVGs itself (`svg.cpp`,
   `toolbar4.cpp`); plug-ins get nothing. `nanosvg` is vendored header-only
   (`src/common/dep/nanosvg/`), so the plug-in can rasterize its own Fluent 2 SVGs (with the 416
   fix for arc sweep flags — it lives in the vendored copy) — or the API could offer
   `RenderSetIconW(name, size, dark, HBITMAP*)`. Shipping pre-rendered PNG strips per DPI is the
   no-API alternative.
3. **No dark native menu bar for plug-in windows.** Native menus cannot be dark; mdview and codeview
   each carry a copy of `darkmenu.cpp` (037). The core's owner-drawn `CGUIMenuBarAbstract` is
   available but its dark behaviour must be verified; otherwise a third copy (better: lift to
   `src/common/`, header-only rule for plug-ins).
4. No "is High Contrast" query separate from Dark (`IsDarkThemeActive` folds it in) — minor.
5. No panel-path-changed event (F1) — only if "follow the panel" is wanted.

The plug-in's own **identity icon** (Plugins menu, plug-in bar, Plugins Manager) in Fluent 2 needs
its id in `SalIconSetPluginIdAt` (`saliconset.h:121-131`, count 31 → 32), an SVG + dark SVG in
`src/res/iconsets/fluent/plugins/`, a row in `tools/brand/fluent-icons/gen_fluent_plugins.py`, and
passes `check_iconset.py` (CLAUDE.md rule 417). Classic needs the plug-in's own 16 px bitmap.
The pinned source is `@fluentui/svg-icons` 1.1.344 (`tools/brand/fluent-icons/README.md:16-17`),
which has branch-type glyphs (`branch`, `branch_fork`, `branch_compare` — names to be checked by
the icon agent).

### F9. Calling back into the program from the Git window

| Wanted action | Existing service | Thread restriction | Usable from the Git thread today? |
|---|---|---|---|
| Show a file in a panel ("Show in panel") | `FocusNameInPanel(panel, path, name)` (`spl_gen.h:1573`) — activates the main window, changes path if needed | main thread | **Yes, indirectly**: post `PostMenuExtCommand(id, TRUE)` (any thread, `spl_gen.h:1870`; id ≤ 999999) and call it in `ExecuteMenuItem`. In-tree precedent Checksum / Disk Map passes the path through a global buffer + `Sleep(500)` (`checksum/dialogs.cpp:2227-2233`) — racy; use a locked heap queue instead |
| Change a panel's path to the repo root | `ChangePanelPath` / `ChangePanelPathToDisk` (`spl_gen.h:1590,1609`) | main thread | yes, same marshalling |
| Refresh panels after checkout / pull | `PostChangeOnPathNotification(path, TRUE)` (`spl_gen.h:1937`) | **any thread** | yes, directly |
| Learn that the program changed files (to refresh Git status) | `AcceptChangeOnPathNotification` callback (`spl_base.h:728`) | main thread | yes — cheap trigger in addition to a watcher |
| View a file (F3) | `ViewFileInPluginViewer(pluginSPL or NULL, data, useCache, …)` (`spl_gen.h:1920`) — internal viewer (NULL) or a named plug-in viewer (`"codeview\\codeview.spl"`); `useCache` moves a temp file to the disk cache and deletes it after the viewer closes (ideal for "view file at revision") | main thread, not from entry | yes via marshalling — **but it does not apply the user's F3 viewer associations** (Code Viewer for `.cpp`, PictView for images); `SALCMD_VIEW` (`PostSalamanderCommand`, any thread, `spl_gen.h:2307`) acts on the **panel's** focused file only |
| Edit a file (F4) | none; `SALCMD_EDIT` acts on the panel's focused file; `ExecuteAssociation` (`spl_gen.h:1036`, main thread) opens with the Windows association, not the F4 editor | — | **Gap** — or focus in panel + `SALCMD_EDIT` (moves the panel: a side effect) |
| Compare two versions in File Comparator | no plug-in-to-plug-in call; `fcremote.exe [-w] first second` is shipped (`build/…/plugins/filecomp/fcremote.exe`, usage `fcremote.cpp:59`) and is ideal as a `git difftool` command, **but needs File Comparator loaded** — otherwise "Ensure 'Load plugin on Tandem Commander start'…" (`fcremote.cpp:66-67`) | — | **Partly** — via fcremote (when File Comparator is loaded) |
| Open the Command Shell (071) in the repo root | none: no `SALCMD_*` for it (`spl_gen.h` list: VIEW … DISCONNECT), `CMainWindow::OpenCommandShell(activePanel)` uses the panel path (`cmdshell.cpp:67-77`); the settings live in the core configuration | — | **Gap** — or change the panel's path to the root first (side effect), or start the shell itself (duplicates 071's preset table `salshell.*` — not allowed in spirit) |
| Open the folder in Explorer | plain `ShellExecuteExW` | any | yes |
| Ask a question / message box | `SalMessageBox`, `ShowMessageBox` | any | yes |

Candidate interface-111 additions (all wide-character, any-thread entry that posts to the main
thread, refuses rather than cuts a path):
`ViewFileW(const WCHAR* fullName, BOOL alternate)` and `EditFileW(const WCHAR* fullName)` — the
F3/F4 rules of `CFilesWindow::ViewFile(name, …)` / `EditFile(name)` which already accept "a file
from a Windows path" (`src/fileswn5.cpp:703-730, 1270-1290`, used by Find and Alt+F11);
`OpenCommandShellW(const WCHAR* directory)`; `CompareFilesW(first, second)` (asks File Comparator,
loading it if needed); `GetIconSet()`. Each is a vtable append + contract; the Git Client calls
them only when `SalamanderVersion >= 111` and otherwise falls back.

### F10. Packaging checklist for a new plug-in (`gitclient`)

From the 070 integration study (`specs/070-source-viewer-plugin/research/codebase-integration.md`
§4) plus 417 and 428:
1. `plugins.cfg` line `gitclient=on|off` (the directory name; the build fails without a line,
   `src/vcxproj/gen_plugins_filter.ps1`).
2. `src/vcxproj/salamand.sln`: projects `gitclient` + `lang_gitclient` with new GUIDs and the 10
   configuration lines each (79 → 81 projects; counts in `CLAUDE.md`, `architecture/02`, `09`).
3. `src/plugins/gitclient/vcxproj/{gitclient.vcxproj, gitclient.props, lang_gitclient.vcxproj,
   lang_gitclient.props}` (copy the mdview four; `plugin_base.props` gives output
   `plugins\gitclient\gitclient.spl`, `.def` = `..\$(ProjectName).def`).
4. Sources: `gitclient.def`, `.rc` (`#pragma code_page(65001)`), `.rc2`, `.rh`, `.rh2`,
   `versinfo.rh2` (holder via `VERSINFO_HOLDER_TANDEM`, never spelled out), `precomp.*`,
   `lang/lang.rc|rc2|rh`, `res/plugico.bmp` (Classic), UTF-8-BOM, clang-format.
5. `baseaddr_x86.txt` / `baseaddr_x64.txt` entries for `gitclient` and `lang_gitclient` (Debug
   fixed bases, `architecture/06:159-182`).
6. Icon set: `SalIconSetPluginIdAt` + count, `saltests` (`TestPluginIcons417`), Fluent SVG + dark,
   `gen_fluent_plugins.py`, `check_iconset.py`.
7. Translations: `_DOMAINS["gitclient"]` in `tools/translate/uicontext.py:57` (default otherwise
   "the gitclient plugin of a Windows file manager", `:198`), pins in
   `translations/ui-overrides.json` (the display name; Git terms such as *commit*, *push*, *pull*,
   *fetch*, *stash*, *rebase*, *HEAD* are usually **not** translated — pin them), the two-stage
   `.slt` refresh by the feature's own run (rule 084, stop-rule §2.13) for the 8 enabled
   languages; DeepL register pins for de/fr/nl/es.
8. Installer: none per plug-in (`setup/tandemcommander.iss` ships the tree); portable edition: the
   same tree; `tools/check_runtime_deps.py` (no runtime DLL outside the root).
9. `architecture/09-plugin-catalog.md` and `06` inventory (file-management or a new "developer
   tools" category), `CHANGELOG.md` under `unreleased`.
10. Help: the main manual is `help/src/hh/salamand/*.htm` (plug-in pages `plugins_*.htm`); older
    plug-ins have `src/plugins/<name>/help/*.hhp`, but **no `.chm` is produced by `build.cmd`**
    (no `hhc`/`.chm` in `build.cmd`, `src/vcxproj`, `tools`, none in `build/`) — the newer
    plug-ins (mdview, codeview) have no help; 071's `configuration_cmdshell.htm` is the model of a
    post-rebrand page.
11. `PRIVACY.md` in the **same change** (rule 083): see F11.
12. `tools/check_encoding.py` excludes `plugins/` — discipline, not the checker (070 §4.8).

### F11. PRIVACY.md impact

`PRIVACY.md` must change in the same change because the default build would gain (if `on`) a
plug-in that **starts a third-party program that talks to the network**:
- *When the program uses the network → Other network use* (`PRIVACY.md:355-395`): Git Client —
  fetch / pull / push / clone contact the remotes configured in the repository, only when the user
  starts them (or when an automatic periodic fetch is on — a privacy-relevant default!); what is
  sent is git's protocol, credentials handled by git's credential helper.
- *Components governed by others* (`PRIVACY.md:397-…`): Git for Windows, Git LFS, Git Credential
  Manager — their own settings, telemetry (GCM has none by default; to verify), and that the
  plug-in uses whichever `git` is on `PATH`.
- *What the program stores* (`:29-…`): recent repositories, window layout, commit-message drafts
  (if kept), any avatar cache. **Avatars** (SourceTree shows Gravatar pictures, screenshot) would
  send an e-mail hash to a third party — a new network communication; recommended off / absent.
- Any link the window opens (e.g. "open remote in browser") is "a new URL the program opens".

## Recommendations

1. **MVP — Plug-in identity.** Directory and internal name `gitclient` (`gitclient.spl`), display
   name "Git Client", registry key name "Git Client"; flags `FUNCTION_LOADSAVECONFIGURATION |
   FUNCTION_CONFIGURATION | FUNCTION_DYNAMICMENUEXT`; `plugins.cfg` `gitclient=on` once it is
   release-quality (until then `off` keeps it out of shipped trees and `PRIVACY.md`).
2. **MVP — Menu.** Plugins ▸ Git Client ▸ *Open Repository* (hot key), *Recent Repositories ▸*
   (dynamic, stable IDs per slot), *Clone…*, *Initialize Repository Here…*, separator,
   *Configuration…* via the Plugins Manager. Keep *Open Repository* **always enabled** and explain
   refusals in a message (a disabled item swallows its hot key silently, F2).
3. **MVP — Shortcut: Alt+Shift+G** as the default binding (G = Git, free in the program and every
   plug-in, works from the panel and the command line, no core change); document in the item's
   menu text and the manual that it is changed in Plugins Manager ▸ Keyboard Shortcuts, and that
   with *Alt+letter starts quick search* on it is typed into quick search — the window then opens
   with Ctrl+I (last plug-in command) or the menu. Alternative if the maintainer prefers the
   in-tree Ctrl+Shift convention: **Ctrl+Shift+Y** or **Ctrl+Shift+K** (no conflicts at all). Do
   not take Ctrl+Shift+G without first moving 312's browser-like *Go to Shortcut* key (core change,
   help pages, tests). (PLG-Q01.)
4. **MVP — Start directory.** On the main thread in `ExecuteMenuItem`: read `PANEL_SOURCE` path and
   type. Windows path → that folder; archive → the folder containing the archive (Command Shell
   rule); plug-in FS → message "The Git window opens for folders on a disk or network share" with
   *Open a Recent Repository* / *Browse…*. Then, on a worker thread (never on the main thread — a
   share may hang), run `git -C <dir> rev-parse --show-toplevel --git-dir --git-common-dir
   --is-inside-work-tree --is-inside-git-dir --show-superproject-working-tree` with a scrubbed
   `GIT_*` environment; take the innermost repository. Special case: when the panel's folder is
   not in a repository **and the focused item is a folder that is a repository root**, open that
   one (the user stands in `D:\Projects` on `tandemcommander`). (PLG-Q05, Q06.)
5. **MVP — Not in a repository.** A small chooser: *Open Recent Repository*, *Browse for a
   Repository…*, *Clone into This Folder…*, *Initialize a Repository Here*; never run `git init`
   without the user's click.
6. **MVP — One window, repository tabs** (SourceTree's layout, screenshot: `tandemcommander × + ▾`):
   one Git window per program instance with one tab per working tree; opening a repository that
   already has a tab activates the tab and brings the window to the front (identity = git's
   toplevel compared through `salsamefile.h`, so a SUBST / junction alias does not make a second
   tab; linked worktrees are separate tabs). Phase 2: *Open in New Window*. The window is an
   unowned top-level window with its own taskbar button (as File Comparator), not owned by the
   main window.
7. **MVP — Thread and loop.** One UI thread for the window, `CreateWindowExW` / `RegisterClassW`,
   **wide** loop (`GetMessageW`, `TranslateAcceleratorW`, `IsDialogMessageW`; rules 093/102),
   per-monitor-v2 DPI context on the thread (424) with `SalDpiMapRect` for a rectangle taken from
   the core; every git process and long computation on worker threads; `CThreadQueue` /
   `CWindowQueue`; `CallWithCallStack` for crash reports.
8. **MVP — Closing.** Declare the window with `SetWindowClosesUnattended(TRUE)` whenever no write
   operation runs and no commit-message text is unsaved; withdraw while one does and while inside
   a menu / box / shell context menu (`salloopclose.h`). Keep the commit-message draft per
   repository in `GetUserDataFolderW(SALUSERDATA_LOCAL)` so that typed text is never "work" for
   long. Normal exit with a write operation running: ask "Wait for it / Close anyway" — closing
   never kills `git.exe` (a killed git leaves `index.lock`); unattended close: refuse silently.
9. **MVP — Callbacks.** A locked queue of requests + `PostMenuExtCommand(id, TRUE)` for
   `FocusNameInPanel` ("Show in Panel", replaces SourceTree's *Explorer* button as the primary
   action; *Explorer* stays as a secondary) and `ChangePanelPath`; `PostChangeOnPathNotification`
   after every write operation; `AcceptChangeOnPathNotification` to mark a tab's status stale.
10. **MVP — Theme.** `ThemeApplyToTopLevel` + `ThemeApplyToDialog` on the window tree (dark list
    headers come with it), `GetThemeSysColor*` for custom drawing, rebuild on
    `PLUGINEVENT_COLORSCHANGED` broadcast to the window thread (427 pattern); menus through the
    core's `CGUIMenuBar` if verified dark, otherwise a shared lift of `darkmenu.*`.
11. **MVP — Icons.** Plug-in identity icon in the Fluent 2 set (417 rules). Toolbar / list glyphs:
    the plug-in's own Fluent 2 SVG files rasterized with the vendored nanosvg at the window's DPI,
    dark variants hand-made (416 rule); follow the active set **only if** interface 111 adds
    `GetIconSet` (PLG-Q12).
12. **Phase 2 — Interface 111** (one contract): `ViewFileW` / `EditFileW` (the user's F3 / F4
    associations), `OpenCommandShellW(dir)` (071's preset), `CompareFilesW(a, b)` (File
    Comparator), `GetIconSet()`; until then: View = `ViewFileInPluginViewer` (internal viewer or
    Code Viewer by name, temp copies through the disk cache), Edit = Windows association, Compare =
    fcremote when File Comparator is loaded, Terminal = change the panel path first or omit.
13. **Phase 2** — the shortcut pressed inside the Git window returns to the main window (toggle);
    *Recent Repositories* in the Change Drive / Hot Paths style; a configurable "open the
    superproject instead of the submodule" default.
14. **Later** — a "Git" submenu in the panels' context menu (needs a core API — plug-ins cannot add
    to the panel context menu today) and panel status badges (explicitly out of scope now); a
    "follow the active panel" mode (needs a path-changed event).
15. **MVP — Packaging** per F10, `PRIVACY.md` per F11 in the same change; no help page in MVP
    unless the maintainer wants one in `help/src/hh/salamand/` (PLG-Q24).

## Candidate requirements

- **PLG-R01** The Plugins menu MUST contain a *Git Client* submenu with at least *Open Repository*,
  *Recent Repositories*, *Clone…* and *Initialize Repository Here…*.
- **PLG-R02** *Open Repository* MUST have a default keyboard shortcut that no command of the program
  or of a shipped plug-in uses in any option combination documented in F3, and the user MUST be
  able to change it in Plugins Manager ▸ Keyboard Shortcuts.
- **PLG-R03** Pressing the shortcut in a panel or in the command line MUST open (or bring to the
  front) the Git window within 1 s on a local repository, also when the plug-in was not loaded yet.
- **PLG-R04** The shortcut MUST never do nothing silently: in a panel showing a plug-in file system
  it MUST show a message that names why and offers *Open Recent Repository* and *Browse…*.
- **PLG-R05** When the active panel shows a disk or UNC folder inside a working tree, the Git window
  MUST open on that working tree's root (git's toplevel), also from any subfolder and from inside
  the `.git` folder.
- **PLG-R06** When the active panel shows the inside of an archive, the Git window MUST treat the
  folder containing the archive as the start folder.
- **PLG-R07** When the start folder is not inside a working tree and the focused item is a folder
  that is the root of a working tree, the Git window MUST open that working tree.
- **PLG-R08** When no working tree is found, the Git window MUST offer Open Recent / Browse / Clone
  here / Initialize here and MUST NOT create a repository without an explicit click.
- **PLG-R09** Inside a submodule or a nested repository the Git window MUST open the innermost one
  and MUST offer a one-click switch to the containing repository.
- **PLG-R10** Opening a repository that is already open MUST activate its existing tab instead of a
  second one — also when it is reached through a SUBST drive, a junction or another letter case.
- **PLG-R11** Each linked worktree MUST be opened as its own tab, labelled so the user can tell it
  from the main working tree.
- **PLG-R12** Paths of any length the panels support (up to the Windows limit) MUST open; a path
  that cannot be handled MUST be refused with `IDS_TOOLONGPATH`-style text, never cut.
- **PLG-R13** Non-ASCII folder and file names (outside the ANSI code page) MUST appear and work
  correctly in every part of the Git window.
- **PLG-R14** A repository on which git reports "dubious ownership" MUST produce an explanation
  and MUST NOT change the user's global git configuration without an explicit confirmation.
- **PLG-R15** *Show in Panel* on a file of the Git window MUST bring the main window to the front
  with the file focused in the active panel.
- **PLG-R16** After a Git operation that changes the working tree, the panels showing folders of
  that working tree MUST show the new state without a manual refresh.
- **PLG-R17** The Git window MUST follow the program's theme (Default / Dark) at creation and on a
  live switch, without reopening, including title bar, menus, toolbar, lists and their headers,
  scrollbars, splitters and dialogs.
- **PLG-R18** The plug-in's icon in the Plugins menu, plug-in bar and Plugins Manager MUST come from
  the Fluent 2 set with a Dark variant when the Fluent 2 set is active.
- **PLG-R19** An installer's update MUST close an idle Git window without any prompt, and MUST be
  declined (without any prompt) while a write operation runs or an unsaved commit message exists.
- **PLG-R20** Closing the program normally while a Git write operation runs MUST ask before closing
  and MUST NOT terminate the running git process.
- **PLG-R21** The Git window MUST remember its placement and layout per monitor/DPI and restore it
  on the next open.
- **PLG-R22** In the portable edition every setting, list and draft of the Git Client MUST be
  stored in the portable copy's settings and nothing in the user's registry or profile.
- **PLG-R23** *Clear History* MUST remove the recent-repositories list (also from open windows), and
  with *Save history* off the list MUST NOT be saved.
- **PLG-R24** Unloading the plug-in in the Plugins Manager while a Git window is open MUST either
  close the window cleanly or refuse with an explanation — never crash or leave a thread running.
- **PLG-R25** The plug-in MUST build and ship through `plugins.cfg`, the solution and the
  translations pipeline with all 8 enabled languages, and `build.cmd full` MUST pass.
- **PLG-R26** `PRIVACY.md` MUST describe the Git Client's network use and stored data in the same
  change that enables it in the default build.
- **PLG-R27** Two portable copies running from different folders MUST NOT share or steal each
  other's Git window or single-instance objects.

## Risks and traps

- **Hot key swallowed** by a disabled menu item (`plugins2.cpp:560-567` vs `3658-3690`) — keep the
  item enabled (R04).
- **Alt+Shift+G and quick search**: with *Alt+letter starts quick search* the key never reaches
  plug-ins (`fileswn0.cpp:1752-1768`); the Windows Alt+Shift language-toggle chord must be verified
  on the hidden desktop (no real keyboard there → a person check). Ctrl+Alt+letter collides with
  AltGr on Czech/German layouts.
- **Ctrl+Shift+G looks free in the classic mode** (`saltabs.cpp:209` has `stkaNone`) and a
  default would even survive load (`keyboard.cpp:26`) — but it silently changes meaning with
  *Browser-like tab shortcuts*. Do not take it without a core change.
- **Main-thread-only services** (`GetPanelPath`, `FocusNameInPanel`, `ChangePanelPath`,
  `ViewFileInPluginViewer`, `ExecuteAssociation`) called from the Git thread corrupt state; the
  in-tree `Sleep(500)` hand-over is racy — use a queue. `PostMenuExtCommand(id, TRUE)` ids are
  limited to 0-999999 and run only when the program is idle (`SalamanderBusy`, rule 421: an idle
  decision is made in the main loop).
- **`lpCurrentDirectory` ≥ 259 characters** is refused by Windows for every program (071) — use
  `git -C`; git itself needs `core.longpaths` for long working-tree paths.
- **Paths from git use `/`** and are UTF-8; core APIs want UTF-8 with `\`; Win32 wants UTF-16 —
  `SalU8ToW` / `SalWToU8`; never `CP_ACP` / `A` APIs (rule 066); `voilà` best-fit trap with `A`
  shell APIs (104).
- **Inherited `GIT_*` environment variables** redirect git silently.
- **`.git` inside `.git`** (this repository's backlog worktree) — never decide by string matching
  on `\.git\`.
- **Same repository twice** through aliases — compare identity (`salsamefile.h`, 103), not names;
  case-insensitive names with `SalPathEqualOrdinalCI` (092).
- **Closing inside a loop**: the window shows the shell context menu for files (TortoiseGit and
  other shell extensions pump messages) — destroy deferred (`salloopclose.h`, 143).
- **Killing git** on close leaves `index.lock` / half-written refs — `Release` with `force` still
  terminates *threads*, so the process must not be a child that dies with the thread; keep
  process handles separate and never `TerminateProcess` git for a close.
- **Plug-in unload** frees the DLL: every thread, timer, hook and subclass of the plug-in must be
  gone first (File Comparator's 121 race between thread start and window registration).
- **The theme comment** in `spl_gen.h:3489-3492` says live switches are not pushed — outdated; rely
  on `PLUGINEVENT_COLORSCHANGED` (it also fires for viewer-colour changes, so rebuild cheaply).
- **Interface 111** forces every in-tree plug-in rebuild to require the new core (they are built for
  the current version) — normal practice, but the Git Client must not call 111 services in a 110
  core if it ever declares compatibility with older cores.
- **Translations**: new strings break `build.cmd full` until the two-stage `.slt` refresh is run by
  the feature itself (084); Git vocabulary must be pinned against machine translation.
- **PRIVACY.md** is a public claim referenced by winget; enabling the plug-in without the update is
  a defect (083). An automatic periodic fetch and avatars are new network behaviours.
- **Icon-set rule 416/417**: a new toolbar glyph needs a Fluent file and a hand-made dark variant;
  `check_iconset.py` and the plug-in id list must be updated or the build/tests fail.
- **Counts drift**: projects 79 → 81, plug-ins 31 → 32, enabled 20 → 21 in `CLAUDE.md`,
  `architecture/02`, `06`, `09`, `SAL_ICONSET_PLUGIN_ID_COUNT`.

## Open questions for the clarify phase

### PLG-Q01 — Default keyboard shortcut
**Question**: Which default shortcut opens the Git window?
**Why it matters**: The only mnemonic "G" keys are either reserved by the program (Ctrl+Shift+G,
312) or have caveats; the choice decides whether the core changes.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Alt+Shift+G | No core change; free everywhere (F3); does not work while *Alt+letter starts quick search* is on (default off) |
| B | Ctrl+Shift+G, and 312's browser-like *Go to Shortcut* moves to another key | VS Code habit; core + help + tests change; users of the browser mode relearn a key |
| C | Ctrl+Shift+Y (or K, H, L…) | Fits the in-tree Ctrl+Shift convention, zero caveats; no mnemonic |
| D | No default; the user assigns one | Nothing to defend; discoverability poor |

### PLG-Q02 — Plug-in display name and internal name
**Question**: What are the user-visible name and the internal (folder / DLL / registry) name?
**Why it matters**: Appears in menus, Plugins Manager, taskbar, translations (pinned), registry key; the internal name is permanent.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | "Git Client" / `gitclient` | Matches the request; neutral |
| B | "Git" / `git` | Shortest; `git` folder name collides visually with the tool name in paths and logs |
| C | "Tandem Git" / `tandemgit` | Branded; translation pin needed |

### PLG-Q03 — Enabled in the default build
**Question**: Is `gitclient=on` in `plugins.cfg` from the first release that carries it, or `off` until a later release?
**Why it matters**: `on` ships it in the installer, portable ZIP and winget and requires `PRIVACY.md` changes at once.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | `off` during development, `on` in the release that completes MVP | No half-finished plug-in ships |
| B | `on` immediately | Users see it early; PRIVACY.md and translations must be complete in the first change |

### PLG-Q04 — Tabs or windows
**Question**: One Git window with a tab per repository (SourceTree), or one window per repository?
**Why it matters**: Threading, close logic, taskbar behaviour, Alt+Tab, multi-monitor use.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One window with tabs; Phase 2 *Open in New Window* | Closest to SourceTree; one UI thread; one placement |
| B | One window per repository | Simpler close logic per window; many taskbar buttons; no tab strip to build |
| C | Tabs, and each tab can be torn off into its own window from the start | Most flexible; most work |

### PLG-Q05 — Start folder for an archive panel
**Question**: The active panel shows the inside of an archive — what does the shortcut do?
**Why it matters**: Consistency with Command Shell vs strictness.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Use the folder containing the archive (the Command Shell rule, `cmdshell.cpp:72-77`) | Predictable for users of the Command Shell |
| B | Refuse with a message | Strict; one more "nothing happened" |

### PLG-Q06 — Focused folder that is a repository
**Question**: When the panel's folder is not in a repository but the focused folder is a repository root, open the focused one?
**Why it matters**: The common case "standing in Projects, cursor on the project".
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, only when the panel folder itself is in no repository | Fast and unsurprising |
| B | Yes, always prefer the focused folder when it is a repository root | Opens a nested repo even from inside an outer one — surprising |
| C | No, only the panel folder counts | Simplest rule; extra navigation |

### PLG-Q07 — Selected repositories
**Question**: Several repository folders are selected in the panel — open all of them as tabs?
**Why it matters**: A cheap batch entry point; or confusing.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No in MVP (selection ignored) | Simple |
| B | Yes, a tab per selected repository root | Power-user convenience |

### PLG-Q08 — Submodules and nested repositories
**Question**: Inside a submodule (or a nested independent repository), which repository opens?
**Why it matters**: Users may expect the project they work on (the outer one).
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The innermost, with a one-click "Open containing repository" | Matches git and SourceTree |
| B | The outermost (superproject) | Surprising inside an independent nested repo |
| C | Ask every time | Extra click each time |

### PLG-Q09 — Not inside a repository
**Question**: What does the Git window offer when the start folder is in no repository?
**Why it matters**: Scope (Clone and Init in MVP?) and safety.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | A chooser: Recent / Browse / Clone into this folder / Initialize here | Covers all starts |
| B | Only Recent / Browse; Clone and Init come later | Smaller MVP |
| C | A plain message | Least useful |

### PLG-Q10 — Plug-in file systems (FTP, SFTP, …)
**Question**: The panel shows a plug-in file system — refuse, or open the last disk path of that panel (`GetLastWindowsPanelPath`)?
**Why it matters**: Avoids a dead key vs avoids opening something unexpected.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Refuse with a message offering Recent / Browse | Honest |
| B | Use the panel's last disk path silently | May open an unrelated repository |

### PLG-Q11 — Network shares and "dubious ownership"
**Question**: When git refuses a repository for ownership (`safe.directory`), may the Git window offer to add it to the user's global git configuration?
**Why it matters**: A write to `~/.gitconfig` is a security decision.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Explain and offer "Trust this repository" (adds exactly that path, after confirmation) | Usable on shares; one explicit write |
| B | Explain only; the user runs the git command | No writes to user config |
| C | Pass `-c safe.directory=<path>` per command without writing | Works silently; bypasses a git safety feature |

### PLG-Q12 — Icon set (Fluent 2 / Classic) in the Git window
**Question**: Must the Git window's own toolbar follow the program's *Icon style* (Fluent 2 / Classic)?
**Why it matters**: Needs interface 111 (`GetIconSet`) and a Classic set of Git glyphs that does not exist.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Always Fluent 2 (with Dark variants) in the Git window; only the plug-in's identity icon follows the set | No API change; no Classic artwork |
| B | Follow the set; Classic glyphs drawn for the plug-in | Interface 111 + extra artwork |

### PLG-Q13 — Interface 111 in this feature
**Question**: Does feature 449 extend the plug-in interface (F9 gaps: `ViewFileW`, `EditFileW`, `OpenCommandShellW`, `CompareFilesW`, `GetIconSet`)?
**Why it matters**: F3/F4 with the user's viewers/editors, Terminal and File Comparator integration are only clean with core services.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, one contract (111) with the five services | Clean integration; core change + contract + review |
| B | Only `ViewFileW` / `EditFileW` now, the rest later | Smaller; Terminal / Compare via workarounds |
| C | No API change; workarounds only | Plug-in-only feature; weaker integration (F9) |

### PLG-Q14 — "Terminal" button
**Question**: What does the toolbar's *Terminal* (SourceTree) open?
**Why it matters**: The program has a configurable Command Shell (071) that a plug-in cannot start today.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The user's Command Shell (071 preset) in the repository root, via `OpenCommandShellW` (111) | Consistent with the program |
| B | Git Bash always | Ignores the user's choice |
| C | Its own setting in the Git Client | Duplicates 071 |

### PLG-Q15 — "Explorer" button
**Question**: Replace SourceTree's *Explorer* with *Show in Panel* (Tandem Commander), keep both, or Explorer only?
**Why it matters**: The integration value of being a plug-in.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | *Show in Panel* as the button, *Open in Explorer* in the menu | Native to the program |
| B | Both buttons | More toolbar width |
| C | Explorer only | Ignores the host |

### PLG-Q16 — Which panel receives "Show in Panel"
**Question**: Focus in the active panel, the panel the window was opened from, or a choice?
**Why it matters**: The active panel may have changed since.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | The active panel | Predictable (Checksum / Disk Map do this) |
| B | The panel the window was opened from | Needs remembering left/right |
| C | Left / Right sub-items | Flexible, more UI |

### PLG-Q17 — File Comparator for two versions
**Question**: Should "Compare in File Comparator" exist in MVP (fcremote today needs File Comparator loaded; a 111 service would not)?
**Why it matters**: Scope vs the Git window's own diff.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Phase 2, through `CompareFilesW` (111) | MVP relies on the built-in diff view |
| B | MVP via fcremote, with a clear message when File Comparator is not loaded | Works today, fragile |
| C | Never — own diff only | Less integration |

### PLG-Q18 — Program exit with a running operation
**Question**: The user closes Tandem Commander while a push / pull / rebase runs — what happens?
**Why it matters**: Data safety vs a blocking exit.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Ask "Wait for it / Cancel closing"; never kill git | Safe; may delay exit |
| B | Close the window, let git finish in the background unseen | Fast exit; output and credential prompts lost |
| C | Refuse to close until it ends | Simple; annoying |

### PLG-Q19 — Commit message draft
**Question**: Keep the typed commit message per repository across closes (in the program's data folder)?
**Why it matters**: Makes the window "hold nothing to lose" (updates go through) and protects text.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes, per repository, deleted after a successful commit | Update-friendly; a file in `SALUSERDATA_LOCAL` |
| B | No; an unsaved message blocks unattended close and asks on normal close | No stored text |

### PLG-Q20 — Git window and the main window's lifetime
**Question**: Should the Git window be independent (own taskbar button) or owned by the main window (minimizes with it, stays above it)?
**Why it matters**: Multi-monitor work, Alt+Tab.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Independent top-level, own taskbar button (as File Comparator) | Works side by side on another monitor |
| B | Owned by the main window | Always above the main window; hides with it |

### PLG-Q21 — Recent repositories
**Question**: How many recent repositories are kept, and where are they listed?
**Why it matters**: Privacy (history), menu size.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | 10, in the Plugins submenu and the "not in a repository" chooser; history rules apply | Consistent with other histories |
| B | Unlimited bookmarks + recent (SourceTree's repository browser) | More UI; it is user data, not history |

### PLG-Q22 — Plugins bar button
**Question**: Should the plug-in put its button on the Plugins bar (identity icon) by default?
**Why it matters**: Discoverability vs bar clutter.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes (standard for plug-ins with `SetPluginMenuAndToolbarIcon`) | One click entry |
| B | No | Menu / key only |

### PLG-Q23 — Panel context menu "Git" submenu (later)
**Question**: Is a "Git" submenu in the panels' context menu planned (needs a new core API; plug-ins cannot add there today)?
**Why it matters**: Decides whether 111 should already reserve it.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Later feature, not in 449 | Keeps 449's scope; TortoiseGit users have shell menus anyway |
| B | Yes in 449 | Core context-menu API, bigger review |

### PLG-Q24 — Help
**Question**: Is a manual page required for the Git Client in this feature?
**Why it matters**: The build compiles no `.chm`; 071 wrote `help/src/hh/salamand/configuration_cmdshell.htm`.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | One overview page + configuration page in `help/src/hh/salamand/`, like 071 | Documents the shortcut and the start-folder rules |
| B | No help in MVP | Faster; F1 in the window has no target |

### PLG-Q25 — Periodic fetch default
**Question**: Should the Git window fetch automatically in the background (SourceTree does every N minutes)?
**Why it matters**: Unattended network traffic and credential prompts; `PRIVACY.md` wording ("only as a result of something you do").
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Off by default, an option | `PRIVACY.md` keeps its "you start it" claim |
| B | On by default | Fresher state; privacy statement must say so |

### PLG-Q26 — Avatars
**Question**: Show author avatars (Gravatar) as SourceTree does?
**Why it matters**: Sends e-mail hashes to a third party — a new network communication.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | No avatars (initials / colour badge drawn locally) | No network, no PRIVACY change |
| B | Opt-in Gravatar | PRIVACY.md section; cache in `SALUSERDATA_LOCAL` |

### PLG-Q27 — Second press of the shortcut
**Question**: Pressing the shortcut again while the Git window is open on the same repository — focus it, or open the repository of the current panel path if it differs?
**Why it matters**: Expected "jump" behaviour.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Activate the repository of the current panel (existing tab or a new tab) and bring the window up | Always "the repo I am in" |
| B | Just bring the window up | Ignores where the user is now |

### PLG-Q28 — The shortcut inside the Git window
**Question**: Should the same shortcut inside the Git window switch back to the main window?
**Why it matters**: Fast toggling between panels and Git.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | Yes (Phase 2) | Toggle feel; reads the binding from the plug-in's menu item |
| B | No | Alt+Tab only |

### PLG-Q29 — Category in the plug-in catalog
**Question**: Under which category is the Git Client listed in `architecture/09` and the Plugins Manager description?
**Why it matters**: Documentation only, but it frames future plug-ins.
| Option | Answer | Implications |
|--------|--------|--------------|
| A (recommended) | New "Developer tools" category | Room for later tools |
| B | "File tools" with File Comparator and Renamer | No new category |
