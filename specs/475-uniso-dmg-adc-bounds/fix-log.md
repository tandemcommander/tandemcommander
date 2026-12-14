# Fix log - 475-uniso-dmg-adc-bounds

Backlog item `iso-plug-in-a-crafted-dmg-writes-past-the-adc-decoder-buffer` (severity 8, source
`analysis:2026_12_13`). No maintainer decisions.

## Measurement before (main 9639564f, Debug x64)

`.\build.cmd` (incremental, BUILD SUCCEEDED). Probe `probe/dmg475_probe.ps1` with images written from
scratch by `probe/img475.py` (an inner plain ISO 9660 image with TOP.TXT and BIG.TXT - 23,287 bytes of
repetitive text - stored in DMG chunks of 16 sectors; the property list and the `koly` footer where
`dmg.cpp` reads them). Each row unpacks the whole image (Alt+F9, "Delete archive after unpacking"):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log ...\run_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File ...\dmg475_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label before -OutFile ...\result_before.txt -Lib specs\098-long-path-overruns\probe\fix_probe_lib.ps1"
```

Result `probe/result_before_debug.txt`: PASS 19 / FAIL 15 (17 rows, END + RUN each).

| Row | main |
|---|---|
| V-ADC, V-ZLIB, V-BZIP2, V-RAW | unpacked whole, correct content, no window (the generator's ADC encoder is right) |
| V-ADCPAD (valid ADC + one trailing input byte per chunk) | Debug CRT "HEAP CORRUPTION DETECTED ... after Normal block ... Memory allocated at dmg.cpp(317)" - the 2-byte token `00` writes 3 bytes past the block |
| A-OVER (the item's ten literal runs of 128 into 512) | HEAP CORRUPTION, dmg.cpp(317) |
| A-REF (back references past the block) | HEAP CORRUPTION, dmg.cpp(317) |
| A-BACK (offset 4096 before the block start) | silent; heap memory decoded into sector 0; image unpacked and deleted |
| A-TRUNC (literal of 128 with 10 input bytes) | silent (reads past the input buffer); image deleted |
| A-SHORT (256 of 512 bytes produced) | silent (rest of the block uninitialised heap); image deleted |
| A-TRUNC3 (input ends inside a 3-byte token) | silent; image deleted |
| P-UNDER (size field = offset - 1: size SIZE_MAX, `malloc(0)`, `ReadFile(0xFFFFFFFF)`) | the property-list box - the kernel refused the 4 GiB read; no heap write measured (the item's open question answered) |
| P-PAST (plist offset past the footer, size 0: footer - offset underflows) | the core's "Insufficient memory" Abort/Retry/Ignore box, then "Insufficient memory." |
| P-NODATA (no `<data>`) | no message at all; the image not opened |
| B-HUGE (zlib block of 2^31 sectors) | 49 windows: the memory box again and again, then "Unknown file format" |
| B-INPAST | not a test in this run: the generator put the past-the-file input on a ZERO chunk (fixed in img475.py after this run: now the first zlib chunk) |
| B-SHORTMISH (`mish` of 100 bytes) | the memory box (`realloc` with a negative count) |

Reachability: `uniso.cpp` registers `.dmg` as a panel archiver / viewer extension by default (the plug-in is
`on` in `plugins.cfg`); `CISOImage::Open` picks `CDMGFile` by the `koly` footer whatever the name;
`CBlockedFile::LoadBlock` creates `CADCBlock` on the first read of a position in the block, and the open
reads sector 0.

## Decisions (autonomous run)

See the spec's *Clarifications*: a new string `IDS_ERR_BF_ADC` (1081) for a refused ADC block; the
existing property-list message for a refused property list / block table; trailing ADC input after a
complete output refused (first ignored - see *Design change*); a damaged block marks the listing
incomplete (finding below); limits 64 MiB out / 128 MiB in for a compressed block, 2^40 sectors, 128 MiB
property list; ISZ unchanged.

## Implementation

- `src/common/saldmg.h` (new, header-only): `SalAdcDecode` (each token checked against the input left, the
  bytes produced and the output left; exactly `outSize` bytes from exactly `inSize` bytes),
  `SalDmgPlistRange`, `SalDmgMishBlockCount`, `SalDmgBlockValid` (contract `contracts/saldmg.md`).
- `dmg.cpp`: `CADCBlock` decodes with `SalAdcDecode`, refuses with the new `IDS_ERR_BF_ADC` (1081, "Unpacking
  an ADC-compressed block failed. The disk image seems corrupted."); `CDMGFile` takes the file size, checks
  the property list before `malloc`, NUL-terminates it (was `-1`), skips a short `mish`, grows the block
  list without losing it (`realloc` count + 1: never `realloc(p, 0)`), validates every entry (unknown type
  keeps its own message), refuses an image with no block (was silent); `UnBase64` stops at the string's
  NUL inside a quadruple.
- `BlockedFile.cpp`: a failed `CADCBlock` is deleted, not cached (as ZLIB / BZIP2).

### Design change during the run (trailing ADC input)

First version ignored ADC input left once the output was complete (as dmg2img). `saltests` showed the
item's own input (ten literal runs of 128 into 512 bytes) then decoded as a valid block - its first four
runs fill it. Changed to strict: input left = `SAL_ADC_OVERFLOW` (the next token would write past the
block). The probe's V-ADCPAD (valid ADC + one trailing byte; main: heap corruption) became the crafted
row A-PAD. Spec, research R2 and contract updated.

## Findings fixed on the way (severity 5 or less)

- **A damaged block outside every file deleted the image** (severity 5). The first after-run: A-OVER ..
  A-TRUNC3 (the crafted block at sector 0, read only by the format detection) showed four ADC boxes, yet
  the whole unpack succeeded and "Delete archive after unpacking" deleted the image (main, by reading: the same
  path for a ZLIB / BZIP2 block error; measured on main: the ADC rows silently). Now `CBlockedFile::LoadBlock` records a failed
  block (`HadDamagedBlock`, a new virtual of the plug-in's internal `CFile` - not the plug-in ABI) and
  `CISOImage::ListImage` marks the listing incomplete (feature 328's mark): the unpack fails, the image is
  kept, the readable files are still extracted. New probe row A-FILE (the damaged chunk inside BIG.TXT,
  read only at extraction): main extracted BIG.TXT with heap memory in it and deleted the image; now the
  read-error dialog, no file, image kept.
- **`CCopyBlock::Read` showed its read error without the position** (severity 2, found while fixing review
  1's SHOULD 1). `IDS_ERR_BF_READ` takes `%I64u`, the call passed nothing (the variadic argument read
  garbage). Now `Error(IDS_ERR_BF_READ, FALSE, pos)`; a short read (the file shrank after it was opened -
  the block table no longer allows a COPY block past the file's end) now shows the same message at the
  position where the data ended, instead of nothing.

## Measurement after (branch, Debug x64)

| Run | File | Result |
|---|---|---|
| probe after the fix (incl. A-FILE, A-PAD) | `probe/result_after_debug.txt` | 36 PASS / 0 FAIL (18 rows) |
| probe after `build.cmd full` | `probe/result_final_debug.txt` | 36 PASS / 0 FAIL |
| negative control: this build with main's `uniso.spl` (built from a worktree of main, `msbuild uniso.vcxproj`, `OPENSAL_BUILD_DIR` under `%TEMP%`) | `probe/result_negctl_main_uniso.txt` | 20 PASS / 16 FAIL - every crafted row fails except P-UNDER (kernel refusal); A-OVER, A-PAD heap corruption; A-REF the program died; A-BACK..A-TRUNC3, A-FILE silent unpacks that deleted the image; P-PAST, B-HUGE (49 windows), B-SHORTMISH memory box; P-NODATA no message; B-INPAST 9 windows ("Cannot read data ... at position 8589934592" repeated); V-rows PASS |
| regression: feature 403's probe | `probe/regress_403.txt` | 16 PASS / 0 FAIL |
| after review 1 (rows B-GAP, B-COPYPAST added) | `probe/result_review1_debug.txt` | 40 PASS / 0 FAIL (20 rows) |
| negative control of review 1: main's `uniso.spl` as above | `probe/result_negctl_review1.txt` | 22 PASS / 18 FAIL - the 16 failures above plus B-GAP and B-COPYPAST: both unpacked "successfully" and deleted the image |

Rows after the fix: valid V-ADC, V-ZLIB, V-BZIP2, V-RAW unpack whole and the image is deleted, no window.
A-OVER, A-REF, A-BACK, A-TRUNC, A-SHORT, A-TRUNC3: four "Unpacking an ADC-compressed block failed" boxes
(the format detection reads sector 0 four times - once per failed read, spec clarification), the image
kept, the files extracted. A-PAD: every ADC chunk refused, "Unknown file format", image kept. A-FILE:
three ADC boxes + the read-error dialog for sector #18 (ISO sector 24), no file, image kept. P-UNDER,
P-PAST, P-NODATA, B-HUGE, B-INPAST, B-SHORTMISH: exactly one property-list box, image kept, no memory box.

## saltests

`TestDmgAdc475` (`src/saltests/dmg475_tests.inc`, 89 checks after review 1): `saltests: 658123 checks, 0 failed` (the decoder runs inside guard zones of 4 KiB before and after the output and after the
input; every result code, each bound on both sides, the item's input, overlapping copies, the largest
offsets of both token forms, property-list range, `mish` length, block entries).

Mutants (`probe/mutants475.ps1`, each removes one bound of `saldmg.h`, rebuilds saltests, restores):
no offset bound 5 failed; no token output bound 2; no literal input bound 1; trailing input ignored 3;
mish header not required 3; no compressed output cap 2; no input range check 2 (`probe/saltests_mutants.txt`).
**Finding of the negative control**: "plist end before start" (without `sizeField < ofs`) survived with 0
failures - the wrapped difference was always above the size cap in the cases. Added the one case only the
order check refuses (`SalDmgPlistRange(~0 - 100, 1, ~0)`, the wrap = 101 bytes); rerun: 1 failed
(`probe/saltests_mutants_rerun.txt`). After restoring: 658,119 checks, 0 failed.
After review 1 (`probe/saltests_mutants_review1.txt`): no COPY output range 2 failed; no sector limit 3;
no image end limit 1 (the last two answer the review's NOTE that `SAL_DMG_MAX_SECTORS` / `SAL_DMG_MAX_IMAGE`
had no mutant). Restored: 658,123 checks, 0 failed.

## Translations (stop-rules §2.13)

- Step 0: one new entry, `IDS_ERR_BF_ADC` 1081 (string bundle of 1072-1087, free slot); no changed entry
  (step 2 not needed). `english_fallback` rows before: 0 in every language.
- `.\build.cmd`, `src\vcxproj\build_langs.cmd --export-templates --module uniso` -> 1/1.
- Dry run: 1 unique gap, ~73 chars in each of cs, de, fr, nl, hu, ro, sk, es.
- Merge `--formality prefer_more --budget 3168`: DeepL characters sent 584; validation failures 0;
  0 controls re-laid-out in the diff (the "controls widened to fit: 24" of the table changed no `.slt` row).
- Read-back against the module's ZLIB / BZIP2 messages 1079 / 1080: DeepL chose other words (cs
  "Rozbalení ... nezdařilo", nl "schijfimage", hu "kicsomagolása", ro "Despachetarea" with diacritics, sk
  "Rozbalenie", es "de disco", fr typographic apostrophes). Pinned all eight to the module's wording
  (`translations/ui-overrides.json`, module `uniso`, `_feature_475`); the merge again: 0 validation
  failures; `slt --verify`: round-trip byte-exact (306 files).
- `.\build.cmd full` -> BUILD SUCCEEDED (22 modules x 8 languages).

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd full` -> BUILD SUCCEEDED.
- `saltests` -> `saltests: 658119 checks, 0 failed`.
- Probe 36 / 0; 403 regression 16 / 0.
- After review 1: `.\build.cmd` -> BUILD SUCCEEDED; `saltests: 658123 checks, 0 failed`; probe 40 / 0.

