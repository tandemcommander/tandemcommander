# Fix log - 514 Disk Map's block table

Backlog item `disk-map-writes-past-its-block-table-on-a-huge-folder`. HEAD0 `add99271`.

## Measurement before (add99271)

`probe/diskmap_nomem_harness.cpp` compiles the plug-in's own scan, tree map and block store without the
program (`build_harness.cmd <repository root> <output folder>`).

| Run | Result |
|---|---|
| `fill 1000000` (equal files of one folder, laid out) | 46 blocks, heap intact |
| `fill 6000000` | the process ends with `0xC0000374` (heap corruption): the 257th block is written behind `_blocks[256]` |
| `all` - every allocation of a scan (55) and of a layout (3) fails once | 50 of 58 end the process or leave a defect; 8 show a map that lacks something without a word; 0 clean |
| the same with a stand-in for the core's out-of-memory handler | 24 crashes, 34 other defects |

The store is filled by the layout of the map (after the scan and at every resize and zoom), not by the
scan itself (research R1).

## What was done

1. **The store** (`Utils.CRegionAllocator.h`): Open Salamander's `a201fa3` taken over (a vector of blocks,
   `std::bad_alloc`), copyright line kept. Test `TestDiskMapBlocks514` (`src/saltests/diskmap514_tests.inc`),
   on the old store: `661849 checks, 1 failed` (the guard behind the store).
2. **Every caller**: the layout and the scan each have one catch (`CDiskMap::PrepareView`,
   `CZRoot::PopulateThreadProc`); names, arrays, log lines and converted paths throw; the search handle and
   the new item are released by guards.
3. **The message** in the window instead of a map, in the place of "File search cancelled...".
4. **The core's box is not opened inside the scan and the layout** (`Utils.CNoMemoryScope.h`) - found by the
   GUI probe, see below.
5. **The stack of the two threads is allocated when they start** (`DISKMAP_STACK_COMMIT`) - found by the
   GUI probe, see below.

## What only the GUI probe showed (first runs FAIL)

`probe/diskmap514_probe.py` puts a memory limit (job object) on a portable copy. Its first version started
the limit after the map window had opened on System32; the scan was often over by then, so the result
depended on chance (it "passed" with a debugger attached). It now opens an empty folder, moves 30,000 files
with long names into it, sets the limit and presses Ctrl+R. With that the first version of the fix, clean
in the harness, **ended the program**:

- cdb: `CZDirectory::PopulateDir` → `new` → `C__AllocHandlerInit::AltapNewHandler` (core,
  `src/common/allochan.cpp`) → `MessageBox` → stack overflow. The core's handler serves the whole
  process, plug-ins included: no `new` or `malloc` simply fails, the box "Insufficient memory... Abort / Retry /
  Ignore" opens first. In the layout it would open inside `WM_SIZE` over a half-built map (feature 143).
  Now a handler of the plug-in refuses at once for a thread inside a `CNoMemoryScope` and passes every other request on to
  the core's. Harness with a stand-in for the core's handler: the box opened for 59 of 59 failures without the
  scope, 0 of 59 with it; `box` checks that requests outside a scope still reach it.
- cdb, next run: `CZFile::CZFile` → `throw std::bad_alloc` → stack overflow while unwinding: with no memory
  left the stack cannot grow either. Both threads now get 1.5 MB at once. Harness `deep` (363
  nested folders): 606 KB used (an /O1 build; a level of the scan takes about 2.5 KB with /O2, 390 levels at most
  = about 1 MB), the stack grew by 0 KB; before by 600 KB.

## After

| Check | Result |
|---|---|
| `fill 6000000` / `fill 1000000` | 275 blocks / 46 blocks, heap intact |
| `all` | scan 55 of 55, layout 4 of 4 clean refusals; 0 crashes, 0 other defects, 0 leaks, the next scan works |
| `box`, `cancel`, `deep` | as expected, exit 0 |
| layout of 1 M files, 5 runs | before 92 / 91 / 109 / 95 / 94 ms, after 92 / 89 / 96 / 98 / 95 ms |
| GUI probe `after` | see *Final checks* |
| `compare.py` (maps before / after) | identical in 3 pictures; the Debug build's line of painting times left out |

## Translations

One new text (`IDS_DISKMAP_NOMEMORY_TITLE` = 47, a free slot of the bundle). Dry run: 1 gap per language (8).
Merge: 288 characters sent, 0 validation failures, 0 controls widened (no dialog changed); `slt --verify`
byte-exact for 306 files. Read back; pinned in `translations/ui-overrides.json` (cs, sk, de, fr, ro) by the
English text - ids of `DiskMap.rh2` are not resolved by name there.

