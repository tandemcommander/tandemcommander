# Closing report - 565-tree-not-supported-note

Backlog item: alt-1-says-nothing-where-the-tree-view-is-not-supported - Alt+1 says nothing where the Tree view is not supported
Outcome: closed

## What changed

- **Message** (`ChooseViewTemplate()`, `src/fileswn2.cpp`; called by `fileswn0.cpp`, `editwnd.cpp`, `mainwnd3.cpp`): the user's own choice of *Tree* in a panel that is not on a disk is answered by a message box.
- **Note** (`TreeGoneNote`, `src/fileswnt.cpp`, `fileswnd.h`, `fileswn2.cpp`, `fileswn3.cpp`, `fileswnb.cpp`, `mainwnd1.cpp`): a panel that shows a tree and goes to an archive or a plug-in's file system says so in its
  information line until the focus moves, items are selected, quick search starts, another view is chosen or the place changes.
- **Texts**: `IDS_TREE_NOTSUPPORTED`, `IDS_TREE_NOTSUPPORTED_NOTE`, 11 languages, pins `_feature_565`.
- **Registry plug-in, found on the way** (`src/plugins/regedt/fs2.cpp`, `chmon.cpp`, `chmon.h`): see *Findings fixed on the way*.
- `CHANGELOG.md`: two entries. `README.md` and `PRIVACY.md`: no change needed. `specs/454-panel-tree-view/spec.md`: one sentence.

All four maintainer decisions are followed.

## Measurements (before / after, commands)

| `probe/notree565_probe.ps1`, portable Debug build, hidden desktop | before | after |
|---|---|---|
| all rows | 29 PASS, 24 FAIL | 53 PASS, 0 FAIL |
| the same in Czech (before the last 3 rows were added) | - | 50 PASS, 0 FAIL |
| processor time after one refresh of `HKEY_CURRENT_USER` | 0.6 to 2.3 s | 0.02 to 0.05 s |
| the same for `HKEY_CURRENT_CONFIG` | 1.89 s | 0.02 s |

## Checks (encoding guard, build, saltests, probes - with numbers)

- Encoding guard TOTAL: 0; `build.cmd full` and `build.cmd full portable` (Debug): BUILD SUCCEEDED; `saltests` 794598 checks, 0 failed; `test_translate_fit.py` 46 tests OK; `translate.slt --verify` 312 files byte-exact.
- `src/common/` and `src/vcxproj/` are not changed. Not made: a Release build.

## Reviews (findings and what was done)

Two rounds by independent reviewers, no MUST in either. Round 1: three SHOULD (severity 2-3) about the end of the note, all corrected. Round 2: two SHOULD of severity 2; the one this feature had made is corrected,
the other is an Inbox item. Tables in `fix-log.md`.

## Owed to a person (the lines added to the release checklist)

One line in `manual-checks-owed-before-the-next-release`: the message and the note on a phone, FTP or SFTP, with the focus in the command line.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- One refresh of a root key in the Registry plug-in started up to hundreds of refreshes: opening a root by an empty name renews the handle of the whole process and signals the change monitor that waits on it. A root is
  read by its predefined handle now.

## Limits

- Of two items with the same name (a phone may have them) a move from one to the other does not end the note; the next move does.
- Not driven: a real phone, SFTP, a real keyboard; the command line with the focus on FTP.

## New Inbox items (slug - title)

- `the-tree-view-note-after-a-change-of-tabs-in-an-empty-place` - The note about the Tree view can stay on the wrong side of a change of tabs in a place without items (severity 2)