## Review

### Review 1 (refute-first agent, independent)

No MUST finding.

- **SHOULD 1 - a non-compressed block that cannot be read still let the image be deleted.** The reviewer's
  crafted `xgap` (the block table starts at sector 1, so no block holds sector 0) and `xcopy` (a sector-0
  COPY block whose input is the last 0 bytes of the file) unpacked "successfully" and "Delete archive after
  unpacking" deleted the image. Fixed: `LoadBlock` marks the damaged-block flag also when no block holds the
  position, and `CBlockedFile::Read` marks it when a block returns fewer bytes than asked; probe rows B-GAP
  (now the "does not contain a data block" boxes, image kept) and B-COPYPAST (now refused at opening with
  the property-list box, image kept); both fail on main's plug-in (negative control above).
- **SHOULD 2 - the COPY block's range was checked with its input size, not its output size.** A COPY block
  copies `outSize` bytes from `inPos`; `SalDmgBlockValid` checked only `inSize`, so a COPY block with
  `inSize` 0 at the end of the file was accepted. Fixed: a COPY block also needs `outSize <= fileSize -
  absIn` (spec FR-005, contract updated); 4 saltests cases (a COPY block ending exactly at the file's end
  accepted, one byte short refused, the reviewer's `xcopy` refused, a compressed block still checked by its
  input only); mutant "no COPY output range" 2 failed.
