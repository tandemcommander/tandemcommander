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
- `.\build.cmd` -> `BUILD SUCCEEDED` (no warning); `saltests` 659,642 (before the group's last edit:
  first run) -> **659,678 checks, 0 failed**.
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
