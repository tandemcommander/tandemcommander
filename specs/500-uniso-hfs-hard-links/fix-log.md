# Fix log - 500-uniso-hfs-hard-links

Backlog item `iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data` (severity 4, source
review:332). No maintainer decisions on the item.

## Measurement before (main b84392b0)

- Sites: the item's `CHFS::ListDirectory` loop body is now `CHFS::ListRecord` (feature 349). A file record
  is listed with its own `dataFork.logicalSize`; only the symbolic link's type / creator is checked. The
  metadata folder "<4 x U+0000>HFS+ Private Data" is `SAL_HFSREC_NOT_ENTRY` (332), not in `pFolders`, so
  its children's parent lookup fails and they are listed at `rootPath`.
- Reachable: open any disc image with an HFS+ part made from a Mac volume that holds hard links; Unpack
  (Alt+F9), Copy (F5), View all extract via `CHFS::UnpackFile`, which reads the record at
  `CFilePos::Extent` - the link record, empty forks.
- Test images (no Mac image available): `probe/mkimg500.sh` (xorriso `-hfsplus` in WSL Ubuntu, as 332 /
  349) makes `hfs.iso` with a/link1.txt (empty), b/link2.txt (empty), b/plain.txt (P), c/dlink (empty),
  pd/iNode101 (LINKED), pdd/dir_7/in.txt (IN), top.txt; `probe/img500.py` (new; leaf re-laying from 349's
  `img349.py`) renames pd to the metadata name, pdd to ".HFS+ Private Directory Data<CR>", turns empty
  file records into hard links (`hlnk` / `hfs+`, iNodeNum in permissions.special) or a directory hard link
  (`fdrp` / `MACS`). `img500.py dump` shows the catalog as TN1150 lays it out.
- Probe `probe/iso500_probe.ps1 -Before` (hidden desktop, Unpack with "Delete archive after unpacking"):
  8 / 0 against the expectations of main - `probe/result_before.txt`:
  - H-LINK: `a/link1.txt` and `b/link2.txt` EMPTY, `HFS (TC500)/iNode101` = LINKED at the root, image
    deleted;
  - H-NOLINK (link1 -> iNode103, missing): same, image deleted;
  - H-DIRLINK: `c/dlink` an empty file, `.HFS+ Private Directory Data_/dir_7/in.txt` extracted, image
    deleted;
  - H-SEED (control, no links): every file as made, image deleted.

## Decisions (autonomous run, see spec Clarifications)

- Directory hard links are reported, not resolved (listing marked incomplete, not listed); the directory
  data folder stays listed. A link without its iNode is left out with the listing marked incomplete.
- The iNode's attributes are shown for a link; iNode files are not listed.
- Analyze E1 (MEDIUM, accepted): Copy / View of a single link are not driven by the probe - every
  extraction path of the plug-in calls `CHFS::UnpackFile` with the listed `CFileData`, whose
  `CFilePos::Extent` the listing sets; the whole Unpack row proves the record swap.

## Implementation

- `src/common/salhfscatalog.h`: `SalHfsFileLinkKind` (file / directory hard link / none: type, creator,
  both forks empty; the link number from bytes 44-47), `SalHfsINodeName` ("iNode" + decimal as macOS
  writes it, no leading zero, <= 0xFFFFFFFF), `SalHfsIsPrivateDataFolder` (the metadata folder record; 332's
  name test moved into `SalHfsCatalogDetail::IsPrivateDataKey`, shared, `SalHfsCatalogRecordClass`
  unchanged in behaviour), `CSalHfsINodeIndex` (n -> record index, the first added wins).