- NOTE - the strict rule for trailing ADC input goes beyond the item: kept; it is the spec's clarification
  (research R2, row A-PAD): the item's own crafted input is a valid prefix followed by bytes the block
  never uses, and only the strict rule refuses it. Real images (Apple's encoder emits exactly the block)
  are a person's check (release checklist).
- NOTE - the property-list cap (128 MiB) refuses images whose block table needs more (about 2.4 million
  chunks): recorded under *Limits*.
- NOTE - worst-case cache of 2 GiB: already under *Limits*.
- NOTE - clang-format: applied to the feature's own lines only (the tree's files are not clang-format clean;
  reformatting unrelated lines was reverted).
- NOTE - closing artefacts (CHANGELOG, FEATURE-HISTORY, the release-checklist line) not yet written: step 8
  of the run writes them after the review.
- NOTE - no mutants for `SAL_DMG_MAX_SECTORS` / `SAL_DMG_MAX_IMAGE`: added, both fail (see *saltests*).

### Review 2 (refute-first agent, independent, at 2fef8674)

No MUST, no SHOULD. The reviewer re-ran the probe (40 / 0, registry identical), saltests (658,123 / 0) and
the encoding guard (0); built a mutant `uniso.spl` without the listing mark of `isoimage.cpp`
(`HadDamagedBlock` -> `SetIncomplete`): A-OVER and B-GAP then deleted the image (A-FILE still kept it -
feature 338's extraction count), so the probe detects the deletion; ran 400,000 random ADC streams through
`SalAdcDecode` under AddressSanitizer against an unbounded reference decoder (no fault, no mismatch;
accepted exactly when the reference produces exactly the block) and 200,000 fuzzed property lists through a
copy of the `CDMGFile` table code (no fault; with `plist[plistSize] = -1` restored it reports a
heap-buffer-overflow at once). Callers: ISZ shares `CBlockedFile` and gets the mark; `ListArchive` /
`UnpackWholeArchive` carry it to the unpack result; the viewer writes only to a temporary file; every path
that now sets the flag already showed a box on main.

- NOTE 1 - `UnBase64`: the change is not a memory-safety fix. The old loop moved 4 bytes at a time and
  always met one of the four zero bytes written over `</data>`; the reviewer's negative control with the
  old function showed no fault. The change only decides what a cut quadruple (never in valid base64) does.
  Recorded here; the code stays (harmless, bounded by its string).
- NOTE 2 - the shared probe library (feature 098) fails at `Get-FileHash` after `reg import` when the
  probe is started from PowerShell 7 (inherited `PSModulePath`); the result file is not written and the
  backup stays in `%TEMP%`. Not part of 475 -> Inbox
  `probe-library-fails-to-verify-the-registry-restore-when` (severity 3, `review:475`).
- NOTE 3 - FR-009 names ISZ, but no probe row opens an ISZ image: the shared `CBlockedFile` path gives it
  the mark by construction; the ISZ reader is its own backlog item
  (`iso-plug-in-a-crafted-isz-header-crashes-the-program-on-open`).

Only severity 1-3 notes in this round: no further fixing; the run closes.

## Limits

- No real Apple DMG was available (no macOS); the valid images are written by `img475.py` in the layout
  the plug-in reads. A check with real ADC / zlib / bzip2 DMGs is owed to a person (release checklist).
- Worst-case memory of a crafted image: 32 cached blocks of up to 64 MiB (2 GiB) - bounded, not refused.
- ISZ reader unchanged (its own item); it shares `CBlockedFile`, so it gets the damaged-block mark.
- The property list may be at most 128 MiB: an image whose block table is larger (about 2.4 million
  chunks of a `mish` record in base64) is refused with the property-list box. Apple's tools write a table of
  a few thousand chunks even for large images; the cap keeps a crafted size field from allocating the file.
