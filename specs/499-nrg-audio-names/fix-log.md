# Fix log - 499-nrg-audio-names

Backlog item `iso-plug-in-nrg-audio-track-names-are-listed-without` (severity 4, area archives, source
review:331). No maintainer decisions.

## Measurement before (main at 9bf6ad47)

- Site: `src/plugins/uniso/audio.cpp` `CAudio::ListDirectory` -> `SalNrgAudioTrackNameAlloc(Track + 1,
  Image->GetTrack(Track)->GetLabel())` (`src/common/salnrgcdtext.h`); the label is set by `readCDTX`
  (`src/plugins/uniso/nrg.cpp`) byte for byte. No UTF-8 conversion, no `SalArcCleanItemName`.
- Reachable: open an `.nrg` image in a panel (default configuration, `uniso` on) -> `ListArchive` ->
  each track's `OpenTrack` -> `CAudio::ListDirectory`; the name is shown in the panel and used by
  Copy / Unpack messages.
- Other users of the label: `viewer.cpp` `DumpTrackInfo` (image information text) - not a listed
  name, unchanged by this feature (spec Clarifications).
- `.\build.cmd` (Debug x64) -> BUILD SUCCEEDED; new probe `probe/nrg499_probe.ps1` with images from
  `probe/img499.py` on the hidden desktop -> `probe/result_before.txt`: **PASS 8, FAIL 2** (5 END
  rows PASS):
  - L-PLAIN PASS (`01 One`, `02 Two`), L-UTF8 PASS (`01 Café` from valid UTF-8), L-EMPTY PASS
    (`02 con`, `Audio Track 01`);
  - L-BSLASH FAIL: the Copy question names `01 ..\..\X` and `02 a:b|c`;
  - L-LATIN1 FAIL: `01 Café` (right only because code page 1250 and ISO 8859-1 agree on E9), and
    `02 naďve.` for `na EF ve.` - the core shows invalid UTF-8 through the ANSI code page (1250: EF =
    ď), the trailing dot stays.
