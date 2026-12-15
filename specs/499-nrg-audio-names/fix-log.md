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
