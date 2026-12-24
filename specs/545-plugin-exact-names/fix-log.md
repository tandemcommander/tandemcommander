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

`twin.` in the index beside the file `twin` (written there with `core.protectNTFS=false`; measured again after review 1, with
`core.fscache` on and off - the first version of this table said that `add -A` stores the wrong content also by default, which is not so):

| Command | `core.protectNTFS=true` (default) | `core.protectNTFS=false` |
|---|---|---|
| `add -A`, `commit -a` | error 128, or `twin.` leaves the index | the content of `twin` is stored under `twin.` |
| `reset --hard`, `stash push` | "invalid path", `twin` stays | the stored `twin.` is written over the changed `twin` |
| `switch`, `checkout`, fast-forward `merge`, `cherry-pick`, `revert` that remove `twin.` | refused by Git | `twin` with the same content is deleted; a changed one: refused by Git |
| `merge` / `rebase --autostash` that change `twin.` | refused by Git | `twin` is overwritten, also with conflict markers |
| `reset --hard` to a commit that brings `twin.`, `twin` not in the index | refused by Git | `twin` is overwritten |
| `switch`, `merge`, `stash pop` that bring `twin.`, `twin` ignored | refused by Git | `twin` is overwritten |

| Command | Result |
|---|---|
| `rebase` over a commit that adds `twin.` and a later one that removes it (review 2), `twin` ignored, `core.protectNTFS=false` | `twin` is deleted, also with `--continue` and `--skip` after a stop |
| `merge --autostash` with `twin.` in the index and `twin` changed, default | error 128; the changes of every file are gone from the work tree and in no stash (only `.git/MERGE_AUTOSTASH` names them) |
| the same with `core.protectNTFS=false`, and `rebase --autostash` | `twin` is overwritten |
| `dir./x` in the index or in the target, a file `dir` of the user (review 3), `core.protectNTFS=false`: `stash push`, `reset --hard`, `switch`, `merge` | `dir` is deleted, Git makes a folder of it |
| `switch`, `pull`, `pull --rebase`, `reset --hard` with `submodule.recurse=true`, a submodule with `core.protectNTFS=false` | the neighbour in the submodule is overwritten; with `-c core.protectNTFS=true` on the run refused by Git, in the submodule too. `merge` and `rebase` do not enter submodules |
| `cherry-pick`, `revert`, `stash pop` of a change to `a.txt` that the current branch renamed to `twin.` (review 4), `core.protectNTFS=false`, `twin` with the same content | the change is written into `twin`; other content is refused by Git |
| `cherry-pick`, `stash pop`, `merge`, `rebase` of a new `old/b.txt` while the other side renamed `old/` to `dir./` (review 5), `core.protectNTFS=false`, `dir\b.txt` ignored | `dir\b.txt` is overwritten; with `merge.directoryRenames=false` the new file stays in `old/` |
| `git lfs checkout` with `twin.` in the index | writes `twin` when it is missing or an LFS pointer, whatever `core.protectNTFS` says |
| `git --literal-pathspecs stash push -u` | the untracked files are in the stash and stay in the work tree, too: Git's own `clean :/` is read literally |

Recycle Bin (measured in 542): a folder with `twin.` and `twin` inside is recycled whole; with a lone `dot.` inside 0x80070002,
nothing touched.

## The list and the check

`tools/check_plain_paths.py` looks at every call of a listed function of Windows, the shell and the C library in the sources of
the 21 shipped plug-ins, their helpers, the shared plug-in code and the shell extension. First run 308 places without a
judgement, at the end `TOTAL: 0 finding(s), 501 places in 778 files`; the list is `places.md`. Self-test: 67 cases, 0 failed.
Known limits: a listed call inside a `#define`, `IPersistFile::Load` / `Save`, GDI+ files and the `...Transacted` functions are not looked at
(read once: the one place, the shortcut reader of the shared file dialog, leaves such folders out); `LoadImage` is looked at only when the call itself says `LR_LOADFROMFILE`; vendored code (7za, exif) is reported, not checked.
A converter gives a relative path back as it is (only a full path has an exact form); the check does not see that.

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
- **Git Client, commands that bring the work tree to another state** (switch, merge, pull, rebase, cherry-pick, revert, reset, stash
  pop): Git itself leaves the neighbour alone unless `core.protectNTFS` is switched off, so only then the names of the index and of
  the target are compared, and the run is refused only when a name that differs has a neighbour on the disk. A refusal of every
  repository with such a name would have held the user on the branch. A stage all or a stash is refused only when the name or its
  neighbour is on the disk: a name that is nowhere is just recorded as deleted. A pull in one step fetches first. A rebase does commits again one after another: every name
  those commits touch counts, also one that comes and goes; `--continue`, `--skip` and `--abort` read what is still to come from Git's
  own state files. `--autostash` (also from `rebase.autoStash` / `merge.autoStash`) is judged as the stash it is, whatever
  `core.protectNTFS` says. The message names two
  ways out (rename the neighbour, stop tracking the name).
