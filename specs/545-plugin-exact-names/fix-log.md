# Fix log - 545

Backlog item `plug-ins-delete-or-copy-another-file-when-a-name-ends-with`. HEAD at the start: 7b407a170, Windows 11 26300,
Git 2.51.1.windows.

## Measured before any change

Small programs that call Windows the way the plug-ins do; the pair is `dir.\photo.png` beside `dir\photo.png` or `twin.`
beside `twin`, each with its own content.

| What | Result |
|---|---|
| `SHFileOperationW` FO_DELETE, plain `dir.\photo.png` (PictView Delete) | returns 0, `dir\photo.png` is gone |
| `SHFileOperationW` FO_COPY, plain `dir.\photo.png` (PictView Copy To) | the copy holds the content of `dir\photo.png` |
| the same with `\\?\...` | 124, nothing touched |
| `DeleteFileW("twin.")` | deletes `twin` |
| `SetCurrentDirectoryW`, `CreateProcessW` with the folder `dir.` | the process runs in `dir`; `cmd` refuses the exact form |
| exact form fails | `LoadLibraryExW` (data file), `ExtractIconExW`, `SHGetFileInfoW` |
| exact form works | `GetDiskFreeSpaceW`, `GetVolumePathNameW` (answers `\\?\C:\`), `GetShortPathNameW`, `StgOpenStorage`, `GetNamedSecurityInfoW` (plain: error 3), `GetVolumeInformationW`, `GetDriveTypeW`, `regedit /e` |

Git, also with its default `core.protectNTFS=true`:

| Command | Result |
|---|---|
| `git clean -f -- twin.` | deletes `twin` |
| `git stash push -u` of the whole tree | returns 0, says `Ignoring path twin.` and runs the same clean inside |
| `git add twin.`, `add -A`, `hash-object twin.` | refused; with `core.protectNTFS=false` the content of `twin` is stored under `twin.` |
| `git -C rep.`, or started in `rep.` | works in the repository `rep` |

| `git add -A` when `twin.` is in the index and `twin` has changed, default settings | returns 0, the content of `twin` is stored under `twin.` |
| `git reset --hard` in such a repository with `core.protectNTFS=false` | writes the stored `twin.` over the changed `twin` |
| `git --literal-pathspecs stash push -u` | the untracked files are in the stash and stay in the work tree, too: Git's own `clean :/` is read literally |

Recycle Bin (measured in 542): a folder with `twin.` and `twin` inside is recycled whole; with a lone `dot.` inside 0x80070002,
nothing touched.

## The list and the check

`tools/check_plain_paths.py` looks at every call of a listed function of Windows, the shell and the C library in the sources of
the 21 shipped plug-ins, their helpers, the shared plug-in code and the shell extension. First run 308 places without a
judgement, at the end `TOTAL: 0 finding(s), 495 places in 778 files`; the list is `places.md`. Self-test: 46 cases, 0 failed.
Known limit: `LoadImage` is looked at only when the call itself says `LR_LOADFROMFILE`.

Negative control (T022), in a copy of the tree: one call with a plain path (`DeleteFileW`, `SHFileOperationW`, `CreateFileW`,
`ShellExecuteW` in turn) added to a source of each of the 21 shipped plug-ins, of the shared code, the shell extension and
`src/common`: all 24 refused, exit 1.

## Design choices on the way

- **PictView, altered name or a path the shell cannot take**: the program does the work itself. Delete asks (No is the default)
  and says that the file cannot go to the Recycle Bin; a read-only file is deleted after the same Yes. Copy To copies with
  "fail if it exists"; an existing target is asked about, the copy is made beside it and put in its place
  (`SalReplaceWithTempW`). Ordinary names still go to the shell.
- **Copy To destinations of MAX_PATH bytes and more** are stored under a value name of their own (`"%d Long"`), an older
  version would cut them.
- **Git Client**: the guard sits where Git is started (`GcRunAlteredName`) and where a job begins, so that no step of a job runs
  when a later one would be refused. A sweep of the work tree (stash with untracked files, stage all, clean) first reads the
  untracked names; when they cannot be read, nothing is swept.
- **External programs** get the exact form only where it was measured to work (`regedit /e`); otherwise they are not started.

## Findings fixed on the way (severity 5 or less, and the maintainer's decision on the code gone through)

- Git Client: a discarded item that could not be deleted was reported as done - now a message names it. The delete of a folder
  tree was a recursion - now a loop, and a folder replaced by a link during it is not followed.
- PictView: the folder and the name in Copy To were cut at MAX_PATH bytes; the target's folder was not told about the new file;
  File > Open got a cut initial folder; a leak in the loading of the configuration when a value was missing.
- Renamer and Registry Editor: the check of the temporary file's writing was inverted, two leaks (memory, a handle), Renamer
  removed the wrong folder after the external editor.
- Disk Map: the file type in the tooltips was always empty; the buffer of the icon's path was too small for a long path.
- Git Client: *Stash* with *Include untracked files* left the files in the work tree although they were in the stash (a later
  *Pop* then refused): the plug-in's literal reading of paths reached Git's own clean-up. Found by the control row of the probe.
- ZIP: the icon of a self-extractor and Undelete's volume paths go the exact way.
- Registry Editor: a temporary name whose last character would be a dot or a space gets `_` there.

## Second opinion (T027)

`agy` was at its limit (429, 43 hours). `codex` (read-only, `git status` the same before and after) reported 14 points; each was
checked in the code or measured:

| Point | Done |
|---|---|
| Registry Editor: a temporary folder path of about 258 bytes, writes behind the buffer | fixed: refused with the message about the temporary file |
| Git: an altered name already in the index (stage all, stash, reset --hard) | measured (above), fixed: `SalGitRunSweepsTracked`, asks Git only for such names |
| PictView: `..\other` in Copy To from `\\server\share` could leave the share | fixed: the root is server and share |
| PictView: the target replaced by another file between the question and the replace | fixed: the identity is compared again, refused |
| Git: a `.git` file that leads to `repo.` | fixed: refused when the repository is opened |
| PictView: date and time formats of 49 characters each overflow the text of the overwrite question | fixed: bounded |
| Git: clone from the local folder `rep.` | fixed: refused |
| Checksum: a failed look at the target passed as "not there" | fixed: asked about unless Windows says it is not there |
| Git: an item that may not be read passed as recycled | fixed the same way |
| Git: `\\?\` put before a share path of 240 characters | fixed: the exact form for every path |
| Disk Map: a path that does not fit was replaced by the bare name (my fallback) | fixed: only the text of the name is used |
| the check: `assign` after the exact form, `GetOpenFileName` / `GetSaveFileName` | fixed; the dialogs of File Comparator and SFTP got the guard the others had |
| the check: `LoadImage` with its flags in a variable | not changed: only wrappers of the vendored WTL do it, with resources |
| Renamer: a command run from a share starts in the Windows folder (`cmd` has no UNC current folder) | not changed: `cmd` says so in its own output, which Renamer shows; the same in every command shell |

## Translations

New texts: Git Client 2, Renamer 1, Disk Map 2, PictView 5, in 8 languages. Dry runs showed exactly those gaps (Spanish PictView
one more: an older text that stays English). DeepL: 2,208 + 1,816 + 1,832 + 3,148 characters. Pinned in
`translations/ui-overrides.json` (`_feature_545`): the wording of the core's message on altered names, the formal register, the
words for the Recycle Bin. `translate.slt --verify`: 306 files byte-exact.

## Checks

| Check | Result |
|---|---|
| `build.cmd` (Debug) | BUILD SUCCEEDED |
| `build.cmd full release` | BUILD SUCCEEDED |
| `saltests` | 777,404 checks, 0 failed |
| the source guards | 0 findings each |
