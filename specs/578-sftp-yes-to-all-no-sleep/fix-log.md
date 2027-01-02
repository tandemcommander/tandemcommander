# Fix log - 578-sftp-yes-to-all-no-sleep

Backlog item `sftp-yes-to-all-and-no-automatic-sleep-during-a-transfer`. Decisions and their reasons: `spec.md`, `research.md`.

## Measured before the change (7885edb1b)

- `ovAll` existed in `operats.cpp`, but nothing ever set it; no call of `SetThreadExecutionState`, `PowerCreateRequest` or `PowerSetRequest` in `src` outside `common/dep`.
- `probe/sftp578_probe.ps1` with the program before: 26 of its 29 rows fail; the three `KEEP-*` rows pass (nothing of them may change). A copy of 7 existing files asked 7 times, an upload of 6 asked 6 times.

## What was done

| Part | Where |
|---|---|
| The question: *Yes / All / Skip / Skip All / Cancel*, names, sizes and dates of both files, *Skip* is the default | `dialogs.cpp` `ShowOverwriteDialog`, `lang.rc2` 590 and 591 |
| What an answer holds for | `sftputils.h` `CSftpOverwriteAnswers` |
| Both places that ask; *Cancel* stops the transfer, as in every other message since 575; the question about continuing comes only while nothing was answered for all | `operats.cpp` `MayOverwrite`, `AskLocalTarget`, `ConfirmOverwriteRemote` |
| No sleep while the worker works; not while a question waits | `transfer.cpp` `KeepAwake`, `ThreadBody`, `Ask` |

## Findings fixed on the way (severity 5 or less)

- `ShowBox` read the stack of the worker after its box, although the worker has ended when the file system was closed by force under it. Now everything is read before the box.
- Two files whose names differ only in the form of an accented letter (one character, or the letter and its accent) are one file for some servers (macOS). `CRemoteWritten` did not know it; until now only the question stood in
  front of the loss, and *All* would have answered it: a move left one file of two. `SftpNameKeyAlloc`, row `ALL-TWO-FORMS`.

## The consultants about the finished diff

One question to each, `git status` the same before and after.

| Point | By | Result |
|---|---|---|
| *All* for ordinary files, then *Skip All* at a read-only one: the ordinary ones were still replaced | codex | changed: *Skip All* is the last word; a skipped file can be copied again, a replaced one cannot be brought back |
| A link on the server to a read-only file was covered by *All* | both | true; the file behind the link is asked about now (`StatEx` that follows), and what the server does not tell is not "ordinary". Row `ALL-LINK-THERE` |
| Two forms of one accented letter | codex | true, see above |
| The names were left empty when memory is low, *Yes* and *All* worked | codex | changed: no question, the file is not replaced |
| A letter typed for the panel in the first half second could press *All* | agy | changed: keys and clicks from before the first window are dropped (`DropInput`, until now only for the transfer window) |
| The tooltip with the whole path never came: a static control gets the mouse only with `SS_NOTIFY` | agy | true; row `LOOK-*` asks the control |
| A read-only local file was not called so in the question | agy | the word is there now; it is still refused after the question, as before |
| *All* given at a read-only file covers the other read-only ones | agy | intended (spec, *Clarifications*): the user answered a window that says "read-only" |
| A file exchanged by somebody while the question stands | codex | as before; not part of this item |

A trap: the plug-in is compiled with `/J` (`char` has no sign), the harness was not. The first version of `SftpNameKeyAlloc` looked for the first byte outside ASCII with `*s > 0`: the harness passed, the program did
nothing. Row `ALL-TWO-FORMS` showed it. The harness is compiled with `/J` now.

## Translations

- New: dialogs 590 and 591, `IDS_OVER_READONLY` (175). Removed: `IDS_ASK_OVERWRITELOCAL`, `IDS_ASK_OVERWRITEREMOTE`. Changed English of an old id: none.
- Dry run: 18 gaps a language. The quota of DeepL ended (HTTP 456) after Czech and German. Nothing works around the quota: every new text is one a person or an earlier merge has already written - the caption, the labels and the
  buttons are those of the program's own question (`salamand`, dialog `IDD_OVERWRITE`), the note is the last sentence of the former `IDS_ASK_OVERWRITEREMOTE`, "read-only" is the word of `IDS_WHY_LOCALREADONLY` - and is pinned in
  `ui-overrides.json` (`_feature_578`); *Cancel* is the module's own. So the merge ran with `specs/534-managed-update-defaults/probe/merge_without_deepl.py` (the project's merge without the network) for all eleven languages.