- **What counts as a neighbour**: the item with the name Windows makes of the path (`GetFullPathNameW`, then its exact form, so a path of
  more than 260 characters is found, too), and a file or a link that stands where a folder of the name would be. An empty folder `dir`
  beside an empty `dir.` is not seen (Git lists no empty folders): *Stash* with untracked files may remove it; nothing in it can be lost.
- **Renames**: Git writes a picked change into the new name of a renamed file. A cherry-pick, a revert and a *Pop* are refused when the
  index has a name with a neighbour and the change touches a file that is not in the index. A new file follows only the rename of its
  whole folder, to a name no state holds: when such a name was seen, the run gets `merge.directoryRenames=false`. That holds for every
  folder rename of the run, also one without such a name: the new file then stays in the old folder, without a word.
- **A pull in one step** fetches, is judged, and fetches again: a commit pushed in between is not judged. The program's own pull takes
  two steps when it knows the branch.
- **A new name the user types** (Registry Editor, export) gets the name Windows gives it, as before: `a.reg ` stands for `a.reg`. Only
  the folders above it, and a file with exactly that name, are taken as they are written.
- **ZIP**: making a self-extractor in a folder `dir.` ends with "cannot add the icon", as before 545 (Windows cannot load the module by
  its exact name); no other file is touched. The message does not name the folder (SC-004): a known limit.
- **Submodules** are not looked into: a run that may enter them (`submodule.recurse`) is started with `core.protectNTFS` switched on.
- **Who is held by this**: with `core.protectNTFS=false` and only `twin.` in the repository Git's own checkout makes the file `twin`; from
  then on *Stage All*, *Stash* and a switch to a branch without `twin.` are refused until one of the two ways out is taken. Nothing
  tells that file from one of the user's; refusing is the safe side. *Checkout LFS Files* and *Pull LFS Content* are refused for every such
  name with a neighbour, also when the file is not an LFS one.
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

## The places that were wrong

PictView and the Git Client have probe rows (below). In the other plug-ins these acted on, or offered, another item:

| Plug-in | Place | Now | Proof |
|---|---|---|---|
| Renamer | a command (filter) in the folder `dir.` ran in `dir` | refused with a message | probe N-CMD |
| Disk Map | opening `photo.` from the map, Windows' commands in its menu | refused; the menu says why | probe D-OPEN (the menu: the same test of the name) |
| Registry Editor | export to `dir.\key.reg` was written to `dir\key.reg` | written to exactly that file | probe R-EXP |
| Registry Editor, Renamer | the external editor got the 8.3 name of, or a folder of, another file | the exact file's 8.3 name, or refused | read; `GetShortPathNameW` measured above, the test of the name in `saltests` |
| Checksum | Save: the question about an existing file looked at another one | the exact file | read; the same exact form as in `saltests` |
| Checksum, File Comparator, SFTP, Registry Editor | the file dialog opened in `dir` for `dir.` | opens without a folder | read; the test of the name in `saltests` |
| Disk Map | icon and type of `photo.` taken from `photo` | by the text of the name | read |
| ZIP, Undelete | icon file and volume folder with such a name | the exact form | read |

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

New texts: Git Client 4 (two of them after review 1), Renamer 1, Disk Map 2, PictView 5, in 8 languages. Dry runs showed exactly those gaps (Spanish PictView
one more: an older text that stays English). DeepL: 2,208 + 1,816 + 1,832 + 3,148 + 3,320 characters. Pinned in
`translations/ui-overrides.json` (`_feature_545`): the wording of the core's message on altered names, the formal register, the
words for the Recycle Bin. `translate.slt --verify`: 306 files byte-exact.

## Review

### Review 1 (e13b0545e): 1 MUST, 4 SHOULD, 5 NOTE

