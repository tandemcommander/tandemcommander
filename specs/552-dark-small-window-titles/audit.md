# Audit: every titled window of the core and the shipped plug-ins (HEAD a7e00ebf0)

By reading every creation of a window or dialog (an independent agent, 2026-12-26), the places in question also measured. "Before the show" = the theme call runs before the
window is first visible. Shipped plug-ins: `on` in `plugins.cfg`.

## Light in the Dark theme before this feature

| Site | Window | Opened by | Verdict now |
|---|---|---|---|
| `src/dialogs3.cpp` `CWaitWindow::Create` | wait window (all callers below) | reading a tree, listing an archive, saving the configuration, ... | fixed (T004) |
| `src/plugins/pictview/wiawrap.cpp` `CProgressDlg` | "Scan Image" progress, light as a whole | PictView > Scan Image | fixed (T006) |
| `src/salamdr1.cpp` main window | title bar, colours and icons of the stored look | a start that imports a configuration with another theme | fixed (T007) |
| `src/pack3.cpp` `CExecuteWindow` | no title bar; a light frame of 3 pixels | an external archiver runs | fixed (T008) |
| Code Viewer, Markdown Viewer, DB Viewer, Disk Map; FTP Logs and operations, Checksum, the update notice | title bar of the old theme | open during a theme switch | fixed (T010, T011) |

Callers of the wait window. Directly: `icncache.cpp`, `mainwnd2.cpp` (2), `mainwnd3.cpp` (2), `plugins2.cpp` (5). Through `CreateSafeWaitWindow`: `fileswn2/3/5/6/7/8/b/t.cpp`,
`salamdr3.cpp`, `salamdr5.cpp`, `salshlib.cpp`, `plugins1.cpp`, `drivelst.cpp`, `mapi.cpp`, `viewer3.cpp`; plug-ins ftp, gitclient, portables, regedt, renamer, sftp, undelete.

## Dark before the show

- **Core**: main window (`salamdr1.cpp`), viewer (`viewer2.cpp`), every `CCommonDialog` (72 classes, `NotifDlgJustCreated`; also `CMessageBox`, Find, Tip of the Day), the
  configuration (its first page themes the frame).
- **Plug-in windows**: Code Viewer, Markdown Viewer, DB Viewer, PictView and its histogram, Disk Map and its log, FTP wait windows, Git Client and its difference window,
  File Comparator (created visible, but its `WM_CREATE` already applies the theme).
- **Plug-in dialogs on winliblt** (about 75 classes) and property sheets: `CDialog::CDialogProc` / `CPropSheetPageProc`; every shipped plug-in with winliblt calls `SetupWinLibTheme`.
- **Raw dialog procedures**, all in `WM_INITDIALOG`: ZIP 18, SFTP 10, UnCAB 4, Code Viewer 3, Markdown Viewer 2, Git Client 2.
- **Created, never shown**: `CGetDefWndPos`, FTP `HiddenSocketsWindow`, the notifier of Portables, Git Client askpass, `webkeeper.cpp`.

## Limits (stay light)

- **Boxes of Windows**: Open / Save, choosing a folder, colour, font, printing, network drives and their sign-in, certificate, icon, scanner choice, Recycle Bin and shell operations,
  shell Properties. Their content is light and has no documented dark mode; a dark bar alone would be the same defect reversed.
- **Plain message boxes of Windows** used where the program's own box cannot be: before the configuration is known (wrong command line, compatibility mode, too long path of the
  program), out of memory, a crash, a plug-in refusing an older program, a locked configuration, registry errors, a text too long for a field in a few plug-ins,
  `fcremote.exe` of the File Comparator, the shell extension (`shellext/copyhook.c`, inside Explorer).
- **The questions and dialogs a switch reaches**: dialogs of `CCommonDialog`, of winliblt, property sheets with their pages and the raw Find / Go to dialogs of both WebView2 viewers
  answer the message of a switch; another raw dialog gets the title bar and keeps the look of its controls until it is opened again.
- **The program's own boxes before the configuration is read** (`salamdr1.cpp`): the theme is not known yet.
- **The splash screen** has no title bar; its border is one grey pixel (`#646464`) in both themes.
- **Not shipped**: Automation (`abortpalette.cpp`, `guiform.cpp`) has no theming at all.
