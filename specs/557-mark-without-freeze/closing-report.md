# Closing report - 557-mark-without-freeze

Backlog item: window-freezes-while-unpacked-files-get-the-mark - The window freezes while files from an external unpacker get the mark
Outcome: closed

The work of the stopped run 556 (branch `556-mark-without-freeze`, tip 530d89294) was carried over, reviewed four times more and finished.

## What changed

- `src/arcmark.*`, `src/pack1.cpp`, `src/pack3.cpp`, `src/packers.cpp`, `src/pack.h`: a worker thread watches and marks; the wait window answers and has Cancel; one message with the number of files without the mark.
- `src/salamdr1.cpp`: the end of the program waits for the removal of the temporary folder as long as it goes on.
- `src/common/salzonework.h`, `salzonerun.h`, `salcmdpaths.h` (new), `salzonewatch.h`, `salzonemark.h`: the rules, tested by `src/saltests/mark557_tests.inc`.
- Four texts (ids 11075 to 11078) in 11 languages, `CHANGELOG.md`, `PRIVACY.md`.

## Measurements (before / after, commands)

`fix-log.md`, *Measured before the change* and *Measured after*. 8,000 files: the longest time without an answer 11.5 s -> 36 ms local, 64.4 s -> 42 ms on a network folder. The marking alone on a network folder
22.3 s -> 10.9 s. `probe/result_before.txt`, `probe/result_after.txt`.

## Checks

Encoding guard TOTAL: 0; `build.cmd full` Debug and Release succeeded; `saltests` 793,561 checks, 0 failed; `translator.vcxproj` (Release, Win32) from scratch succeeded; `mark557_probe.ps1` 35 rows, 0 FAIL;
Windows Sandbox (ReFS, exFAT) 23 PASS, 0 FAIL, FIXEDNET not driven there; older probes: 554 (163 rows), 524, 204, 176, 153, 113, 093, 479 and 492 without a FAIL.

## Reviews (findings and what was done)

Run 556: ten, all rejected, repaired. Run 557: 1 rejected (2 MUST), 2 rejected (4 MUST), 3 rejected (1 MUST), 4 accepted (0 MUST, severity 1 and 2 only). All in `fix-log.md`.

## What stays open

The list *What stays open, as the item asks to state it* in `fix-log.md`; the parts a user meets are in `CHANGELOG.md`. The main ones: a folder only a script knows; moves to another disk or into the system's folders;
on ReFS and servers a file moved to another folder under another name in one step.

## Owed to a person

Nothing to check. Folders of the stopped run 556 on D: (`D:\tc556t`, `D:\tc556rev2` to `D:\tc556rev10`) can be deleted; this run did not make them and left them.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

`fix-log.md`, *Findings fixed on the way* and the tables of the reviews.

## New Inbox items

None.
