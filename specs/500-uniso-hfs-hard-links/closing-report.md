# Closing report - 500-uniso-hfs-hard-links
Backlog item: iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data - ISO plug-in: HFS+ hard links extract as empty files, their data under iNode names
Outcome: closed

## What changed

- `src/common/salhfscatalog.h`: pure rules `SalHfsFileLinkKind` (file hard link `hlnk` / `hfs+` with both
  forks empty; directory hard link `fdrp` / `MACS` with `kHFSHasLinkChainMask` and an empty data fork; the
  link number from permissions.special), `SalHfsINodeName` (`iNode<decimal>` as macOS writes it),
  `SalHfsIsPrivateDataFolder` (feature 332's metadata-name test, now shared), `CSalHfsINodeIndex`.
- `src/plugins/uniso/hfs.cpp` / `hfs.h`: `CHFS::ListDirectory` finds the metadata folder "<4 x U+0000>HFS+
  Private Data" (not one with a reserved ID), indexes its intact `iNode<n>` records and leaves its whole
  subtree out; `CHFS::ListRecord` lists a file hard link with its iNode's record (size, date, read-only,
  `CFilePos::Extent` - every extraction reads the iNode's data); a link without its iNode, an iNode that is
  itself a link, a directory hard link and a folder sharing the metadata folder's ID mark the listing
  incomplete (a whole unpack fails, the image is kept), no message.
- `src/saltests/saltests.cpp`: `TestHfsLinks500`.
- `specs/332-uniso-hfs-skipped-records/probe/iso332_probe.ps1`: row U-FILE's stale expectation (feature
  400 now also extracts `UDF/zlast/z.txt`).
- No UI string, no plug-in interface, no stored data, no network change (no translation refresh, no
  `PRIVACY.md` change).

## Measurements (before / after, commands)

Probe `specs/500-uniso-hfs-hard-links/probe/iso500_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`, quickstart.md), images by `mkimg500.sh` (xorriso `-hfsplus` in WSL) +
`img500.py`:

- Before (main b84392b0, `-Before` expectations, `probe/result_before.txt`) 8 / 0: H-LINK `a/link1.txt` and
  `b/link2.txt` empty, `HFS (TC500)/iNode101` = LINKED at the root, image deleted; H-NOLINK the same, image
  deleted; H-DIRLINK `c/dlink` an empty file, image deleted (the first, empty-fork directory link; with
  the Mac-shaped link of review 1 main shows feature 339's "only in its resource fork" box instead).
- After (`probe/result_after.txt`, `probe/result_after_review1.txt`) 8 / 0: both links = LINKED, no
  iNode101, image deleted; H-NOLINK link1 left out, image KEPT; H-DIRLINK no `c/dlink`, no box,
  `dir_7/in.txt` extracted, image KEPT; H-SEED (control) unchanged.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` -> BUILD SUCCEEDED (one pre-existing C4267 on an unchanged line).
- saltests 659,740 -> 659,746 checks, 0 failed (main: 659,680 + `TestHfsLinks500`).
- Mutants (`probe/mutants500.ps1`, `probe/mutants500.txt`): 9 of 9 fail (1-6 checks each).
- Regression probes: 332 16 / 0 (after the U-FILE expectation fix; 15 / 1 before it), 339 20 / 0,
  349 10 / 0.

## Reviews (findings and what was done)

- Review 1: MUST M1 - a Mac-made directory hard link carries a 464-byte alias record in its resource fork
  and the link-chain flag; the rule required empty forks - fixed (rule, tests, image script, probe, spec).
  NOTEs N1-N5 recorded (mutant build folder count, `iNode-<n>` names fail closed, orphan iNodes as
  decided, 332's probe change, the known xorriso box).
- Review 2: no MUST. SHOULD S1 (a stale spec assumption) fixed; NOTE N5 (clang-format of the new code)
  fixed; N1 (xnu's creation-date test not used - kept, the rule errs toward keeping the image), N2 / N3
  accepted; N4 (HFS+ files handed to the track their catalog index names, pre-existing) -> Inbox.

## Owed to a person (the lines added to the release checklist)

- 2 lines added to `manual-checks-owed-before-the-next-release`: a Mac-made HFS+ image with file hard
  links (both names hold the data, no iNode file, image deleted); a Mac-made image with a directory hard
  link (no empty file, the data under `.HFS+ Private Directory Data_`, image kept).
- `CHANGELOG.md` has no `## [Unreleased]` section (0.6.0 was prepared on 2026-12-12): add the entry
  below to the next release's section (`PERSON`).

CHANGELOG entry text:

```text
- **Hard-linked files of a Mac disc image were extracted empty** (feature 500).
  - **Before:** a file a Mac stored as a hard link in the HFS+ part of a disc image was listed and extracted as an empty file under each of its names, and its data appeared as an unexplained `iNode<number>` file at the root of `HFS (...)`; with "Delete archive after unpacking" the image was then deleted.
  - **Now:** each name of the file shows its real size and extracts with its data, and the `iNode` files are not listed. A hard link whose data is not in the image is left out and the unpack keeps the image. Limits: hard-linked folders (made only by Time Machine) are not followed - they are left out, the unpack keeps the image, and their contents are under `.HFS+ Private Directory Data_`.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Severity 1: 332's probe row U-FILE expected the UDF listing to stop at the damaged entry (feature 400
  changed that) - expectation updated, 332 16 / 0.
- Severity 1: clang-format of the new code (review 2 N5).

## New Inbox items (slug - title)

- `iso-plug-in-hfs-files-are-read-from-the-track-their-catalog` - ISO plug-in: HFS+ files are read from the
  track their catalog record index names (review:500, severity 6).