| Finding | Done |
|---|---|
| MUST: with `core.protectNTFS=false` switch, merge, pull, rebase, revert, cherry-pick delete or overwrite the neighbour | measured (above, also the direction the reviewer had not tried: the target brings `twin.`), fixed: `SalGitMoveOf`, `SalGitAlteredChanged`, `GcRunNamesOk`; probe G-POP, G-PULL |
| SHOULD: the record said `add -A` stores the wrong content also by default | measured again, corrected here and in the comment; G-STAGETRK runs with `core.protectNTFS=false` |
| SHOULD: *Create Repository* and *Clone* with a relative folder made it in the program's current folder | fixed: a full path is asked for (new text) |
| SHOULD: the check took `w + 4`, a buffer filled again, `std::ofstream` | fixed, 12 more self-test cases; one place gave nothing new |
| SHOULD: no evidence for the other plug-ins | table above, probe rows N, D, R |
| NOTE: "Rename the item first" cannot be followed for a name that is only in the index | a text of its own; a name that is nowhere on the disk is no longer refused |
| NOTE: G-OPEN judges the title only | kept: the reason is painted text, the picture was looked at; the strip names the repository, *Details* the reason |
| NOTE: a space typed behind the folder in Copy To | fixed: it counts only when such a folder exists; probe P-COPYSPACE |
| NOTE: vendored code | named in the list and check section |

### Review 2 (09ac29b84): 2 MUST, 3 SHOULD, 3 NOTE

| Finding | Done |
|---|---|
| MUST: a rebase (also `pull --rebase`, `--continue`, `--skip`) deletes `twin` when a commit adds `twin.` and a later one removes it | fixed: `CSalGitMove::Replays`, `SalGitAlteredTouchedArgs`, `SalGitTodoCommits`, `GcReadGitState`; a `commit` that brings back `MERGE_AUTOSTASH` is judged, too |
| MUST: `--autostash` and the two settings are a stash that was not judged | fixed: `SalGitRunSweepsTracked`, `SalGitAutostashSettings` |
| SHOULD: `revert -m 2` was compared with parent 1 | fixed, the same for `cherry-pick -m` |
| SHOULD: D-OPEN and R-EXP named as proof although the rows did not drive the plug-ins | the probe's mistakes corrected, run again (table below) |
| SHOULD: *Stage All* refused for a file marked skip-worktree or assume-unchanged | fixed: Git does not open such a file, it is left out |
| NOTE: who is held by the refusal | named above |
| NOTE: the check missed an alias of `std::filesystem`, `using`, a function pointer | fixed, 5 more self-test cases |
| NOTE: a relative path given to a converter | named in the list and check section |

### Review 3 (047d7f86e): 1 MUST, 2 SHOULD, 4 NOTE

| Finding | Done |
|---|---|
| MUST: a user's file `dir` is deleted for `dir./x` (stash, reset --hard, switch, merge, rebase) | fixed: `GcAlteredOnDisk` looks at every folder of the name as Windows reads it |
| SHOULD: a neighbour whose path has 260 characters or more is not seen when Windows' long paths are off | fixed: looked for by the exact form of the name Windows makes of it |
| SHOULD: a switch enters a submodule nobody judged (`submodule.recurse`) | fixed: such a run gets `core.protectNTFS=true`, which Git hands on to the submodules |
| NOTE: an empty `dir` beside an empty `dir.` | named above |
| NOTE: the check missed `resize`, a second name (reference) of a variable, `IFileOperation` | fixed, 3 more self-test cases |
| NOTE: one row of `guard545.py` proved nothing | corrected |
| NOTE: the row G-OPEN shows that the wrong repository is not opened, not the message | as in review 1: the reason is painted text, the picture was looked at |

### Review 4 (8eaf61c99): no MUST, 2 SHOULD, 4 NOTE

| Finding | Done |
|---|---|
| SHOULD: Registry Editor: a name typed with a space or a dot at its end made such a file and skipped the question (row DOT of 486) | fixed: `SalNewNameLikeWindowsW`; probe rows R-EXPSPACE, R-EXPDOT |
| SHOULD: cherry-pick, revert and stash pop follow a rename to `twin.` | fixed: `SalGitChangeMayFollowRename`; measured |
| NOTE: `lfs checkout` was not judged | fixed: judged as a run that writes the files of the index |
| NOTE: the check: `std::swap`, five rare forms | swap fixed; the others named as limits |
| NOTE: the ZIP message, a pull in one step | recorded above |

### Review 5 (a9871bfce, mainly the changes after review 4): no MUST, 1 SHOULD, 4 NOTE

| Finding | Done |
|---|---|
| SHOULD: a new file follows the rename of its folder to `dir./` and is written over the ignored `dir\b.txt` | fixed: `merge.directoryRenames=false` for the run; measured beside raw Git |
| NOTE: a range given to cherry-pick is not looked through for renames (the program gives single commits) | fixed: every such name of the index counts then |
| NOTE: *Checkout LFS Files* is refused for a file that is not an LFS one | named in *Who is held by this*; the row of `guard545.py` shows the refusal only |
| NOTE: Registry Editor: an export to a new file `nul` would make a file no other program can open | fixed: refused as a bad path |
| NOTE: the probe table was behind | brought up to date, with the two rows on the build before |