## Findings fixed on the way (severity 5 or less)

- `ZoomIn()` without a selected area dereferenced NULL (the mouse's "forward" button over an empty map).
- The log counted a line it had not stored.
- "File search cancelled" was shown when the picture of the map could not be allocated.
- A scan cancelled before its thread ran was never deleted (Ctrl+R, Esc at once): 200 such scans leaked
  1,000 blocks, now 0 (harness `cancel`; first seen as "Detected memory leaks!" at the program's end).
- The map was laid out but its copy for the screen (`CreateDIBSection`) could not be allocated: the window
  stayed black without a word, also after repaints (review 1). Now the message, and the next paint tries again.
- `GetDiskSize` passed the UTF-8 path to `GetDiskFreeSpaceA` when the path could not be converted (review 1).
- A new scan kept the blocks of the previous map through the scan (review 1); they are released now.
- A scan thread that could not be started left the window "scanning" for ever; it shows the message now
  (by reading; not driven).

## Limits

- Texts, icons and tooltips the window itself builds, and the start of a scan, ask the core's box as before.
- `FindFirstFile` that fails with "not enough memory" stays a logged error of that folder: network servers
  return the same code for their own reasons.
- With the memory used up, GDI itself may fail to draw the message's text: in 1 of 4 Release runs the window
  repainted under the limit stayed black (the first picture had shown the message, the next paint without the
  limit the map). The probe's `screen` row requires the text only in its first picture.
- The limit of a job object stands for a computer out of memory; a computer really out of memory was not tried.

## Final checks

| Check | Result |
|---|---|
| `python tools/check_encoding.py --strict` | `TOTAL: 0 finding(s)` |
| `build.cmd full`, `build.cmd full portable` | BUILD SUCCEEDED |
| `saltests` | 661858 checks, 0 failed |
| GUI probe `after` (3 MB left) | 15 rows PASS (`probe/result_after.txt`) |
| GUI probe `release` (Release portable build) | 15 rows PASS (`probe/result_release.txt`); two more runs of the map part PASS |
| GUI probe, scan part with 1 MB and 5 MB left | 7 rows PASS each |
| GUI probe `before` (plug-in of HEAD0) | `layout`, `screen`, `screen-again` FAIL (a black window without a word), `scan` FAIL: the program ends with `0xC000012D` and a crash report |
| GUI probe, plug-in of commit 82dc6d26 (before review 1) | `layout`, `screen`, `screen-again` FAIL |
| `compare.py` | 3 pictures identical |

NOT DRIVEN: real keyboard and mouse (messages only); a computer really out of memory.

## Review

### Round 1 (independent agent, refute-first)

No MUST. Re-ran the harness (old code: `fill 6000000` heap corruption, `cancel` 1,000 leaked blocks, `deep`
access violation; new: all clean) and measured the Release frame of the scan (2.4 KB).

- SHOULD: the copy for the screen could fail after a successful layout (the picture buffer is kept at its
  largest size) - a black window without the message, and the probe's `layout` row passed on any black
  window. Fixed: `CZBitmap::HasBitmap`, `RenderView` / `Paint` show the message; the probe counts the text
  pixels of the message, takes the picture while the limit is set, and has the new rows `screen` /
  `screen-again`. Negative control: the plug-in of 82dc6d26 and of HEAD0 FAIL them; the original `layout` row
  had passed on that black window.
- NOTE 1 (a personal path in `result_release.txt`): the result files are written with `%TEMP%`.
- NOTE 2 (`GetDiskFreeSpaceA` with a UTF-8 path): fixed.
- NOTE 3 (the old blocks kept during a rescan): fixed in `PopulateAsync`.
- NOTE 4 (a handler installed after the plug-in's and then left pointing into it): no such module in the
  tree; accepted, comment in `Utils.CNoMemoryScope.h`.
- NOTE 5 (closing records): written at closing.

The optional outside helper (agy) gave no answer within its time; nothing from it.

### Round 2 (independent agent, refute-first)

No MUST; all round-1 findings checked as handled; re-measured: `fill`, `all`, `cancel`, `box`, the store test
on the old header (1 failed) and new (0), the GUI probe on the Release tree 15 of 15 PASS.

- SHOULD: no automated check tells "Not enough memory..." from "File search cancelled..." (the product shows the
  right one - checked in the pictures).
- NOTE 1: the handler on the stack while the plug-in unloads (contrived).
- NOTE 2: `GetDiskSize` goes on with 512-byte clusters when the path conversion fails for lack of memory.

All severity <= 3: recorded as the Inbox item `disk-map-out-of-memory-tests-cannot-tell-its-message-from` and the
run closes (the maintainer's rule for a round with only severity 1-3 findings).
