# Closing report - 518-path-length-recycle-bin

Backlog item: one-path-length-rule-and-the-recycle-bin-limit - One path-length rule, and the Recycle Bin limit
(merged with `recycle-bin-delete-that-ends-half-done-is-not-reported`, rejected by the maintainer as merged)

Outcome: closed

## What changed

- Every delete to the Recycle Bin (panel F8 / Delete, the worker's "Use Recycle Bin for masks", the
  Find window's Delete) goes through `CShellDelete` (`src/salshdelete.h/.cpp`). It uses
  `IFileOperation` with a per-item sink. `PreDeleteItem` vetoes an item the system would not recycle.
  - The veto stops before anything is touched, so nothing is destroyed without the user's Yes.
  - What is set aside is named in one question: "delete permanently, cannot be restored", default No.
  - A report afterwards lists what is still there, with the reason.
- The operation runs in the system's own surrogate (`dllhost.exe`, not long-path aware), as deep as
  File Explorer goes. The program's own process is the fallback.
  - Measured limit out of process: 259 UTF-16 units of the path's short (8.3) form, or of the path
    itself, whichever is shorter.
  - Measured limit in process: 259 units of the path.
- Lengths are counted in UTF-16 units, as Windows counts them (`src/common/salpathfits.h`,
  `SalPathFitsU8`).
  - The 259-**byte** refusals of the panel and the worker are gone: a Cyrillic folder of 184 units is no
    longer "too long".
  - A path is never cut.
- Batching, so that refused items do not cost an operation each:
  - Items of classic length go together; each longer item goes alone, shortest first.
  - Drives that take nothing are set aside up front: network, removable, SUBST, and a volume that
    refused a classic-length item. A volume is learnt only from a path of classic length, never through
    a link.
  - Size and depth limits are learnt per volume.
- The program asks its own "move to the Recycle Bin?" question when Windows' delete confirmation is on.
- Shell copy-engine errors are shown with their Win32 text (`SalShDelErrorCode`).
- `CLAUDE.md` standing rule (FR-009): lengths in UTF-16 units against the target's limit; Recycle Bin
  deletes go through `CShellDelete`.

## CHANGELOG entry (no `[Unreleased]` section in the tree - for the maintainer to add)

- **Deleting to the Recycle Bin could destroy files permanently without a word** (feature 518). This
  happened when a folder held a path too long for the Recycle Bin. Once one item was destroyed, the
  short items after it in the same delete went too (panel, masks mode and the Find window). Now:
  - nothing the Recycle Bin cannot take is destroyed without a question. Such items are set aside and
    named in one question: "delete permanently?", default No;
  - a report lists what was not deleted, and why;
  - the delete goes as deep as File Explorer's;
  - path lengths are counted as Windows counts them, so names in Cyrillic, Greek or Chinese are no
    longer refused as "too long" while still within Windows' limit;
  - when Windows' "Display delete confirmation dialog" is on, the program asks its own "move to the
    Recycle Bin?" question.

  Limits: the system's own progress and "file in use" windows still appear.

## Measurements (before / after, commands)

- **Before, at HEAD0 1ff0b90a6**, measured with the scratch drivers `probe/rbmeasure.cpp` and
  `probe/rbm2.cpp`:
  - a file of 260-265 units in a long-path-aware process was deleted permanently;
  - a folder holding a deep file was deleted permanently, and so were the short items after it;
  - `SHFileOperationW` reported success in every case.
- **Probe** `probe/rb518_probe.ps1` on the hidden desktop (`tools/run_on_hidden_desktop.ps1`):
  - build of `main` at HEAD0: PASS 9, FAIL 7 (`probe/result_before.txt`);
  - HEAD: PASS 40, FAIL 0, NOT DRIVEN 0 - 20 rows, RUN and END each (`probe/result_after.txt`,
    2026-12-21 09:35).
- **Negative controls** (the fix-log for each review):
  - the HEAD0 build fails 7 rows;
  - the 37e93c966 build fails LONGOK and MASKS-LOCKED;
  - a clean build of 70e215649 fails NOSHORT.
- **Surrogate measurements:** `probe/oop_measure.cpp`, `probe/oop_desktop.cpp`, `probe/oop_bisect.ps1`,
  `probe/oop_sweep.ps1`.
  - Short form 253 units: recycled. 262 units: refused.
  - 200-letter folders at 3,000 units (short form 181): recycled.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL: 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED. `.\build.cmd full` (after the translations): BUILD SUCCEEDED.
- saltests: 662,100 checks, 0 failed (`TestPathFits518`, `TestShellDelete518`).
- Translations: five new strings in module `salamand`, eight languages.
  - Merged with DeepL: 3,296 characters.
  - Pins in `ui-overrides.json` (`_feature_518`).
  - `slt --verify` byte-exact.
- Probe: PASS 40 / FAIL 0. Every run checked that the registry was restored identical (SHA-256), that
  no fixture and no Recycle Bin entry of a fixture was left, and that no instance of the maintainer
  ran.

## Reviews (findings and what was done)

Ten independent refute-first reviews, plus read-only second opinions (codex, agy). Details are in
`fix-log.md`, section *Review*.

1. **MUST:** one shell operation (~2 s) per refused item. Fixed: batching, and drives that take nothing
   set aside up front.
2. **MUST:** a SUBST drive reports as a fixed disk but takes nothing. Fixed.
   **SHOULD:** a skipped file in use stopped the run. Fixed.
3. **MUST:** a batch mixing volumes - one refused item set the others aside. Fixed: per-volume keys.
4. **MUST:** the drive-type precheck followed reparse points of the item. Fixed.
5. **MUST:** a path through a link was keyed to the volume of the path. Fixed: no volume key through a
   link.
6. **MUST (speed):** a size limit per volume; no size condition on a SUBST drive. Fixed.
7. **MUST (speed):** a depth limit per volume. Fixed.
8. **MUST:** run the operation in the system surrogate, as deep as Explorer. Fixed.
   **SHOULD:** set-asides of a stopped run are reported FAILED. Fixed.
   **SHOULD:** `FOF_NOERRORUI` in silent mode. Fixed.
9. **MUST:** the limit is the short (8.3) form, not "30 separators"; the volume rule had set a whole
   drive without short names aside. Fixed, with the new probe row NOSHORT.
   **SHOULD:** a fallback measure. Fixed: `LeaveSurrogate`.
10. No MUST. **SHOULD** severity 3 (speed), **NOTE** severity 2 and **NOTE** severity 1: to Inbox (the
    maintainer's rule: a round with only severity 1-3 findings closes the run).

## Owed to a person (the lines added to the release checklist)

Four lines of `manual-checks-owed-before-the-next-release`:

1. The program's own Recycle Bin confirmation, with Windows' delete confirmation turned on.
2. Find window Shift+Delete.
3. A drive set to "Don't move files to the Recycle Bin".
4. The system's Recycle Bin windows (from `dllhost.exe`) in front of the program.

Also for the maintainer:

- Add the CHANGELOG entry above.
- Six old entries of the C: Recycle Bin have a `$I` file but no `$R` file (dated 2024-08-03,
  2026-05-18 x4, 2026-07-20). It cannot be told whether they were like that before. This was found
  after a reviewer recycled a 4 TB sparse file into the bin and removed it again.
- DeepL quota left: 5,477 of 500,000 characters.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- (severity 2) Copy-engine codes were shown as "System error 80270027, text description is not
  available". Fixed: `SalShDelErrorCode` maps them to their Win32 error (saltests).
- (severity 3) The probe's `Serve2` took the worker's progress window for a question and cancelled it.
  Fixed: a dialog with the Pause button is left alone.

## New Inbox items (slug - title)

- `recycle-bin-delete-reads-the-short-form-of-every-item-before` - Recycle Bin delete reads the short
  form of every item before it starts
- `recycle-bin-probe-of-518-runs-while-a-file-operation` - Recycle Bin probe of 518 runs while a file
  operation surrogate already runs