- `src/plugins/uniso/hfs.cpp` `CHFS::ListDirectory`: the first pass also finds the metadata folder (the
  first one; a reserved ID below 16 is not used - a damaged record with the root's ID 2 would otherwise
  leave out the whole volume, the trap of 349's review 1); a second pass indexes its intact (`SAL_HFSREC_FILE`)
  `iNode<n>` records and adds its ID to 329's `leftOutFolders` - every record inside it is skipped silently
  (also subfolders, also when 349 takes a pending folder through `ListRecord`). A listed folder carrying the
  metadata folder's ID (damaged) marks the listing incomplete.
- `CHFS::ListRecord`: a file hard link is swapped for its iNode record (`FindLinkTarget`) before the size,
  date, read-only and symbolic-link checks, and `CFilePos::Extent` = the iNode's record index - `UnpackFile`
  is unchanged and reads the iNode (338's tally, 339's refusal apply to it). A link without an intact iNode
  (or whose iNode is itself a link) and a directory hard link: not listed, `ListingLeftOut.SetIncomplete()`,
  no message.
- `src/saltests/saltests.cpp`: `TestHfsLinks500` (link kinds incl. a Finder alias's non-empty resource fork,
  sizes only in the high half, swapped type / creator, case; iNode names incl. leading zeros, 11 digits,
  over 32 bits, a wide unit with a digit's low byte; the metadata folder test incl. 332's class answers;
  the index's first-wins rule).

## Checks

- Build: `.\build.cmd` -> BUILD SUCCEEDED (one C4267 at `hfs.cpp` `fd.NameLen = strlen(...)` - the same
  line warns at main, pre-existing).
- `saltests`: 659,740 checks, 0 failed.
- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- Probe after: `probe/result_after.txt` 8 / 0 (PASS H-SEED, H-LINK both links = LINKED and no iNode101 -
  image deleted, H-NOLINK link1 left out and image KEPT, H-DIRLINK no `c/dlink` and image KEPT, dir_7/in.txt
  extracted; END rows clean). The rows discriminate: on main (`result_before.txt`) H-LINK extracted both
  links empty and `iNode101` at the root, H-NOLINK / H-DIRLINK deleted the image - each differs from the
  after expectations in files and / or the image kept.
- Regression probes (`probe/regress_<n>.txt`): 339 20 / 0, 349 10 / 0, 332 first 15 / 1 - row U-FILE
  (UDF, a damaged file entry) now also extracts `UDF (TC332)/zlast/z.txt`, the image still KEPT: feature
  400 ("walks later folders after a folder that cannot be read", `udf.cpp`) changed it after 354's last
  run of this probe; this feature touches no UDF code (`git diff main --stat -- src/plugins`: hfs.cpp, hfs.h).
  The probe's stale expectation fixed (z.txt added, comment naming 400) -> 332 16 / 0.
- Negative control (`probe/mutants500.ps1`, output `probe/mutants500.txt`): each mutant of the header
  built into a separate `OPENSAL_BUILD_DIR` (saltests project only), the header restored after:
  forks not checked 5 failed, resource fork ignored 3, link number from byte 40 4, leading zero accepted
  2, no 32-bit bound 1, metadata folder accepted outside the root 3, last iNode wins 1; restored 0 failed.
  (A first attempt built into `src\vcxproj\saltests\tandemcommander\` - the project's default without the
  variable - and ran the unchanged exe: 0 failures, invalid; the stray folder removed.)

## Findings fixed on the way

- Severity 1: 332's probe row U-FILE expected the UDF listing to stop at the damaged entry (before 400);
  expectation updated (above).

## Review

### Review 1 (refute-first agent)

Re-ran the probe (8 / 0), saltests (659,740 / 0), checked the callers (`ListRecord` from the main loop and
`TakePending`; `UnpackFile` by `Extent`; `CISOImage::NoteListedFileStarts` reads `Extent` only for ISO 9660
records), the metadata subtree skip and the fail-closed paths; no maintainer decisions on the item.

- **MUST M1 - fixed.** macOS writes a directory hard link with an alias record in its resource fork
  (464 bytes, xnu `cat_createlink` -> `cat_makealias`) and `kHFSHasLinkChainMask` (0x20) in the record's
  flags; xnu `cat_lookupbykey` tells it from a Finder alias by the flag. The first rule required both forks
  empty, so a Mac-made directory link was NONE - listed as a 0-byte file, Unpack showed feature 339's
  "only in its resource fork" box (image kept, as on main): FR-005 never applied to a real image, and
  the probe's empty-fork `dlink`, the saltests case and research R2 shared the wrong premise.
  Fix: `SalHfsFileLinkKind` - DIR = `fdrp` / `MACS` + the flag + an empty data fork (the resource fork is
  not looked at); FILE still needs both forks empty (xnu writes file link records without forks). Tests:
  the Mac shape (flag + 464-byte resource fork) -> DIR, flag with empty forks -> DIR, other flags with it,
  no flag (a Finder alias, with or without a resource fork) -> NONE, other flags only -> NONE, a data fork
  -> NONE, the flag on a file link does not matter. `img500.py dlink` now writes the flag and a 464-byte
  resource fork size (no blocks: never read); the probe's `-Before` expectation for H-DIRLINK is the
  339 box (Skip, the image kept; the probe answers Skip now, button 173). Spec, research R2, data model
  corrected.
- NOTE N1 - the mutant run's builds count 659,714 checks against 659,740 in the main build folder: the
  restored header in the same separate build folder also gives 659,714 / 0, so the 26 checks differ by
  the build folder (tests that look for files beside the exe), not by `TestHfsLinks500`. Recorded.
- NOTE N2 - xnu names iNode files with `%d`: a link number of 2^31 or more would be `iNode-...`, which
  `SalHfsINodeName` refuses - the link is left out and the listing marked incomplete (fails closed; such
  CNIDs do not occur). Accepted.
- NOTE N3 - an iNode no link names and the folder's `temp<n>` files are not listed and do not mark the
  listing: the spec's clarification (macOS metadata, not user files). Accepted as decided.
- NOTE N4 / N5 - 332's probe expectation change and the known xorriso "Cannot read sector #00000020."
  box: not this feature's. No change.

After the fix: `.\build.cmd` BUILD SUCCEEDED; saltests 659,746 / 0; probe `probe/result_after_review1.txt`
8 / 0 (H-DIRLINK with the Mac-shaped link: no `c/dlink`, no box, image KEPT).
- Negative control after review 1 (`probe/mutants500.txt`, the list updated for the new rule): data fork
  not checked 3 failed, file link resource fork ignored 2, link-chain flag not checked 3, the first rule
  (directory link needs an empty resource fork) 2, link number from byte 40 6, leading zero accepted 2, no
  32-bit bound 1, metadata folder outside the root 3, last iNode wins 1; restored 0 failed (659,720 checks
  in that build folder, see N1).

### Review 2 (refute-first agent, with review 1's findings)

No MUST. Re-ran saltests (659,746 / 0), the probe on the hidden desktop (8 / 0, H-DIRLINK with the
Mac-shaped link), a negative control in its own worktree (the flag requirement dropped: the three
Finder-alias checks fail), checked M1's fix against xnu's `hfs_catalog.c` (`cat_lookupbykey`,
`cat_makealias`: 464 bytes, resource fork only) - right and complete, the file-link half unchanged.

- SHOULD S1 - fixed: the spec's *Assumptions* bullet still described the first rule (empty forks, no
  flag); now: file links by both forks empty, directory links by the flag and an empty data fork.
- NOTE N1 - xnu also checks a link's creation date against the metadata folder's: not added, recorded in
  the spec's *Assumptions* - with the test, a genuine link carrying another date would extract empty and
  count as extracted (the image deleted); without it, a hand-typed `hlnk` / `hfs+` user file is left out
  and keeps the image unless its number names a real iNode (contrived). The rule keeps the side that keeps
  the image.
- NOTE N2 - a hard-linked Finder alias: its iNode has `fdrp` / `MACS` with the link-chain flag, so
  `FindLinkTarget` refuses it (a directory link) - left out, listing incomplete (fails closed; before 500
  it extracted empty). Accepted.
- NOTE N3 - a directory link is reported only by the incomplete mark, no message (the existing report's
  text is "file name too long"; a message needs a new string). The spec's clarification; accepted.
- NOTE N4 - `CISOImage::UnpackFile` picks the track by `GetTrackFromExtent(fp->Extent)`, which is a catalog
  record index for HFS+ (pre-existing; feature 336's history notes HFS+ `Extent` is not a disc address).
  500 changes only which index a link carries. Not changed here.
- NOTE N5 - fixed: clang-format violations in the new code (two lambdas in `CSalHfsINodeIndex`, the comment
  alignment beside `filePos->Extent`, three in `TestHfsLinks500`) - formatted (the changed regions only;
  `saltests.cpp` keeps its 1,411 pre-existing violations, as on main). Rebuilt: BUILD SUCCEEDED, saltests
  659,746 / 0, encoding guard TOTAL: 0.
