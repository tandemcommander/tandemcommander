# Feature Specification: Undelete checks every on-disk NTFS, FAT and exFAT value before using it

**Feature Branch**: `489-undelete-disk-structures`
**Created**: 2026-12-14
**Status**: Draft
**Input**: User description: "Backlog item undelete-trusts-on-disk-ntfs-fat-and-exfat-structures - implement exactly what it describes." From backlog item undelete-trusts-on-disk-ntfs-fat-and-exfat-structures.

## Clarifications

### Session 2026-12-14

### Maintainer decisions

- The item has no `## Decisions` section: there are no maintainer decisions for this feature.

- Q: Which defects does the feature cover - only the sites the item's *Evidence* lists, or every on-disk value the plug-in's parsers use? → A: every index, offset and length the snapshot parsers and the stream reader take from the volume, as the item's *Expected* says ("Every index, offset and length read from the disk is checked before use"): the listed NTFS / FAT / exFAT sites, and the sites of the same class measured at a46564b5 - the NTFS parent reference (`IsValidRef`), the $MFT stream size, the boot sector's record size, a stream with both resident and non-resident data, the compression unit and the LZNT1 decompressor, FAT chain cycles and the FAT32 root cluster, the FAT12 loader's last entry, the exFAT directory item count, directory recursion, empty directories, reads past the FAT, and the bitmap loaders' buffer (autonomous run: item - *Expected*'s first sentence; one design and one mutation pass cover them).
- Q: What does the user see when a structure is damaged? → A: a damaged boot sector (sizes out of range, a FAT that cannot hold every cluster, the data area missing) refuses the volume with the existing box "Unrecognized volume type, ..." (`IDS_ERRORVOLUMETYPE`); a damaged first MFT record or $MFT size refuses it with the existing "Error reading MFT: the first record is damaged." (`IDS_MFTRECORDDAMAGED`); any other damaged MFT record is skipped (its file is not listed); a FAT / exFAT chain that loops or leaves the volume ends at its first repeated cluster, where it leaves the valid clusters, or after as many clusters as the volume holds; a damaged directory's contents are not listed. No new text (autonomous run: item - "skips the record or refuses the volume with the existing damaged-volume message"; conservative - no UI string changes, no translation refresh).
- Q: Which limits are used where the item names none? → A: the file-system specifications' own: NTFS sector 256..4096 bytes (power of two), record 256 B..64 KB, compression unit at most 4 (16 clusters - the only value NTFS writes); FAT sector 128..4096 bytes (power of two); exFAT sector 2^9..2^12, cluster at most 32 MB, directory at most 256 MB; a directory tree at most 200 levels deep (the NTFS parser's existing limit) (autonomous run: conservative - nothing a real volume holds is refused).
- Q: An attribute record whose chain runs to the record's end without an end marker? → A: the walk ends there as before (what was read is kept); an attribute that does not fit is a damaged record (autonomous run: conservative - existing behaviour for every case the item does not name).
- Q: A stream with both a resident and a non-resident data attribute (never written by NTFS)? → A: the stream keeps the kind of its first attribute; an attribute of the other kind is ignored (autonomous run: conservative - the restore never reads past the resident copy).
- Q: When a FAT or exFAT cluster chain loops back on itself, should the plug-in read each cluster of the loop once, or keep reading until it has read as many clusters as the volume holds? → A: each cluster once - a chain ends at its first repeated cluster (the clusters before the repeat are used), and never after more clusters than the volume holds (autonomous run: recommended - with only the cap, a directory whose chain points to itself would be listed thousands of times).

## User Scenarios & Testing *(mandatory)*

### User Story 1 - Opening a crafted NTFS image never crashes or hangs the program (Priority: P1)

A user opens a disk image in Undelete (Connect dialog, or a `del:` path; any existing file is taken as
an image). The image's MFT holds a record whose base-record number, parent reference, attribute
offsets or lengths, update-sequence array or data-run fields are out of range, or its boot sector
declares an impossible record size, or the $MFT is empty. Today the program ends with an access
violation, a heap-check failure or hangs (measured at a46564b5). Now the damaged record is skipped
or the volume is refused with an existing message, and the program keeps running.

**Why this priority**: memory corruption from a file the user opened; on a raw volume the program runs elevated.

**Independent Test**: the probe opens each mutated NTFS image; the program answers, no fatal window, the listing opens or a message refuses it.

**Acceptance Scenarios**:

