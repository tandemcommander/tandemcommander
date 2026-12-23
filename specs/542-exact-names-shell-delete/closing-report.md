# Closing report - 542-exact-names-shell-delete
Backlog item: drag-and-drop-and-the-shell-context-menu-act-on-twin-when - Names ending with a dot or space, long paths: wrong item in shell actions, deletes
Outcome: closed

## What changed

- **Shell actions act on the selected item or not at all.** Windows reads `twin.` as `twin`. A drag, Copy and Cut of such an item
  now carry its exact path (`\\?\...`); the shell's context menu, Properties, opening by association, the external viewer and
  editor, Files > E-mail, the external archivers, Command Shell and a command typed in the panel of such a folder have no safe exact
  form of the name and are refused with a message. Panel and Find window.
- **An SFTP upload reads, and a move deletes, the selected file**, not the one beside it; a shortcut `go.lnk` in a folder `dir.` is
  read from that folder.
- **What the user agreed to delete permanently is deleted by the program** (`src/saldelscript.cpp` builds the worker's script), no
  longer by the shell that had just refused it. A folder the shell cannot recycle because of a name inside it is set aside and
  offered like the others, without the shell's "Item not found". A folder replaced by a link while a question is open is not entered.
- **Copy, move and the permanent delete work on files named `dot.` and `gap `** under their own names, after a check that the drive
  keeps such names apart. A new name with such an ending is still never written.
- Texts: 14154 changed, 14173 new, in all eight languages. The manual's page on deleting says what cannot go to the Recycle Bin.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Files whose name ends with a dot or a space: the wrong file in Windows actions, no copy and no delete** (feature 542): Properties
  or the context menu of `twin.` worked with the file `twin` beside it, dragging it did nothing, moving it to an SFTP server sent and
  deleted `twin`, and copying, moving or permanently deleting it ended with an error. Now dragging, copying, moving, uploading and
  deleting work with exactly the selected file, and a command that Windows or another program would run on another file (Properties,
  opening, e-mail, external archivers, Command Shell) is refused with a message. Items the Recycle Bin cannot take are really deleted
  after you agree to delete them permanently, and a folder with such names inside is offered the same way. Limit: Explorer and other
  programs may not accept such a file when it is dropped or pasted.

## Measurements

Probe `probe/exact542_sbx.ps1` in Windows Sandbox, the Release build of 89de79c0c against this feature; the table with every row is in
`fix-log.md`, *Measured after*. In short, before -> after:

- Properties, menu, open, edit, e-mail, Command Shell, archivers of `twin.` / an item in `dir.`: act on `twin` / `dir` -> refused with the message;
- mouse drag of `twin.` to the other panel: nothing -> `twin.` copied with its own text;
- `twin.` moved to an SFTP server: `twin` sent and deleted -> `twin.` sent and deleted, `twin` stays;
- deletes of folders holding `dot.`, of mixed selections, in the panel and the Find window: "Item not found", nothing deleted -> asked, deleted;
- copy, move, permanent delete of `dot.` and `gap `: error 123 -> done.

## Checks

- Encoding guard `TOTAL: 0 finding(s)`; `build.cmd full` and `build.cmd full release` succeeded (after review 4's fix `build.cmd` and the Release program); `saltests` 777,193 checks, 0 failed.
- `translate.slt --verify`: byte-exact for every file.
- Regression suite (cp1250, long paths on): browse, copy, move, delete PASS 28, FAIL 0; after review 2 copy, move, delete, pack, unpack
  PASS 19, FAIL 0 (reviews 3 and 4 changed only `src/saldelscript.cpp`: every B row of the probe again, page heap); no known failure left in these groups (`copy_unicode`, `delete_perm_unicode`, `delete_unicode`, `delete_long` were).

## Reviews

A second opinion of `codex` (12 findings, 9 taken) and five independent reviews; details in `fix-log.md`, *Review*.

1. One MUST: Files > E-mail sent the plain path - fixed.
2. Two MUST: SFTP uploads and external archivers; a folder replaced by a junction during a question - fixed.
3. Three MUST: the same after the answer No or Esc - fixed; PictView and the Git Client, older and outside the item - Inbox.
4. No MUST: a folder already walked and then replaced by a junction, an item listed twice in the Find window - fixed; the same gap while
   the worker runs, older and shared by every permanent delete - Inbox.
5. No MUST, no SHOULD; three notes, recorded.

## Maintainer decisions

One feature, not split: followed. The stop limits of ten: a decision about the procedure, marked so in the spec; no limit was reached.

## Owed to a person

One check added to `manual-checks-owed-before-the-next-release`: a real drag and a paste of `twin.` into Explorer, the message in the
other languages, a move to a real SFTP server. The CHANGELOG entry above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `OpenFolderAndFocusItem`, the panel folder's context menu and a paste into a folder named with a trailing dot did nothing without a
  word; they show the message now.
- The Find window joined `D` and `d` of a case-sensitive folder into one common path, and all Find windows shared one name buffer.

## New Inbox items

- `email-files-subject-heap-overrun` (severity 6)
- `pictview-delete-and-copy-to-act-on-another-file` (severity 7)
- `git-client-discard-of-an-untracked-file-whose-name-ends-with` (severity 7)
- `find-window-deleting-a-folder-with-items-inside-it-shows-an` (severity 3)
- `permanent-delete-through-a-folder-replaced-by-a-link` (severity 4)
