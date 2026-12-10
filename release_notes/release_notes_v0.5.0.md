# Tandem Commander 0.5.0

**Released 10 December 2026 · build 198 · Windows 11 or newer, 64-bit · feature release**

## New

- **Git Client — a window for your Git repositories.** **Ctrl+Shift+G** (or *Plugins ▸ Git Client*) opens the repository of the active panel's folder in a window laid out the way Git users know: branches, remotes, tags, stashes and submodules in a sidebar, *File Status* with staged and unstaged files and a commit box, *History* with the commit graph, and repository tabs. Stage, unstage and discard files, hunks and single lines; commit, branch, tag, fetch, pull, push (force push only with lease, never to a protected branch) and clone; merge, rebase, cherry-pick and revert with a conflict view; stash and reset; Git LFS. Diffs open side by side or in File Comparator. Every command that throws work away keeps a snapshot first, and *Edit ▸ Undo* takes the last one back. Long operations show a progress window whose *Cancel* stops only what is safe to stop (a pull's download, never its merge or a commit's hooks); a clean success closes it at once, and the repository waits until it closes. Git's questions — user name, password or token, SSH passphrase, an unknown host key — open in the Git window, a failed sign-in says what the server refused, and *Repository ▸ Sign In…* enters, replaces or removes a password; without a credential helper the Git Client keeps passwords in its own store, protected by Windows for your account, and never in its log. "+" opens a *New Tab* page to open, clone, create or reopen a repository, and the window always has a tab; the sidebar remembers which groups you expanded. A repository from an untrusted place opens safely: its hooks, filters and the other programs it names do not run until you trust it — this was checked by an in-depth review before the release. Light and Dark follow the program. Needs Git for Windows 2.41 or newer; interactive rebase, blame and Git status in the panels are not part of this version.
- **A Tree view of the panel (Alt+1).** The panel shows its folder as an expandable tree, like the explorer of a project in a development environment: Right / Left expand and collapse, Alt+Shift+Right expands a folder with everything below, *Set as Tree Root* (Ctrl+PgDn) and Backspace move the root. Copy, move, delete, rename, pack, the context menu, the clipboard and drag and drop work on the items you see, in their own folder; quick search finds items of the expanded folders; each panel and tab remembers its expanded folders. Indentation, guides and masks of items to hide (`node_modules;.git;*.obj`) are on the new *Options ▸ Configuration ▸ Tree View* page. Compare Directories is unavailable while a panel shows a tree.
- **The Markdown Viewer reads the file again** (#35): *View ▸ Refresh* (F5), and *View ▸ Automatic Refresh* (off by default) reloads every open viewer shortly after its file changes on disk. Every reload keeps the reading place; text added at the end does not move the view.
- **Copy, move and delete on a phone** (#36): in the Portable Devices panel, Copy and Move work from the phone to a disk folder and back (files and whole folders, also by dragging), and Delete, Create Directory and Rename work on the phone. A file is replaced only after the usual question and only once the new one has arrived whole; the source of a move is removed only when its copy is confirmed. No copying between two places on the phone itself, and no viewing of a file on the phone yet.
- **The Code Viewer keeps its search term** (#27): a window opened from the results of *Find Files* starts with the *Containing* text, otherwise with the text searched last in the Code Viewer or the internal viewer — also after a restart — so F3 searches at once. A term is never cut.

## Changed

- **Browse for a folder opens the modern Windows folder picker** — in the program and in the plug-ins: address bar, navigation pane, search, the title right in every language (it was garbled in Czech and other languages). A folder that no longer exists opens its nearest existing parent. The picker follows the Windows app theme, not the program's own Dark theme. The cut "path hints" link of Change Directory is gone.
- **The installer asks you to accept nothing**: no licence page, no disclaimer to tick and no *Ready to Install* page — the folder and the desktop-icon choice, then *Install*. The README's *Unattended installation* gives the command lines for a silent installation for the current user or for all users.
- **Both packages carry every licence text and copyright notice** their third-party parts require, in `LICENSE.txt` and the `doc` folder of the installation (the installer installed none before), among them the notices of all the Code Viewer's grammars and themes.
- **With browser-like tab shortcuts on, *Go to Shortcut* moves to Ctrl+Shift+L**, so that Ctrl+Shift+G opens the Git window in every setting.

## Fixed

**Viewers**

- **The Code Viewer and the Markdown Viewer appear at once also on a slow network** (#38) — every F3 waited up to about 2 seconds for a name lookup when the network's DNS server answered slowly, and the viewers' internal address was sent to Microsoft's SmartScreen service, although SmartScreen checks are meant to be off. Both are fixed; while a 0.4.0 or older copy runs at the same time and started the engine first, its SmartScreen setting stays until it ends.
- **Ctrl+Shift+B shows the clipboard picture in PictView again** (#37) — it opened an empty window; *Paste* is back in the viewer's Edit menu, context menu and toolbar.

**Names and text in any language**

- **The internal viewer finds accented words in a file shown in a code page** — in a Windows-1250 or Windows-1252 file, Find said "Cannot find the string" for `café` or `žluťoučký`; a letter the code page cannot show is never searched as a look-alike.
- **Environment variables passed to Tandem Commander keep their letters** — a folder name in Chinese became `???` and `à` became `a` in the program and in every program started from it.

**Keys and toolbars**

- **Rename in Place is on the bottom toolbar while Shift is held** (#24) — F6 reads *RenInPlace* and a click opens the edit box over the focused name; a label too long for its button is shortened at a whole letter.
- **A plug-in command bound to an F-key runs** — Ctrl+Alt+F6 was looked up as Ctrl+Alt+U and Numpad 1 as A, so a key could run another key's command. A Shift+F6 plug-in binding kept from before 0.3.0 now wins over Rename in Place; remove it in Plugins Manager to get Rename in Place back.
- **The window no longer jumps at start with panel tabs on** — the tab strips are in place from the first moment.

**Portable devices**

- **Opening or refreshing a phone folder no longer hangs the program** when the phone cannot describe one of its items; it shows the error once and goes to the folder above.

**Registry Editor**

- **A key path of 512 characters or longer is refused with "name too long"** instead of overrunning a buffer, and *Open Folder ▸ Active Folder* sends regedit the current key only when it was read whole.

**Other**

- **The program could close with an error report** when a folder changed while the panel's icons were being read, and every refresh of a panel left one system handle open.
- **A copy not installed by the installer no longer offers update levels it cannot use** — *When a new version is found* is greyed out there.

---

Install over the previous version — settings are preserved · Free software under the GNU GPL v2 or later · <https://tandemcommander.org> · full detail in `CHANGELOG.md`
