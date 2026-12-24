# Closing report - 545-plugin-exact-names
Backlog item: plug-ins-delete-or-copy-another-file-when-a-name-ends-with - PictView and Git Client delete another file when a name ends with a dot or a space
Outcome: closed

## What changed

- **PictView** *Delete* and *Copy To* act on exactly the shown picture. When Windows would take its path for another one (`dir.\photo.png`,
  `photo.`) the program does the work itself: Delete asks first and says that the file cannot go to the Recycle Bin; Copy To asks before it
  replaces a file and puts the finished copy in its place. Ordinary names still go through the shell and the Recycle Bin.
- **Git Client**: *Discard* deletes exactly the chosen file or folder, after a question. Git itself reads `twin.` as `twin` and cannot be given
  the exact name, so *Stage*, *Stage All*, *Stash*, a switch, merge, pull, rebase, cherry-pick, revert, reset, *Pop* and a repository in a folder
  `rep.` are refused with a message when Git would read, overwrite or remove the other file.
- **The other shipped plug-ins** (all 21 gone through, the list is `places.md`): Renamer, Disk Map, Registry Editor, Checksum, File Comparator,
  SFTP, ZIP and Undelete had places that acted on or offered the other item; the table is in `fix-log.md`, *The places that were wrong*.
- **`tools/check_plain_paths.py`** runs with every build and refuses a call of Windows, the shell or the C library in a shipped plug-in that gets
  a plain path without a marked reason (`contracts/plain-path-mark.md`).
- Texts: 12 new (Git Client 4, PictView 5, Disk Map 2, Renamer 1) in all eight languages.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **PictView, the Git Client and other plug-ins: another file deleted, copied or opened when a name ends with a dot or a space** (feature 545):
  with `dir.\photo.png` beside `dir\photo.png`, PictView's *Delete* and *Copy To* took the other picture, and *Discard* in the Git Client
  deleted `twin` instead of `twin.`. Now they act on exactly the chosen file; it cannot go to the Recycle Bin, so the program asks before
  it deletes it. A Git command that would read, overwrite or remove the other file is refused with a message, because Git cannot be
  given such a name. The same is corrected in Renamer (commands), Disk Map (opening), Registry Editor (export), Checksum, File
  Comparator, SFTP, ZIP and Undelete. *Stash* with *Include untracked files* now also takes the files out of the working tree; before,
  they stayed and a later *Pop* failed. Limit: Git commands stay refused in such a repository until the file beside is renamed or Git
  stops tracking the name.

## Measurements

Probe `probe/exact545_sbx.ps1` in Windows Sandbox, the Release build of 7b407a170 against this feature; every row is in `fix-log.md`,
*Probe before and after*. `probe/guard545.py`: the Git Client's own start of Git against real Git, 88 rows.

## Checks

- `build.cmd` (Debug) and `build.cmd full release`: BUILD SUCCEEDED; `saltests` 777,509 checks, 0 failed.
- Encoding guard `TOTAL: 0 finding(s)`; plain paths 0 findings in 501 places, self-test 67 cases; code-page calls, path buffers, probe captures
  and plug-in services 0 findings; `translate.slt --verify` 306 files byte-exact.
- Sandbox probe: the build before 23 FAIL of 37 rows, this feature 0; `guard545.py` 88 rows, 0 wrong.

## Reviews

A second opinion of `codex` (14 points, 12 taken) and six independent reviews; details in `fix-log.md`, *Review*.

1. One MUST: with `core.protectNTFS=false` a switch, merge, pull, cherry-pick, revert or *Pop* removed or overwrote the neighbour - fixed.
2. Two MUST: the same through a rebase over a commit that adds and a later one that removes the name; `--autostash` was not judged as the
   stash it is - fixed.
3. One MUST: a user's file `dir` was deleted for `dir./x`; a long neighbour path and submodules - fixed.
4. No MUST: a regression of the export name in Registry Editor, renames followed by a picked change - fixed.
5. No MUST: a new file that follows the rename of its folder - fixed.
6. Only the last commit: two notes of severity 2 and 1, recorded.

## Maintainer decisions

One item for all plug-ins, the check with the build, every further place fixed here, never split: followed. The stop limits of ten: a
decision about the procedure, marked so in the spec; no limit was reached.

## Owed to a person

The CHANGELOG entry above. No row was left not driven.

## Limits

- Making a ZIP self-extractor in a folder `dir.` still ends with "cannot add the icon", a message that does not name the folder.
- A repository with `core.protectNTFS=false` and such a name: *Stage All*, *Stash* and other commands stay refused while the neighbour is there;
  a merge does not follow folder renames.

## Findings fixed on the way

See `fix-log.md`, *Findings fixed on the way* and *Second opinion*. The ones a user can meet: *Stash* with untracked files left them in the
working tree; a discarded item that could not be deleted was reported as done; paths cut in PictView's Copy To and File > Open; *Create
Repository* and *Clone* made a relative folder in the program's own current folder; Disk Map's tooltips had no file type; Renamer removed
the wrong folder after the external editor.

## New Inbox items

None.