1. **Given** an image whose deleted record has BaseRecord 0x7FFFFFF0, **When** opened, **Then** the listing opens without that record and the program keeps running.
2. **Given** an attribute of Length 0, a FirstAttrOffset at the record's end, a data-runs offset past the attribute, a resident value of 0x7FFFFF00 bytes, a name past the attribute, a $FILE_NAME length past its value or an UpdateOffset 0xFFF0, **When** opened, **Then** that record is skipped and the others are listed.
3. **Given** a $FILE_NAME parent reference of 0x7FFFFFF0, **When** opened, **Then** the file is listed in a virtual "Directory" folder as any file whose parent is unknown.
4. **Given** a boot sector record size of -128 or +127 clusters, or an $MFT of size 0, **When** opened, **Then** the volume is refused with an existing box.
5. **Given** the well-formed image, **When** opened and restored, **Then** its three deleted files are restored with their contents.

---

### User Story 2 - Restoring from a crafted NTFS image reads only what the record holds (Priority: P1)

A record holds a resident data stream followed by a non-resident attribute of the same stream, a
compression unit of 255, or a data run whose fields are wider than 8 bytes; or a compressed unit's
chunks claim more than the buffer holds. Today the restore copies heap memory into the restored file,
crashes, or computes with undefined shifts. Now the restore reads only the record's data and stops
with the existing read error where the data is damaged.

**Why this priority**: heap disclosure into a written file and crashes on restore.

**Independent Test**: the probe restores {All Deleted Files} of the mix-kind, cu-255 and runs-wide images; the program keeps running; the mix-kind file holds exactly its resident content.

**Acceptance Scenarios**:

1. **Given** the mix-kind image, **When** restored, **Then** the file holds its 70 resident bytes, nothing more.
2. **Given** the cu-255 or runs-wide image, **When** opened and restored, **Then** the damaged record is skipped or its restore reports an error; the program keeps running.

---

### User Story 3 - Crafted FAT volumes are refused or read inside the FAT (Priority: P1)

A FAT image's boot sector declares a FAT too small for its clusters, fewer sectors than its reserved,
FAT and root areas, or a FAT32 root cluster outside the volume; or a directory's cluster chain points
to itself. Also a well-formed FAT12 volume whose FAT has 2, 5 or 8 sectors (a 360 KB floppy) made the
loader write one entry past the FAT array. Today: heap corruption, crashes or hangs. Now the volume is
refused with the existing box, chains end, and the FAT array holds every entry the loader writes.

**Why this priority**: heap writes from untrusted media.

**Independent Test**: the probe opens each FAT image; the well-formed ones (including the 2-sector FAT) restore their deleted files.

**Acceptance Scenarios**:

1. **Given** a FAT of 1 sector for 2847 clusters, or total sectors below the overhead, or a FAT32 RootClus of 0x0FFFFFF0, **When** opened, **Then** a box refuses the volume.
2. **Given** a subdirectory whose FAT entry points to itself, **When** opened, **Then** the listing opens (the directory read once), the program responds.
3. **Given** the 360 KB-style FAT12 image (FAT of 2 sectors), **When** opened and restored, **Then** its deleted files are restored and no heap check fails.

---

### User Story 4 - Crafted exFAT volumes are refused or read inside their structures (Priority: P1)

An exFAT image whose root chain loops, whose directory holds an unknown entry before more file sets,
whose deleted directory points to its parent's cluster or has size 0, whose cluster or sector
exponents are out of range, whose FAT is shorter than its clusters, whose root cluster lies outside
the heap, or whose clusters are 512 KB. Today: hangs, heap writes past the directory item array,
endless recursion. Now each is refused, capped or skipped.

**Why this priority**: heap writes and hangs from untrusted media.

**Independent Test**: the probe opens each exFAT image; the well-formed one restores its deleted files.

**Acceptance Scenarios**:

1. **Given** a root chain cycle, **When** opened, **Then** the listing opens (the root's cluster read once), the program responds.
2. **Given** a directory with an unknown entry followed by three file sets, **When** opened, **Then** the listing opens without writing past the directory's item array.
3. **Given** a deleted directory whose first cluster is the root's, **When** opened, **Then** the recursion stops (at most 200 levels) and the program keeps running.
4. **Given** SectorsPerClusterExp 40, a 1-sector FAT for 8064 clusters, or a root cluster 0xFFFFFF00, **When** opened, **Then** a box refuses the volume.
5. **Given** 512 KB clusters, **When** opened, **Then** the cluster bitmap is read and the listing opens.

### Edge Cases

- A record whose attributes fill it exactly without an end marker is read as before.
- A compression unit of 0 or 4 is accepted; a data run field of 0 bytes is the value 0, of 9..15 bytes a damaged run.
- A FAT whose entry count equals the cluster count + 2 is accepted; one entry fewer is refused.
- A FAT12 FAT of any sector count fills the array without writing past it.
- An exFAT directory of exactly 256 MB is accepted; a contiguous directory ending exactly at the last cluster is accepted.
- An NTFS sector size of 512 or 4096 and a record of 1 KB or 4 KB (the real values) are accepted.

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: Opening a volume or image MUST refuse, with the existing "Unrecognized volume type" box, an NTFS boot sector whose sector size is not a power of two of 256..4096 bytes or whose MFT record size is outside 256 B..64 KB (or not a whole number of sectors); a FAT boot sector whose sector size is not a power of two of 128..4096, whose total sectors do not exceed the reserved + FAT + root sectors, whose FAT holds fewer entries than the cluster count + 2, or (FAT32) whose root cluster is not one of its clusters; an exFAT boot sector whose sector exponent is outside 9..12, whose cluster exceeds 32 MB, whose FAT holds fewer entries than the cluster count + 2 or whose root cluster lies outside the heap.
- **FR-002**: The MFT reader MUST refuse the volume with "Error reading MFT: the first record is damaged." when the $MFT stream holds less than one record or more bytes than the volume, and MUST read only whole records inside its buffer.
- **FR-003**: An MFT record MUST be skipped (not listed, the scan goes on) when its update-sequence array does not lie inside the record, its base-record number is not below the MFT item count, or any attribute is damaged: header (24 resident / 64 non-resident bytes) longer than its Length, Length past the record, name past the attribute, resident value past the attribute, data runs starting past the attribute, compression unit above 4, or a resident $STANDARD_INFORMATION / $FILE_NAME (with its name) / $VOLUME_INFORMATION value shorter than what is read. Record 0 damaged refuses the volume (FR-002's message).
- **FR-004**: A parent reference MUST be used as an MFT index only when it is below the MFT item count; otherwise the file goes to a virtual folder as for any unknown parent.
- **FR-005**: A data stream MUST keep the kind (resident / non-resident) of its first attribute; a later attribute of the other kind is ignored.
- **FR-006**: Data-run fields wider than 8 bytes MUST make the runs damaged (the existing read error); a 0-byte field is 0; the signed value never shifts by 64 or more.
- **FR-007**: The LZNT1 decompressor MUST never read past the unit's input or write past the unit buffer; a chunk gives at most 4096 bytes; a damaged unit returns the raw data as before.
- **FR-008**: The FAT array MUST hold every entry the loader writes and at least the cluster count + 2 entries; chain walks (progress count, directory scheduling, existing files' chains) MUST end at the first repeated cluster (each cluster of a chain used once), after at most the cluster count of steps, and never index outside the valid clusters.
- **FR-009**: exFAT: a FAT entry outside the FAT MUST read as a chain end; a chain MUST end at its first repeated cluster and be capped at the clusters one directory can hold (256 MB, at most the cluster count); a contiguous directory MUST start and end inside the heap and hold at least one cluster, else it is not read; the second pass over a directory MUST never add more items than the first counted; directory recursion MUST stop at 200 levels; file chains encoded for restore MUST end at the first repeated cluster and after at most the cluster count of steps.
- **FR-010**: The NTFS and exFAT cluster-bitmap loaders MUST read at least one cluster per step whatever the cluster size, and never take more bitmap bytes than the volume's clusters need.
- **FR-011**: The decisions of FR-001 to FR-009 MUST be pure functions in a header under `src/common/` with `saltests` checks (boundaries, wraps, huge values, cycles).
- **FR-012**: Well-formed NTFS, FAT12 (2- and 9-sector FAT), FAT32 and exFAT images MUST list and restore their deleted files as before.
- **FR-013**: A mutation pass (probe `undel489_probe.ps1` with `make_images489.py`) MUST cover every row above.

### Key Entities

- **Boot sector**: the volume's sizes (sector, cluster, MFT record / FAT / heap layout).
- **MFT record**: header, update-sequence array, attribute chain (header, name, resident value or data runs).
- **FAT / exFAT FAT**: one entry per cluster; chains of clusters.
- **exFAT directory**: entry sets (file, stream extension, names) in a cluster chain.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Every mutated image of the probe ends with the program running, no fatal window and no crash report (before: crashes, heap-check failures and hangs - see fix-log).
- **SC-002**: The well-formed images restore every expected deleted file with its exact content; the mix-kind file holds only its resident bytes.
- **SC-003**: `saltests` passes with the new checks; the encoding guard and the build pass.

## Assumptions

- Assumption (autonomous run): no real NTFS, FAT or exFAT volume has a value the new limits refuse (they are the specifications' limits); NTFS volumes with clusters over 64 KB (sectors-per-cluster byte above 0x80, which the plug-in never decoded) are read as before - they were never supported.
- Assumption (autonomous run): every message is an existing string - no translation refresh is needed.
- Assumption (autonomous run): raw volumes (admin rights) take the same parsers as images; the probe drives images only.
