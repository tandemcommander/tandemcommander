# Closing report - 489-undelete-disk-structures
Backlog item: undelete-trusts-on-disk-ntfs-fat-and-exfat-structures - Undelete trusts on-disk NTFS, FAT and exFAT structures of an image or volume
Outcome: closed

## What changed

- New header-only rules `src/common/salundeletedisk.h` (contract `contracts/salundeletedisk.md`):
  - boot-sector geometry of NTFS, FAT and exFAT;
  - MFT record rules: the update-sequence array, the attribute walk, record numbers and data-run
    fields;
  - LZNT1 decompression of a chunk and of a unit, inside both buffers;
  - `SalClusterChainLength`: distinct clusters, Brent's cycle detection, no memory;
  - `SalClusterRunEnd`;
  - exFAT directory limits and `SalExFatScanDirectory`;
  - `SalReadableClusters`, `SalDirClustersTotal` / `SalDirClustersCap` (the listing's budget of
    directory reads);
  - `SalClusterOnPath`, `CSalVisitCounter`.
- `volume.h`:
  - a boot sector outside its rule is refused with the existing "Unrecognized volume type" message;
  - FAT layout fields come from the rule;
  - `ImageBytes` holds an image's size; `MediaBytes` holds the image's size or a volume's length
    (`IOCTL_DISK_GET_LENGTH_INFO`).
- `ntfs.h`:
  - geometry from the rule; an empty or oversized $MFT is refused;
  - records are checked before and after the fixup: record 0 is refused with "first record is
    damaged", any other bad record is skipped;
  - base, parent and run references are bounded by the MFT;
  - one data kind per stream;
  - the bitmap loader always advances;
  - `Mark` is iterative (each record once, no depth cut, a fallback when memory is low);
  - leaks fixed on the refusal paths.
- `fat.h`:
  - the FAT array is exactly clusters + 2;
  - every chain walk goes by the distinct length;
  - a directory is read at most 8 times per first cluster;
  - a listing reads at most 8 x the medium's clusters of directory clusters;
  - progress and existing-file encoding are capped.
- `exfat.h`:
  - FAT items are bounded;
  - directories are scanned inside their buffer, and never past the image's end;
  - the directory bytes held along the path are capped at 1 GB;
  - cycles are found by the path, depth 200, no per-directory read count;
  - the medium-bound budget applies.
- `dataruns.h`: fields over 8 bytes are refused.
- `stream.h`: `SalLznt1DecompressUnit`.
- `fs2.cpp`: copy and test buffers hold at least one cluster.
- saltests `undel489_tests.inc` (`TestUndeleteDisk489`): boundaries, guard-page and fuzz tests of
  the attribute, LZNT1 and exFAT scan parsers, and negative controls.
- Probe `probe/undel489_probe.ps1` with 42 fixture images from `probe/make_images489.py`.

## Measurements (before / after, commands)

The probe runs on the hidden desktop: `tools\run_on_hidden_desktop.ps1` runs `undel489_probe.ps1`
(command in `fix-log.md` *Before*).

- **Before, at a46564b5** (`probe/result_before.txt`, 32 images): 12 crashes or process deaths and
  7 hangs. The four valid images listed and restored.
- **During the reviews**, the reviewers' "before" logs of the images they added:
  - `result_fat_dirself_before.txt`;
  - `result_mark_dag_before.txt`;
  - `result_renamed_before.txt`;
  - `result_review5_dag_before.txt` (a hang);
  - `result_review5_qdel_before.txt`;
  - `result_review6_before.txt`.
- **After** (`probe/result_after.txt`, run 9, 42 images): PASS 124, FAIL 2, NOT DRIVEN 2. Both FAILs
  were the probe's: it did not recognise the new opened paths. After that probe fix, the 17 exFAT
  images (`probe/result_after_review6.txt`) gave PASS 48, FAIL 0. The NTFS rows after the last NTFS
  change (`probe/result_after_ntfs.txt`) gave PASS 51, FAIL 0.
