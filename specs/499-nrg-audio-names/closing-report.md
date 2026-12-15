# Closing report - 499-nrg-audio-names
Backlog item: iso-plug-in-nrg-audio-track-names-are-listed-without - ISO plug-in: NRG audio track names are listed without cleaning or UTF-8 conversion
Outcome: closed

## What changed

- `src/common/salnrgcdtext.h`: `SalNrgTextIsStrictUtf8` (strict UTF-8, the test of `EnsureU8Name`),
  `SalNrgCdTextCodePoint` (review 1: 0x80-0x9F as windows-1252, else ISO 8859-1),
  `SalNrgLabelToU8Alloc` (strict UTF-8 kept, else converted byte by byte, heap, never cut),
  `SalNrgAudioTrackListedNameAlloc` (UTF-8 title -> `NN title` / `Audio Track NN` -> feature 087's
  one-name rule `SalArcCleanItemName` in strlen + 2 bytes).
- `src/plugins/uniso/audio.cpp` `CAudio::ListDirectory`: builds the listed name with
  `SalNrgAudioTrackListedNameAlloc` (the only caller); the listing's rule (329) decides afterwards.
- `src/saltests/saltests.cpp` `TestNrgAudioName499`.
- Probe `specs/499-nrg-audio-names/probe/nrg499_probe.ps1` + `img499.py`; mutant script
  `probe/mutate499.py`.

## Measurements (before / after, commands)

- Before (main 9bf6ad47, `.\build.cmd`, `nrg499_probe` on the hidden desktop):
  `probe/result_before.txt` PASS 8, FAIL 2 - `01 ..\..\X`, `02 a:b|c`, `02 naďve.` (Latin-1 `na EF ve.`
  through code page 1250).
- After: `probe/result_after.txt` PASS 10, FAIL 0 (`01 .._.._X`, `02 a_b_c`, `01 Café`, `02 naïve_`,
  controls unchanged); after review 1 `probe/result_after_review1.txt` PASS 12, FAIL 0 (+ L-CP1252:
  `01 Don’t`, `02 “x”`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED` (C4267 at `audio.cpp:57` is the unchanged line of `main`).
- `saltests` 659,642 -> **659,680 checks, 0 failed**; mutants: no conversion 10, no cleaning 12, no
  windows-1252 4, encoded surrogates accepted 2 failed.
- Probes: `nrg499_probe` 12 / 0; regression `specs/350-nrg-cuex-bounds/probe/nrg350_probe.ps1`
  20 / 0 (`probe/regress_350.txt`). Registry restored and identical in every run.
- No UI string, menu or dialog changed: no `.slt` refresh.

## Reviews (findings and what was done)

- Review 1: no MUST / SHOULD. NOTE 1 (0x80-0x9F became invisible C1 controls) fixed: windows-1252
  for those bytes; NOTE 2 (a title with ~390+ high bytes exceeds the 780-byte listing bound) and
  NOTE 3 (a Latin-1 title strict UTF-8 by chance is kept) accepted as limits.
- Review 2: no MUST / SHOULD. NOTE 1 (a 1250-burnt title showed right on a 1250 system before 499,
  now ISO 8859-1 letters) -> Inbox `decision` item; NOTE 2 (five undefined windows-1252 bytes stay C1
  controls, as Windows maps them) and NOTE 3 (L-CP1252 guards review 1's change, not `main`; the
  saltests mutant covers it) recorded.

## Owed to a person (the lines added to the release checklist)

None: every probe row was driven on the hidden desktop.

- `CHANGELOG.md` has no `## [Unreleased]` section (0.6.0 was prepared on 2026-12-12): add the entry
  below to the next release's section (`PERSON`).

CHANGELOG entry text:

```text
- **An NRG disc image's audio track titles were listed with characters a file name cannot hold, or with wrong letters** (feature 499).
  - **Before:** an audio track of a Nero image (`.nrg`) was listed under its CD-Text title exactly as stored: a title `..\..\X` or `a:b|c` appeared as `01 ..\..\X` / `02 a:b|c` in the panel and in the Copy and Unpack questions, and an accented title (CD-Text's Latin-1) appeared with the letters of the system code page (`naïve` as `naďve` on a Czech system).
  - **Now:** the title is read as Latin-1 (bytes 0x80-0x9F as Windows-1252, so `Don’t` keeps its apostrophe; a title already in UTF-8 is kept) and made safe as every other name of the ISO plug-in: `01 .._.._X`, `02 a_b_c`, `02 naïve_`. Limits: a title written in another code page (e.g. Czech 1250) shows Latin-1 letters; the character set a disc declares (Japanese MS-JIS) is not read; audio tracks still cannot be extracted.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review 1 NOTE 1 (severity 3): bytes 0x80-0x9F of a non-UTF-8 title read as windows-1252 instead of
  invisible C1 control characters - saltests checks (`Don\x92t`, `\x80`, every byte against
  `MultiByteToWideChar(1252)`), probe row L-CP1252, mutant `no_cp1252`.

## New Inbox items (slug - title)

- `iso-plug-in-which-code-page-reads-a-non-utf-8-nrg-cd-text` - ISO plug-in: which code page reads a
  non-UTF-8 NRG CD-Text title (decision, severity 3, source review:499).