- Probe trap met on the way: my first generator put 4 extra bytes before the packs; nrg.cpp's CDTX
  reader takes the chunk as raw 18-byte packs (the "4 flag bytes" of salnrgcdtext.h are the first
  pack's header) - every label came out empty ("Audio Track NN" everywhere). Fixed before the
  measurement above. Also: `WinDesc` texts come escaped (`\uXXXX`), so the expected names are
  compared escaped.

## Decisions

- Not UTF-8 -> ISO 8859-1 (CD-Text's default), independent of the system code page; strict UTF-8 is
  kept byte for byte (as `EnsureU8Name`); strict = `MB_ERR_INVALID_CHARS`.
- The character code declared in the CD-Text size-information pack (MS-JIS) is not read: limit
  (spec Clarifications, research R1).
- Only the listed name changes; the stored label (image information) stays.

## analyze

- Round 1: 0 CRITICAL, 0 HIGH; C1 (MEDIUM: strict test vs. `MB_ERR_INVALID_CHARS` unproven) fixed in
  T005; G1 / G2 (LOW: FR-007 and the out-of-memory path covered only by the regression probe and the
  unchanged code) accepted. Round 2: nothing left above LOW.

## Implementation

- `src/common/salnrgcdtext.h`: `SalNrgTextIsStrictUtf8` (strict UTF-8, the test of `EnsureU8Name`),
  `SalNrgLabelToU8Alloc` (strict UTF-8 copied, else ISO 8859-1 -> UTF-8, heap, never cut),
  `SalNrgAudioTrackListedNameAlloc` (convert -> `SalNrgAudioTrackNameAlloc` -> `SalArcCleanItemName`
  in strlen + 2 bytes); includes `salarcname.h`.
- `src/plugins/uniso/audio.cpp` `CAudio::ListDirectory`: calls `SalNrgAudioTrackListedNameAlloc`. The
  only caller of the name builder in the product (grep `SalNrgAudioTrackNameAlloc`: audio.cpp and
  saltests); `salnrgcdtext.h` is included by audio.cpp, nrg.cpp and saltests - all already have
  `windows.h` before it.
- `src/saltests/saltests.cpp` `TestNrgAudioName499`: cleaning cases, safe ASCII titles of length
  0..300 equal to the old builder, ISO 8859-1 cases, valid UTF-8 kept (2-, 3-, 4-byte), every single
  byte, a 4096-byte Latin-1 title whole (8192 bytes), every byte pair strict UTF-8 and idempotent, the
  strict test equal to `MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS)` for every 1-byte and
  2-byte sequence, every 3-byte sequence with a lead byte >= 0xC0, and 4-byte sequences around the
  F0..F8 limits.

## Checks

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`; `saltests` 659,642 (before the group's last edit:
  first run) -> **659,678 checks, 0 failed**. The build of audio.cpp prints C4267 at
  `audio.cpp:57` (`fd.NameLen = strlen(fd.Name)`): the same line on `main`, not this feature's; the
  listing's rule bounds a name to 780 bytes (severity 1, left).
- Mutants (`probe/mutate499.py`, each built and run, then `git checkout HEAD -- src/common/salnrgcdtext.h`):
  `no_convert` 8 failed, `no_clean` 12 failed, `lax_utf8` (encoded surrogates accepted) 2 failed
  (`winOk`, `!NrgStrict499("\xED\xA0\x80")`).
- Probe `nrg499_probe` after: **PASS 10, FAIL 0** (`probe/result_after.txt`): L-BSLASH `01 .._.._X` /
  `02 a_b_c`, L-LATIN1 `01 Café` / `02 naïve_`, controls unchanged. Registry restored and identical.
- Regression: `specs/350-nrg-cuex-bounds/probe/nrg350_probe.ps1` -> PASS 20, FAIL 0
  (`probe/regress_350.txt`; its rows list "Audio Track NN" names through the new builder).
- No UI string, menu or dialog changed: no `.slt` refresh (stop-rules §2.13 not triggered).

## Limits

- The character code a disc declares in its CD-Text size-information pack is not read; an MS-JIS
  title is listed as ISO 8859-1 characters (valid UTF-8, safe) and the reader's single-terminator split
  stays as before (spec Clarifications; no sample image).
- The image information (viewer.cpp `DumpTrackInfo`) still prints the stored label bytes in its
  code-page text - not a listed name (spec FR-007).

## Review

- Review 1 (refute-first agent, 2026-12-15): **no MUST, no SHOULD**. Re-ran `nrg499_probe` (its copy
  with two rows of its own: `..` / ` .` -> `01___` / `02___`; `C3 A9 E9` -> `02 Ã©é`) PASS 14 / 0;
  3,000,000 random titles against `MultiByteToWideChar(MB_ERR_INVALID_CHARS)` and the expected text,
  all agree; a 100,000-byte Latin-1 title whole; callers: only `audio.cpp` (+ saltests); no data path
  (audio tracks are never extracted, the number prefix keeps names unique). NOTEs:
  1. bytes 0x80-0x9F became invisible C1 controls (`Don<92>t` -> `Don\u0092t`; before, the core showed
     `’` through code page 1250 / 1252) - **fixed** (severity 3, stop-rules rule 11):
     `SalNrgCdTextCodePoint` reads 0x80-0x9F as windows-1252 (undefined bytes keep their C1 code point,
     as Windows' code page 1252 maps them). saltests: `Don\x92t` -> `Don’t`, `\x93x\x94 \x96 \x81`, `\x80`
     -> `€`, and the single-byte loop now compares every byte 0x80-0xFF with `MultiByteToWideChar(1252)`
     (and 0xA0-0xFF with ISO 8859-1) -> 659,680 checks, 0 failed. Probe row L-CP1252 added
     (`01 Don\u2019t`, `02 \u201Cx\u201D`): `probe/result_after_review1.txt` **PASS 12, FAIL 0**.
     Mutants rerun after the change: `no_cp1252` (the table skipped) -> 4 failed; `no_convert` 10,
     `no_clean` 12, `lax_utf8` 2 failed; the header restored (`git checkout HEAD --`) and rebuilt.
  2. a title with more than ~390 bytes >= 0x80 now exceeds the listing's 780-byte bound and is left out
     and reported (was listed) - accepted: the other readers behave alike, real CD-Text titles are far
     shorter (limit).
  3. a Latin-1 title that is strict UTF-8 by chance (`Ã©`) is kept as UTF-8 - accepted limit (spec
     Clarifications, as `EnsureU8Name`).