- Every crafted image opens without a crash, hang or process death. Every image whose content is
  checked lists and restores its deleted files byte-exact:
  - NTFS base, mix-kind and mark-dag;
  - FAT12 base, fat2 and renamed;
  - FAT32 base;
  - exFAT base, last-slot, renamed, renamed-qdel, moved8 and deforder.
- The registry was restored and identical in every run.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> BUILD SUCCEEDED. The C4267 warning at `fs2.cpp(490)` is older than this feature.
- saltests -> `saltests: 659322 checks, 0 failed`.
- Probe 489: the numbers are under *Measurements*. NOT DRIVEN:
  - raw volumes: they need admin rights; the same parsers read them;
  - the Connect dialog's image box: driven by 104.
- `BL check` -> TOTAL: 0.

## Reviews (findings and what was done)

Seven refute-first reviews; every finding is recorded in `fix-log.md` *Review*.

1. **MUST M1** - the exFAT scan ran past the buffer. Fixed with `SalExFatScanDirectory`.
2. **MUST M2** - the LZNT1 one-byte unit end. **SHOULD S1** - the exFAT directory bytes held and the
   image's size. Both fixed, together with a FAT self-reference hang found during the fix.
3. **SHOULD** - quadratic directory reads: fixed with the listing budget. **N6** - the Mark lattice
   hang: fixed.
4. **SHOULD S2** - renamed exFAT directories were hidden: fixed with cycles found by the path. **N8**
   (Mark made iterative) and **N9** (FAT caps) fixed.
5. **MUST M3** - the budget came from the boot sector: it is now taken from the medium. **SHOULD S3**
   fixed. **N10** fixed.
6. **SHOULD S4** - any per-directory read count hides the copies a rename or move leaves: exFAT no
   longer counts reads.
7. **No MUST.** Only severity 1-3 findings: two went to the Inbox, and the claims they proved wrong
   were corrected.

## Owed to a person

- Add the CHANGELOG entry below. `CHANGELOG.md` has no unreleased section, and versions are the
  maintainer's:

  > - **Undelete no longer crashes or hangs on a damaged or crafted disk image** (feature 489) - the
  >   NTFS, FAT and exFAT parsers trusted the boot sector, MFT records, attributes, data runs,
  >   compressed units, FAT chains and exFAT directory entries; 12 of 32 crafted images crashed or
  >   ended the program and 7 hung it. Now a boot sector outside its rules is refused with the
  >   existing "Unrecognized volume type" message, a damaged first MFT record with "first record is
  >   damaged", any other damaged record or entry is skipped and the rest is listed and restored;
  >   looping chains end, and a listing reads at most eight times the image's clusters of
  >   directories. Limits: on FAT, and in very deep exFAT trees of renamed folders, a deleted folder
  >   reached along many renamed paths can be listed empty at one of them (the file stays in
  >   `{All Deleted Files}`).

- No new release-checklist lines: raw volumes are read by the same parsers, and the probe's NOT
  DRIVEN rows were not driven before 489 either.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Buffers of 256 KB that were smaller than a cluster:
  - the copy and test buffers;
  - the FAT vacant-cluster scan;
  - the NTFS and exFAT bitmap loaders.
- exFAT sector arithmetic over 2 TB.
- `delete` used on a `new[]` array (two places).
- NTFS metafile slots read past a small MFT.
- An uninitialised `alldel`.
- A FAT32 cluster-count limit.
- Leaks of the first MFT record on a refusal.
- The FAT low-memory path.
- `doc/srcguide.txt` named a removed function.

All are listed in `fix-log.md` *Findings fixed on the way*.

## New Inbox items (slug - title)

- `undelete-sizes-the-ntfs-mft-and-bitmap-by-the-boot-sector` - Undelete sizes the NTFS MFT and
  bitmap by the boot sector, not the image.
- `undelete-hides-a-deleted-folder-behind-rename-copies` - Undelete hides a deleted folder at its
  real path behind rename copies.
- `undelete-exfat-walks-a-whole-fat-chain-for-every-file` - Undelete exFAT walks a whole FAT chain
  for every file pointing into it.
