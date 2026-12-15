# Closing report - 501-nrg-etnf-bounds
Backlog item: iso-plug-in-an-nrg-etnf-chunk-claiming-a-huge-size - ISO plug-in: an NRG ETNF chunk claiming a huge size allocates it whole
Outcome: closed

## What changed

- `src/plugins/uniso/nrg.cpp` `readETNF`: no allocation sized by the image any more. The chunk is read only
  when it lies within the image (`SalNrgChunkFits`), holds at most a disc's 99 entries
  (`SalNrgEtnChunkPlausible`) and keeps the image's track table within the CUEX reader's 4,950 + 99
  (`SalNrgEtnTotalPlausible`); entries are read one by one with the read length checked, decoded exactly
  as before; the reader ends at the chunk's declared end.
- `readETN2`: the image-wide bound too (finding on the way).
- Review 1: a chunk skipped by the bounds, or a short read inside one, marks the listing incomplete in
  `readETNF`, `readETN2` and `readCUEX` - a whole unpack with "Delete archive after unpacking" keeps the image.
- `src/common/salnrgcdtext.h`: `SalNrgEtnChunkPlausible`, `SalNrgEtnTotalPlausible` (`SalNrgEtn2ChunkPlausible`
  now calls the first); `src/saltests/saltests.cpp`: 20 checks.
- Probe `specs/501-nrg-etnf-bounds/probe/nrg501_probe.ps1` + `img501.py` (12 rows).

## Measurements (before / after, commands)

Hidden-desktop probe (`tools\run_on_hidden_desktop.ps1`, command in `quickstart.md`):

| Row | main 3d0d02b9 | after |
|---|---|---|
| E-OK / E-ODD / E-T99 | PASS | PASS |
| E-PAST (1 GiB claimed) | 1097 MB | 76 MB, 0.5 s |
| E-HUGE (0xFFFFFFF0 claimed) | 4169 MB | 76 MB, 0.5 s |
| E-INSIDE (96 MiB chunk within the image) | not answering after 180 s | opens, 2 tracks |
| E-MANY / E-ETN2MANY | not answering after 180 s | 77 MB, 2.5 s |
| D-FIT (control) / D-ETNF / D-ETN2 / D-CUEX (unpack + delete) | 410bc91a: PASS / image deleted x3 | PASS (images kept) |

Totals: `result_before.txt` 8 / 8, `result_after.txt` 16 / 0, `result_before_review1.txt` 5 / 3,
`result_after_review1.txt` 24 / 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` → TOTAL: 0 finding(s)
- `.\build.cmd` → BUILD SUCCEEDED
- saltests → 659,765 checks, 0 failed
- probes: 501 24 / 0; regressions 350 20 / 0, 365 22 / 0, 369 10 / 0; registry identical in every run
- no UI strings changed (no translation refresh)

## Reviews (findings and what was done)

- Review 1: no MUST. SHOULD - the probe's `-Only` without E-OK (operator precedence) - fixed. NOTE 1 - a
  skipped chunk did not mark the listing incomplete (image deleted after a partial unpack) - fixed in ETNF,
  ETN2 and CUEX with probe rows D-*. NOTE 2 - shared image-wide bound - accepted.
- Review 2: no MUST, no SHOULD; its own negative control confirmed the D rows. NOTE 1 (no DAO data positive
  control) → Inbox; NOTEs 2, 3 accepted / already recorded.

## Owed to a person (the lines added to the release checklist)

- None for the checks (every row was driven on the hidden desktop).
- `CHANGELOG.md` has no `## [Unreleased]` section (0.6.0 was prepared on 2026-12-12): add the entry below
  under the next version's heading.

CHANGELOG entry text:

- **Opening a damaged Nero image (`.nrg`) could take gigabytes of memory or freeze the program** (feature
  501). An NRG track table (ETNF) claiming a huge size was allocated whole - 1 GiB claimed in a 47 KB
  file took 1.1 GB, a claim near 4 GiB took 4.2 GB - and a damaged table inside the image built a track
  for every 20 bytes until the window stopped answering. Now such a table is read only when it lies within
  the image and holds no more tracks than a disc can; the image opens or is refused at once with normal
  memory use. When a damaged track table is skipped, "Delete archive after unpacking" keeps the image.
  Well-formed images list as before.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- `readETN2` had no image-wide track bound: 96 MiB of 99-entry ETN2 chunks froze the window for 180 s
  (508 MB) → 2.4 s, 77 MB (row E-ETN2MANY).
- Review 1 NOTE 1 (severity 4): skipped CUEX / ETN2 / ETNF chunks now mark the listing incomplete.

## New Inbox items (slug - title)

- iso-plug-in-no-probe-unpacks-a-well-formed-dao-data-nrg - ISO plug-in: no probe unpacks a well-formed DAO data NRG image with delete
