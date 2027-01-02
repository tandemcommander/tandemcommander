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
