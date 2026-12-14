# Fix log - 489-undelete-disk-structures

Backlog item `undelete-trusts-on-disk-ntfs-fat-and-exfat-structures`. No maintainer decisions.

## Before (HEAD a46564b5, Debug x64 build of HEAD copied to `build\tandemcommander\Debug_x64_pre489`)

Fixtures `probe/make_images489.py` (32 small images: a valid NTFS, FAT12, FAT32 and exFAT image
with deleted files, and one mutation per checked value), probe `probe/undel489_probe.ps1`
(Undelete's *Connect* to an image file through `RootPathFromFull`, the listing, *Copy* of the
deleted files, their content against the fixture), hidden desktop:

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\489-undelete-disk-structures\probe\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\489-undelete-disk-structures\probe\undel489_probe.ps1 -Exe build\tandemcommander\Debug_x64_pre489\tandemcommander.exe -Expect before"
```

`probe/result_before.txt`: the four valid images list and restore every deleted file with the
right content (CONTENT PASS 4). The crafted images:

| Image | Before |
|---|---|
| ntfs-base-huge (extension record's base 0xFFFFFFFFFFFF) | access violation, crash report |
| ntfs-usa-off (update-sequence offset past the record) | access violation, crash report |
| ntfs-parent-huge (a $FILE_NAME parent past the MFT) | access violation, crash report |
| ntfs-mft-empty ($MFT smaller than one record) | access violation at 0xFFFFFFFFFFFFFFFF, crash report |
| ntfs-runs-off (data-runs offset past the attribute) | FATAL (the process died: CRT/heap) |
| ntfs-resident-len (resident value past the attribute) | FATAL |
| ntfs-attr-len0 (attribute of length 0) | HANG |
| ntfs-first-off (first-attribute offset past the record) | HANG |
| ntfs-runs-wide (a run field of 9..15 bytes) | HANG |
| ntfs-name-off (attribute name past the attribute) | listed; the restore uses garbage as the name ("The directory name is invalid") |
| ntfs-cu-255 (compression unit 255) | listed; *Copy* crashed |
| ntfs-cpmr-neg / -pos (record size out of range) | "first record is damaged" box (already refused) |
| ntfs-mix-kind (resident + non-resident $DATA) | listed and restored (silent over-read; content not checked before) |
| ntfs-fname-len | listed and restored |
| fat12-fat2 (a legitimate 360 KB layout whose FAT is smaller than the cluster count+2 the code allocates... see below) | FATAL |
| fat12-fat-small (FAT too small for the clusters) | FATAL |
| fat12-totsec-low (total sectors below the data area) | access violation, crash report |
| fat12-dir-cycle (a directory chain that loops) | HANG |
| fat32-rootclus (root cluster past the volume) | access violation, crash report |
| fat32-base | listed with an "Error reading directory clusters." box (the fixture was cut short - T002) |
| exfat-root-cycle (root directory chain loops) | HANG |
| exfat-items-mix (more entries in the second pass than the first) | FATAL |
| exfat-big-cluster (cluster exponent too large) | HANG |
| exfat-root-far (root cluster past the heap) | access violation at 0, crash report |
| exfat-spc-exp | listed; *Copy* opened no window |
| exfat-dir-self, -dir-empty, -fat-short | listed and restored (no visible failure) |

12 crashes or process deaths, 7 hangs. `BL verify` recorded "reproduced at a46564b5".

## Decisions (spec Clarifications)

All same-class sites of the four parsers are in scope; existing messages only
(`IDS_ERRORVOLUMETYPE` for a refused boot sector, `IDS_MFTRECORDDAMAGED` for record 0, a skipped
record otherwise); a chain without an end marker ends where it ends today; one data kind per stream
(the first attribute's); a cluster chain uses each cluster once (the first repeated cluster ends
it), never more clusters than the volume holds. No new UI string, no `.slt` refresh.

## Implementation

- `src/common/salundeletedisk.h` (new, header-only, contract `contracts/salundeletedisk.md`): the
  boot-sector geometry rules of NTFS, FAT and exFAT; the MFT record rules (update-sequence array,
  attribute walk, record numbers); data-run fields; LZNT1 decompression of a chunk and of a
  compression unit inside both buffers; `SalClusterChainLength` (distinct clusters, Brent's cycle
  detection, no memory, at most 3 x cap + 3 steps); `SalClusterRunEnd` (a run clipped to the
  cluster bitmap); the exFAT directory limits and `CSalVisitCounter`.
- `volume.h`: a boot sector that fails its rule is refused with the existing "not a supported
  volume" message (`IDS_ERRORVOLUMETYPE`); the FAT layout fields come from the rule (new
  `FAT_FATEntries`).
- `ntfs.h`: `Update` takes the geometry from the rule, refuses an empty or oversized $MFT, keeps
  whole records inside the scan buffer and allocates at least the metafile slots; `ParseRecord`
  checks the update-sequence array before the fixup and every attribute after it (a bad record is
  skipped, record 0 refused with `IDS_MFTRECORDDAMAGED`), bounds the base record number, keeps one
  data kind per stream and ignores a non-resident $VOLUME_INFORMATION; `IsValidRef` is bounded by
  the MFT; the bitmap loader moves at least one cluster per step and reads no more bitmap than the
  volume has clusters; the condition / drawing loops clip each run to the bitmap.
- `dataruns.h`: run fields wider than 8 bytes are refused; values come from the shared rule.
- `stream.h`: a compressed unit is decompressed by `SalLznt1DecompressUnit` (input bounded by the
  bytes read, output by the buffer); the old `DecompressBlock` is gone (`doc/srcguide.txt` too).
- `fat.h`: the FAT array has exactly the clusters + 2 entries, zeroed, and the loader reads only the
  FAT sectors those need and never writes past them; every chain walk (progress, directory
  scheduling, deleted-directory scan, encoding of an existing file) goes by the distinct chain
  length; a directory chain is capped at 256 MB.
- `exfat.h`: `GetFATItem` answers "end" outside the FAT or without a cache; chain lengths by the
  shared rule; an empty or out-of-heap directory chain is not read; the second pass of a directory
  never stores more items than the first counted; recursion stops at 200 levels and at the eighth
  listing of the same first cluster; the contiguous branch of `EncodeClusterChain` refuses a first
  cluster outside the heap and clips the length; the bitmap loader as for NTFS.
- `fs2.cpp`: the copy and test buffers hold at least one cluster.
- saltests `undel489_tests.inc`: every rule at its boundaries, guard-page tests that the attribute
  and LZNT1 parsers never read or write outside their buffers (mutation and random fuzz), the chain
  length against a brute-force count with the number of steps bounded, negative controls.
- Probe fixtures: FAT32 made full size (the base image was cut short before), mix-kind content
  checked.

## Findings fixed on the way (severity 5 or less, rule 11)

- Cluster sizes over 256 KB (exFAT allows 32 MB): the copy / test buffers of `fs2.cpp`, the FAT
  vacant-cluster scan and the NTFS / exFAT bitmap loaders read a whole cluster into a 256 KB
  buffer or advanced zero clusters per step (overflow or endless loop) - the buffers now hold at
  least one cluster. Covered by the probe image exfat-big-cluster (now refused by the geometry
  rule) and the bitmap-size rule tests.
- exFAT sector arithmetic in `LoadClusterChain` overflowed 32 bits on volumes over 2 TB - now
  64-bit.
- `LoadDirectoryTree` freed an array with `delete` instead of `delete[]`.
- The NTFS metafile loops read MFT slots 0..23 when the MFT had fewer records - the array now has
  at least those slots, zeroed.
- `LoadDirectoryTree` read `alldel` uninitialised when an item was not added - now NULL, and a
  failed add stops the descent.
- The FAT cluster-count limit: a FAT32 boot sector claiming more than 0x0FFFFFF5 clusters is
  refused (the entries would collide with the end marks).
- `library/doc/srcguide.txt` named the removed `DecompressBlock`.
- `CMFTSnapshot::Update` leaked the first MFT record on each of its refusals (`FreeRecord` frees
  only the record's contents; every other caller writes `delete this->FreeRecord(r)`) and the
  first-record buffer when it could not be read. Found by the after probe: ntfs-mft-empty's
  refusal left the debug build's "Detected memory leaks!" boxes at the exit (END FAIL in the first
  after run) - now deleted; the second run's END row of that image is the test.
- FAT `DecodeDirectoryClusters`: the low-memory path freed the item array with `delete` (allocated
  by `new[]`) and the allocation check tested the out parameter instead of the array - both fixed
  (low-memory path only, not driven).

## After

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- `.\build.cmd` -> `BUILD SUCCEEDED`; no new warning (the C4267 at `fs2.cpp(490)` is older). The first
  build of the change had C4334 (a 32-bit shift in the exFAT rule) and C4244 (`fat.h`) - fixed.
- saltests -> `saltests: 659276 checks, 0 failed` (`TestUndeleteDisk489`). A wrong expectation of my
  own (a contiguous directory ending on the last cluster) was corrected before the first run.
- Probe `-Expect fixed` (the default), same command as *Before* with `Debug_x64`, log
  `probe/result_after.txt`:
  - run 1: PASS 92, FAIL 1 (ntfs-mft-empty END: debug leak boxes at the exit - the refusal
    leaked the first record, see *Findings*), NOT DRIVEN 2;
  - run 2 (leak fixed): PASS 93, FAIL 0, NOT DRIVEN 2;
  - run 3 (final binary, also the FAT low-memory fix): PASS 93, FAIL 0, NOT DRIVEN 2 - the log kept.
  Every crafted image now opens without a crash, hang or process death: a bad boot sector or
  record 0 is refused with the existing message, a bad record is skipped, the rest lists; every
  END row exits 0 with no crash report and no stray window. CONTENT PASS for ntfs-base,
  ntfs-mix-kind, fat12-base, fat12-fat2, fat32-base and exfat-base (every deleted file restored
  byte-exact). Registry restored and identical in every run. NOT DRIVEN: raw volumes (admin
  rights; the same parsers) and the Connect dialog's image box (driven by 104, same route).

## Review

(not yet)