- Validation failures 0, doubled access keys 0, nothing that does not fit; 147 controls laid out again (all languages, the usual output); `slt --verify`: byte-exact. Read back in all eleven languages.

## The Spec Kit flow

`specify` and `analyze` ran as skills; the questions of `clarify` were answered in the spec by stop-rules section 1, and plan, research, quickstart and tasks were written by hand in the form of their templates. `analyze`: all nine
requirements have a task, nothing CRITICAL or HIGH, one LOW (a word of the plan), corrected.

## Checks on the last code

Repeated after review 1, except `build.cmd full` and `saltests`: it changed neither texts nor `src/common`; `build.cmd` and `build.cmd portable` passed.

| Check | Result |
|---|---|
| `src\plugins\sftp\test\build_and_run.cmd` | 328 passed, 0 failed |
| `build.cmd full`, `build.cmd portable` | BUILD SUCCEEDED |
| `saltests.exe` | 801,893 checks, 0 failed (`src/common` and `src/vcxproj` unchanged, so `translator.vcxproj` was not needed) |
| `tools/test_translate_fit.py` | 48 tests, OK |
| `tools/check_encoding.py --strict` | TOTAL: 0 finding(s) |
| `probe/sftp578_probe.ps1` | 34 rows, 0 failed: a copy of 7 existing files asks once (7 times before), an upload of 6 once (6 before) |
| `sftp574_probe.ps1` (the window of a transfer; Docker) | 20 rows, 0 failed, nothing changed in it: its rows press *Skip* by its number, 7, which the new window keeps |
| `sftp575_probe.ps1`, `sftp576_probe.ps1`, `sftp577_probe.ps1` | 35, 9 and 6 rows, 0 failed. (`STREAMS-YES` and `STREAMS-NO` of 575 make their names while they run, were missing in the first list of groups and ran after it.) Two patterns of 575 know the new window; its server takes two forms of an accented letter for one name when it folds the case |

How to repeat the probes: `quickstart.md`. Two probes at once need two copies of the program and two ports.

## Not driven

- A real sleep: the computer of the maintainer is never put to sleep. What the program asks and what Windows answers (never a refusal) is recorded.
- The file system closed by force under the open question, and low memory in the window: read in the code only. The first cannot be reached while the plug-in is on the stack (574, 575).
- The tooltip and a letter typed before the question: no real mouse or keyboard on the hidden desktop. The row `LOOK-*` shows that the names take the mouse.

## Review

**Review 1** (independent agent, refute-first; harness, all 31 rows, ten rows with the program before, two rows of its own): 1 MUST, 2 SHOULD, 3 NOTE.

| Finding | Severity | What was done |
|---|---|---|
| MUST: *All* at a link that leads nowhere counted as *All* for the read-only files of the server, and its window does not say "read-only": a later read-only file was replaced without a question | 4 | a file the server tells nothing about is a kind of its own (`CSftpTargetKind`); harness, row `ALL-LINK-NOWHERE` |
| SHOULD: the question came after *Cancel*, or on a lost connection, when the server did not answer about the file behind a link | 3 | both are looked at after that request; rows `LINK-STOPPED`, `LINK-LOST` |
| SHOULD: the table of texts did not know "read-only" in the window of a download | 2 | corrected |
| NOTE: a comment stood at the wrong function; a question that cannot be shown was only a line of the log | 1, 2 | both corrected |
| NOTE: *View* (F3) downloads without the request to stay awake | 1 | not part of the item (copy and move), nothing changed |

Changed with it: *All* given at a read-only file first covers the ordinary ones as well ("after *all* no existing file of the same operation is asked about again").

**Review 2** (independent agent; harness, 11 rows, the program before, nine rows of its own, all texts in eleven languages): no MUST, no SHOULD, 4 NOTE of severity 1-2. All findings of review 1 confirmed as corrected. Two of the notes
and the missing probe row are the Inbox item `sftp-small-leftovers-of-the-second-review-of-578`; the fourth (what *All* covers in a window that says "read-only") is told in the closing report.