### Review 6 (4bb440e65, only the commit after review 5): no MUST, no SHOULD, 2 NOTE

Severity 2: folder renames of the whole run are not followed once such a name was seen - recorded under *Renames*. Severity 1: `aux.`
typed for an existing file `aux` is refused, `aux` works - left. 88 rows of `guard545.py` and ten cases of the reviewer beside raw Git: no loss.

## Probe before and after

`probe/exact545_sbx.ps1` in Windows Sandbox (Windows 11 26300), Release builds.

| Row | What | 7b407a170 | feature |
|---|---|---|---|
| P-DEL | PictView Delete of `dir.\photo.png`, answer Yes | FAIL | PASS |
| P-DELNO | the same, answer No | FAIL | PASS |
| P-DELSHIFT | Shift+Delete | FAIL | PASS |
| P-DELRO | a read-only picture | FAIL | PASS |
| P-DELCTL | control: `dir\photo.png` | PASS | PASS |
| P-COPY | Copy To of `dir.\photo.png` | FAIL | PASS |
| P-COPYTO | Copy To into the folder `t.` | FAIL | PASS |
| P-COPYOVER | over an existing file, Yes | FAIL | PASS |
| P-COPYOVERNO | over an existing file, No | FAIL | PASS |
| P-COPYSELF | onto itself | FAIL | PASS |
| P-COPYSPACE | a space typed behind the folder | FAIL | PASS |
| P-COPYCTL | control: `dir\photo.png` | PASS | PASS |
| G-DISC | Discard of `twin.`, Yes | FAIL | PASS |
| G-DISCNO | Discard of `twin.`, No | FAIL | PASS |
| G-DISCDIR | Discard of `dir.\x.txt` | FAIL | PASS |
| G-DISCCTL | control: `one.txt` | PASS | PASS |
| G-STAGE | Stage All with `twin.` untracked | FAIL | PASS |
| G-STAGECTL | control | PASS | PASS |
| G-STAGETRK | Stage All with `twin.` tracked | FAIL | PASS |
| G-STASH | Stash with untracked files, `twin.` there | FAIL | PASS |
| G-STASHCTL | control: `one.txt` leaves the work tree | FAIL | PASS |
| G-POP | Pop that brings `twin.` | FAIL | PASS |
| G-POPCTL | control | PASS | PASS |
| G-PULL | Pull that removes `twin.` | FAIL | PASS |
| G-PULLCTL | control | PASS | PASS |
| G-OPEN | Git window for the repository `rep.` | FAIL | PASS |
| G-OPENCTL | control: `rep` | PASS | PASS |
| K-VERIFY | Checksum Verify in `dir.` | PASS | PASS |
| K-VERIFYCTL | control | PASS | PASS |
| N-CMD | Renamer command in `dir.` | FAIL | PASS |
| N-CMDCTL | control | PASS | PASS |
| D-OPEN | Disk Map opens `dir.\run.cmd` | FAIL | PASS |
| D-OPENCTL | control | PASS | PASS |
| R-EXP | Registry Editor exports to `dir.\key.reg` | FAIL | PASS |
| R-EXPCTL | control | PASS | PASS |
| R-EXPSPACE | a new name typed with a space at its end: the existing file is asked about | PASS | PASS |
| R-EXPDOT | the same with a dot | PASS | PASS |

In short: before 23 FAIL of 37, after 0. The whole probe was run again on the final build (4bb440e65): no FAIL.

G-STASHCTL fails before because of the stash defect named in *Findings fixed on the way*.

`probe/guard545.py` (the Git Client's own start of Git against real Git, without the program): 88 rows with `core.protectNTFS` switched off
and with its default, 0 wrong. The build of review 3 failed 12 of the 62 rows made for it, the build of
review 4 five of the next 14, the build of review 5 four of the last 12. Ordinary repositories, marked files and a rebase without a
neighbour run. The message it shows is Windows' text of error 123, because the plug-in's texts are not loaded there.

## Checks

| Check | Result |
|---|---|
| `build.cmd` (Debug) | BUILD SUCCEEDED |
| `build.cmd full release` | BUILD SUCCEEDED |
| `probe/guard545.py` | 88 rows, 0 wrong |
| `saltests` | 777,509 checks, 0 failed |
| the source guards | 0 findings each |
