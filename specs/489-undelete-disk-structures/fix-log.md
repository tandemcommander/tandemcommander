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
| exfat-big-cluster (512 KB clusters, larger than the 256 KB buffers) | HANG |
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
  least one cluster. Covered by the probe image exfat-big-cluster (512 KB clusters: before a
  hang, now listed and restored) and the bitmap-size rule tests.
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
  - run 3 (also the FAT low-memory fix): PASS 93, FAIL 0, NOT DRIVEN 2;
  - run 4 (after review 1's fix, 33 images with `exfat-last-slot`): PASS 97, FAIL 0, NOT DRIVEN 2;
    saltests then `659286 checks, 0 failed`;
  - run 5 (after review 2's fixes, 35 images with `fat12-dir-self` and `fat12-deldir-self`): PASS 103,
    FAIL 0, NOT DRIVEN 2; saltests `659311 checks, 0 failed`;
  - run 6 (after review 3's fixes, 36 images with `ntfs-mark-dag`): PASS 107, FAIL 0, NOT DRIVEN 2;
    saltests `659315 checks, 0 failed`;
  - run 7 (after review 4's fixes, 38 images with `fat12-renamed` and `exfat-renamed`; the images
    whose content is checked must list): PASS 115, FAIL 0, NOT DRIVEN 2; saltests
    `659318 checks, 0 failed`;
  - run 8 (after review 5's fixes, 40 images with `exfat-renamed-qdel` and `exfat-live-dag`): PASS
    122, FAIL 0, NOT DRIVEN 2 - the log kept; then the NTFS `Mark` change of N10 rebuilt and the 16
    NTFS images run again (`-Only ntfs-*`, `probe/result_after_ntfs.txt`): PASS 51, FAIL 0; saltests
    `659322 checks, 0 failed`;
  - run 9 (after review 6's fix, 42 images with `exfat-moved8` and `exfat-deforder`): PASS 124, FAIL 2,
    NOT DRIVEN 2 - the two FAILs were the probe's own: it did not recognise the new opened paths
    (`M\B\Q\X`, `M\D\E`) as a listing. Fixed in the probe, the 17 exFAT images run again
    (`-Only exfat-*`, `probe/result_after_review6.txt`): PASS 48, FAIL 0, moved8 and deforder
    CONTENT PASS; the run-9 log kept as `probe/result_after.txt`. saltests `659322 checks, 0 failed`.
  Every crafted image now opens without a crash, hang or process death: a bad boot sector or
  record 0 is refused with the existing message, a bad record is skipped, the rest lists; every
  END row exits 0 with no crash report and no stray window. CONTENT PASS for ntfs-base,
  ntfs-mix-kind, fat12-base, fat12-fat2, fat32-base and exfat-base (every deleted file restored
  byte-exact). Registry restored and identical in every run. NOT DRIVEN: raw volumes (admin
  rights; the same parsers) and the Connect dialog's image box (driven by 104, same route).

## Review

### Review 1 (refute-first agent, about 26 minutes)

Re-ran the after probe (PASS 93, FAIL 0, NOT DRIVEN 2, registry identical), saltests (659,276 / 0)
and the encoding guard; built 12 mutants of `salundeletedisk.h` against the feature's tests - every
one caught (FAIL rows, a hang or a guard-page access violation); enumerated the callers (every
`MFT[]` and `FAT[]` index, the exFAT FAT cache, the bitmap loaders, the copy / test / EFS buffers,
the LZNT1 and run-list equivalence on valid data) - no regression. No maintainer decisions.

- **MUST M1 (fixed):** the exFAT first pass jumps over a file entry's secondary count, so its end
  (`scanEnd`) could lie up to 255 entries past the directory buffer, and the second pass - bounded
  by `scanEnd` since this feature - then read past the heap block (main stopped at the buffer end).
  Reproduced by the reviewer with a model of both loops over a guard page. Fix: the first pass is
  now the header rule `SalExFatScanDirectory`, whose end is never past the buffer, used by
  `LoadDirectoryTree`. Test: saltests over a guarded directory with the file entry in the last
  slot (the second pass modelled as a read of every entry up to the end); negative control - the
  rule without its clamp ends saltests with an access violation (0xC0000005, run on this tree and
  reverted). Probe image `exfat-last-slot` added (listing, restore and content of the deleted file
  beside it; a heap over-read does not fault in the real process, so the saltest is the proof).
- **NOTE N1 (to the Inbox, severity 3):** an NTFS boot sector's sector count, not the image's real
  size, bounds the $MFT size and the bitmap: a small crafted image can still ask for a large
  allocation (a low-memory refusal or a slow fill, no corruption; main had no bound at all). A cap
  by the image size would refuse a truncated image that lists today - the maintainer's choice.
- **NOTE N2 (accepted, the spec's clarification):** a record with one damaged attribute is skipped
  whole, so a partly damaged deleted record main listed no longer appears.
- **NOTE N3 (accepted):** the FAT directory cap uses `SalExFatDirClusterLimit` - the rule is the same
  (256 MB of clusters, at most the volume's); only the name says exFAT.

### Review 2 (refute-first agent, about 15 minutes)

Re-ran saltests (659,286 / 0) and the probe (PASS 97, FAIL 0, NOT DRIVEN 2); confirmed the M1 fix
(the rule steps like the old first pass on valid directories; a negative control over a guard page
without the clamp faults); enumerated NTFS, FAT, exFAT, restore and bitmap callers - no other
regression.

- **MUST M2 (fixed):** `SalLznt1DecompressUnit` refused a unit whose compressed data ends one byte
  before the end of its last cluster (`srcLen - s < 2` -> -1), so `stream.h` wrote the raw LZNT1 bytes
  into the restored file (main decoded it: the reader's zeroed tail made that byte a 0 header) - about
  one unit in 4096 with 4 KB clusters. Fix: a single 0 byte left at the end ends the unit (the rest
  zeroed), and the unit ends when the output is full (what follows is slack; main read it as another
  chunk and failed). Tests: an all-literal chunk of 4093 bytes + the 0 byte (3,638 bytes out, the rest
  zero), a nonzero byte there = damaged, a full 16-chunk unit followed by slack bytes. Negative
  control: the old loop head fails 3 of them (run on this tree, reverted).
- **SHOULD S1 (fixed):** a small crafted exFAT image could make the tree loader allocate 256 MB for
  each of 200 nested directories (51 GB, not driven: reasoned from the code - a "before" run would
  load the maintainer's machine). Fix: (1) `CVolume::ImageBytes` (an image's real size) and
  `SalReadableClusters`: a directory is not read past the image's end, where nothing can be read;
  (2) each directory keeps only its scanned entries while its subdirectories load, and the path may
  hold at most 1 GB (`SALEXFAT_MAX_DIR_BYTES_HELD`, `SalExFatDirClusterBudget`) - a directory that
  would not fit is listed empty. Tests of both rules (the review's 200-level case: four 256 MB
  directories at most). Limits: a FAT-chain directory stops at its first cluster past a truncated
  image's end (a chain coming back into the image after it is not followed).
- **NOTE N4 (fixed):** the fix-log called `exfat-big-cluster` refused - it is the 512 KB-cluster image
  that hung before and lists now.
- **NOTE N5 (fixed, severity 1):** `OpenFAT` multiplied `FATLength` by the entries per sector in 32
  bits; now 64-bit, so its "more than 2^32 entries" check can fire.
- **Found while fixing S1 (fixed, same class as exFAT `dir-self`):** the FAT loader had no guard
  against a directory entry pointing to its own or an ancestor's cluster - every read of the cluster
  scheduled it again (phase 1, existing directories) and a deleted directory holding a deleted entry
  pointing to itself did the same in phase 2. New probe images `fat12-dir-self` and
  `fat12-deldir-self`: on the review-1 build both HANG (`probe/result_fat_dirself_before.txt`, OPEN
  and END FAIL). Fix: a `CSalVisitCounter` in `CFATSnapshot`; a directory scheduled more than
  `SALEXFAT_MAX_DIR_VISITS` (8) times is listed empty (the FAT32 root counts as visited). Limit: a
  ninth deleted entry pointing to the same freed directory is listed empty (the eight before show the
  same contents).

### Review 3 (refute-first agent, about 19 minutes)

No MUST. Re-ran saltests (659,311 / 0); compared the LZNT1 decoders on 40,000 NTFS-style units made
by `RtlCompressBuffer` (512 B - 4 KB clusters): with zeroed slack identical to main and byte-exact,
with garbage slack the new code decodes 5,348 units main got wrong (main right by luck in 14);
checked the exFAT shrink and `DirBytesHeld` on every return path, `chainEnd` against valid sets,
`ImageBytes` (0 for volumes), the FAT visit counter (`.`/`..` skipped first), every `FAT[]` and
`MFT[]` index and the copy buffers - no regression.

- **SHOULD (fixed, severity about 4):** the per-first-cluster visit limit still let a small image
  make the listing quadratic: directories starting at every cluster of one long chain, each read up
  to 8 times (the reviewer's model: 32 million directory cluster reads, 16.6 GB, from a 1.44 MB
  FAT12 image; not driven - it would exhaust the machine). Fix: one budget of directory clusters per
  listing, `SalDirClustersTotal` = 8 x the volume's clusters + 8 (a healthy volume's directories use
  each cluster once at most, so it is never met there): FAT `ScheduleDirectory` and the phase-2 read
  loop, and exFAT `LoadClusterChain`, take at most what is left (`SalDirClustersCap`); past it a
  directory is listed empty. The chain walks are capped by it too, so the work is linear. Test:
  the rule and the reviewer's model (8 x N + 8 clusters read instead of about 8 x N x N / 2).
- **NOTE N6 (fixed, existed before):** `CMFTSnapshot::Mark` (only with "Show empty directories" off)
  walked every path of a lattice of directories, each named in the next two (Fibonacci many). Fix:
  a record already marked returns at once (its parents are marked). Probe image `ntfs-mark-dag`
  (98 such directories), opened with the option off (the probe sets `Show Empty Dirs` = 0 for it and
  1 for every other image; the whole key is restored): before the fix HANG, OPEN and END FAIL
  (`probe/result_mark_dag_before.txt`, on the review-2 build).
- **NOTE N7 (recorded):** the exFAT second pass now stops where the first pass stopped, so deleted
  sets after an unknown entry type are no longer listed (main listed them while writing past
  `DirItems`) - a behaviour change of the spec's bound.

### Review 4 (refute-first agent, about 12 minutes)

No MUST. Re-ran saltests (659,315 / 0) and the probe rows of the new images (17 / 17); the
listing-wide budget hides no directory of a healthy volume (FAT phase 1 reads each directory cluster
once, phase 2 only free clusters, `ScanVacantClusters` is outside the budget); the `Mark` early
return is safe (only `Mark` writes the mark).

- **SHOULD S2 (fixed, a regression of this feature):** on a healthy exFAT volume a rename or a move
  leaves deleted entry sets pointing to the live directory; the per-first-cluster visit limit counted
  them, the counts multiplied down the tree (P with 2 leftovers, its child Q with 2: Q read 9 times),
  and the live path - read last - was listed empty, so `del:<image>\olddir\P\Q` answered "Path not
  found." (`{All Deleted Files}` still restored the file). Reproduced by the reviewer and here:
  probe image `exfat-renamed` (opened at that live path) on the review-3 build OPEN FAIL "Path not
  found." (`probe/result_renamed_before.txt`; the probe passed it at first, because a refusal counted
  as a pass - the images whose content is checked must now list). `fat12-renamed` (8 deleted entries
  pointing to the live SUB) passes before and after: FAT's `IgnoreEntry` drops a deleted directory
  whose cluster is in use. Fix: a cycle is now found by the path being loaded (`SalClusterOnPath`
  over `DirPath`, the first clusters of the directories from the root down); only reads through
  deleted entry sets are counted (at most 8 per first cluster); growth through live sets of a crafted
  image ends with the listing's directory cluster budget (review 3). The exFAT `dir-self` image (a
  deleted directory whose first cluster is the root's) is caught by the path.
- **NOTE N8 (fixed, severity 2):** with the early return of review 3, `Mark`'s depth cut of 200 could
  leave the ancestors of a deep directory unmarked (the file listed under a wrong path with "Show
  empty directories" off). `Mark` is now iterative (its own stack, each record marked once, no depth
  cut; the root is its own parent). Probe `ntfs-mark-dag` covers the lattice; the deep chain is
  reasoned.
- **NOTE N9 (fixed, severity 3, existed before):** FAT `AddToProgress` walked each entry's whole chain
  (many entries into one long chain: quadratic) - the walk is for the progress bar only and now never
  goes past what is left of the progress total (a healthy volume's existing chains add up to its used
  clusters); `EncodeExistingChain` ("Show existing files") encodes at most the clusters the file's
  size needs (a healthy chain has exactly those).

### Review 5 (refute-first agent, about 11 minutes)

saltests passed on its side (659,318 / 0). Confirmed sound: the `DirPath` bookkeeping (largest index
199 of 201, a refused call never writes), the iterative `Mark` (marks exactly what the recursion
marked, no depth cut), the FAT `EncodeExistingChain` and `AddToProgress` caps (never below what a
healthy chain needs; the progress walk only feeds the bar).

- **MUST M3 (fixed, a regression of review 4's fix):** with reads through live entry sets no longer
  counted, only the depth limit and the listing's budget bounded them, and the budget came from the
  boot sector's `ClusterCount`. A 10 MB image claiming 2^30 - 16 clusters, 40 directories each named
  twice (live sets) in the one before: 2^40 reads, the budget 8.6 billion - the reviewer's probe on
  ffeb498d: `exfat-live-dag` OPEN FAIL HANG at "Reading directories...", then "A problem has
  occurred" and the process ended by the probe (`probe/result_review5_dag_before.txt`, lines cut).
  Fix: the budget of both FAT and exFAT is `SalDirClustersTotal` of the clusters the medium really
  holds (`SalReadableClusters` of `CVolume::MediaBytes`: the image's size, or for a volume its
  length from `IOCTL_DISK_GET_LENGTH_INFO` - only the budget uses it, 0 when not known keeps the
  claim). saltests: the reviewer's numbers (20,352 readable clusters, 8 x 20,352 + 8 reads, the
  2^40 lattice ends there). Probe image `exfat-live-dag` (the reviewer's generator, plus one deleted
  file in the root): OPEN PASS listed, RESTORE PASS (81,399 copies of the leaf file - the bound is
  linear in the image, see N11), END PASS exit 0.
- **SHOULD S3 (fixed, a regression of review 4's fix):** the cap of 8 reads through deleted sets
  per first cluster counted every copy a rename leaves, and the copy at the real path was usually
  read last: P renamed twice holding Q renamed twice and then deleted - Q read 9 times, the real
  path refused, `olddir\P\Q` listed empty (no data lost: `{All Deleted Files}` still had the file).
  Reviewer's probe on ffeb498d: CONTENT FAIL missing `qdel.txt` (`probe/result_review5_qdel_before.txt`),
  the pre-489 build restored it. Fix: a directory's subdirectories reached through deleted sets are
  loaded after its live ones (a list of the pending deleted directories, loaded once the directory's
  entries are released; if the list cannot be allocated they load in place as before). The live path
  is read first, the copies after it under the cap. Probe image `exfat-renamed-qdel` (Q deleted,
  opened at `olddir\P\Q`): OPEN, RESTORE, CONTENT (1 / 1), END PASS; `exfat-renamed` still PASS.
- **NOTE N10 (fixed, severity 1):** when `Mark`'s stack could not grow, marking stopped and the
  unmarked directories were removed with "Show empty directories" off. Now the ancestors of the
  record that did not fit are marked through their first names, which needs no memory (each step
  marks a new record, so the walk ends). Not drivable (a failing `malloc`); reasoned; NTFS rows rerun.
- **NOTE N11 (accepted):** growth through live sets of a crafted image is bounded by 8 x the
  medium's clusters of reads - linear in the image, but large (the 10 MB lattice restores 81,399
  leaf copies in seconds). The same bound FAT has had since review 3; a healthy volume never reaches
  it (every cluster belongs to one directory at most).
- **NOTE N12 (fixed):** the fixture gap that let S3 through - `exfat-renamed-qdel` added, it must
  list and restore its file.

### Review 6 (refute-first agent, about 14 minutes)

No MUST. Confirmed sound: the review-5 deferral's bookkeeping (`DirPath`, `DirTreeDepth`,
`DirBytesHeld`, cancel, freeing), `MediaBytes` on every open path (image: the file size; NT volume:
`IOCTL_DISK_GET_LENGTH_INFO`, 0 keeps the claim; the Win9x path: 0), the budget never below what a
healthy FAT or exFAT volume needs (the FAT12/16 root is read with `ReadSectors`, outside the budget;
`FAT_FirstDataSec` is cluster 2's sector, the base `ReadClusters` uses), the `Mark` fallback ends.

- **SHOULD S4 (fixed, a regression of reviews 4 and 5):** any count of reads per exFAT directory
  hides a deleted folder's real path behind the copies renames and moves leave, whatever the order -
  without timestamps the real path cannot be told from a copy. The reviewer's healthy images:
  `exfat-moved8` (Q moved through 8 folders, now live at `M\B\Q`, holding a deleted folder X with a
  deleted file; opened at `M\B\Q\X`) CONTENT FAIL on review 4's and 5's plug-ins, PASS before 489;
  `exfat-deforder` (M holds deleted D, then live L; D holds deleted E, L holds 8 deleted sets of E;
  opened at `M\D\E`) PASS on review 4's plug-in, CONTENT FAIL on review 5's - its live-first order
  was the new cause (`probe/result_review6_before.txt`). No data lost: `{All Deleted Files}` had the
  file. Fix (the reviewer's second direction): the exFAT loader counts no reads at all - a directory is
  read along every path that reaches it (as before 489); cycles are found by the path
  (`SalClusterOnPath`, since review 4) and the depth limit; growth is bounded by the listing's
  budget of 8 x the medium's clusters (review 5) - a crafted image ends there (`exfat-live-dag`:
  81,399 records, seconds). (Corrected by review 7: a healthy volume's live tree never reaches it, but
  a deep tree with rename leftovers at every level can - see review 7, S2.)
  The review-5 deferral is reverted (it only mattered for the count). Both images are probe images now
  and must list and restore their file: PASS. FAT keeps its count: it drops a deleted directory whose
  cluster is in use before counting, so a live folder's rename copies never reach it (`fat12-renamed`)
  - a deleted folder's copies do (corrected by review 7, S1).
- **NOTE N13 (gone):** the deferral's pending list held `capacity` entries outside `DirBytesHeld` -
  the deferral is reverted.
- **NOTE N14 (accepted):** the saltests of review 5 check the arithmetic, not that the loaders call it;
  the exFAT call is covered by `exfat-live-dag` (it hangs without it), the FAT call by reading
  (`fat.h` `Update`, the same expression) - a FAT image claiming more clusters than it holds needs a
  FAT of that size, which a small crafted image cannot hold readable.
- **NOTE N15 (accepted):** in `Mark`'s low-memory fallback, records marked by the fallback may still
  be on the stack and are then skipped, so their other names' parents are not marked - only when a
  `malloc` of the stack failed; listing only.

### Review 7 (refute-first agent, about 18 minutes)

No MUST. The reviewer re-ran the probe (`-Only exfat-*,fat12-renamed,fat12-deldir-self`: PASS 55,
FAIL 0). Confirmed for 08a1ac85: no read escapes the budget (a call recurses only after a read of at
least one cluster, charged exactly; an empty or unusable chain has no entries; a budget of 0 gives
chains of 0), so the calls are at most budget x entries per cluster; a Release build opened 260
nested directories (1 and 3 live sets per level) - OPEN, RESTORE, CONTENT, END PASS (the main
thread's stack is 3 MB); memory stays linear in the image (review 5's N11).

All findings are severity 3 or lower, listing-only or older than 489, so by the run's rule (a round
with only severity 1-3 findings: no more fixing) they went to the Inbox; only the claims they proved
wrong were corrected (the comments of `SALEXFAT_MAX_DIR_VISITS` and `SalDirClustersTotal`, the exFAT
loader's comment, the review-6 text above).

- **SHOULD S1 (Inbox, severity 3):** FAT keeps its count of 8 reads per directory, and `IgnoreEntry`
  drops only deleted directories whose cluster is in use - a deleted folder's rename copies are all
  counted. Deleted D renamed twice holding deleted E renamed twice: E has 9 paths, the 9th is empty
  (reviewer's `fat12-delren1` CONTENT FAIL on HEAD, PASS on pre-489). No data lost.
- **SHOULD S2 (Inbox, severity 3):** a deep healthy exFAT tree with one rename leftover per level
  reads 2^d copies at depth d; depth-first order reads them before the live path, so the budget cuts
  the real path (reviewer's `exfat-deepren16`, 4 MB: "Path not found." on HEAD, PASS on pre-489;
  `exfat-deepren6` PASS on both). No data lost. Both in
  `undelete-hides-a-deleted-folder-behind-rename-copies` (the direction: FAT finds cycles by the
  ancestors; exFAT reads live entries first so the budget cuts copies).
- **NOTE N1 (older than 489, Debug only; in the same item's notes):** exFAT's trace path
  (`StrCat_s(tracePath, MAX_PATH, ...)`) asserts past about 86 short levels - the Debug probe cannot
  cover deep trees.
- **NOTE N2 (recorded):** review 6's healthy-volume reasoning holds only as "no worse than main"; main
  had no bound.
- **NOTE N3 (Inbox, severity 3, older than 489):** exFAT `EncodeClusterChain` walks a FAT-chained
  file's whole chain, bounded by the cluster count, not the file's size - many entries into one long
  chain are quadratic. Item `undelete-exfat-walks-a-whole-fat-chain-for-every-file`.
