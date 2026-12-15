# Feature Specification: ISO plug-in - HFS+ hard links extract with their data

**Feature Branch**: `500-uniso-hfs-hard-links`  
**Created**: 2026-12-15  
**Status**: Draft  
**Input**: Backlog item `iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data` - "ISO plug-in: HFS+ hard links extract as empty files, their data under iNode names". From backlog item iso-plug-in-hfs-hard-links-extract-as-empty-files-their-data.

## Background

macOS stores a hard-linked file of an HFS+ volume (Apple TN1150, *Hard Links*) as a *link* file record
(file type `hlnk`, creator `hfs+`, empty forks, the link number in the record's permissions *special*
field) under each of its names; the file's data is the file `iNode<n>` inside the metadata folder
"<4 x U+0000>HFS+ Private Data" in the volume's root. Since Mac OS X 10.5 a hard-linked *folder* is a file
record of type `fdrp`, creator `MACS`, with the link-chain flag (`kHFSHasLinkChainMask`) and an empty data
fork - macOS writes a 464-byte alias record into its resource fork - whose folder is `dir_<n>` inside the
root folder ".HFS+ Private Directory Data<CR>".

Measured at `b84392b0` (crafted image: xorriso `-hfsplus` seed in WSL, records rewritten by a new script
`img500.py`; probe `iso500_probe.ps1`, Unpack with "Delete archive after unpacking"):

- two hard links to `iNode101` (data `LINKED`) extract as **empty** files under their names;
- `iNode101` extracts at the root of `HFS (TC500)` (the metadata folder is not listed, so its contents
  land at the HFS+ root);
- a hard link whose `iNode<n>` is not in the image extracts empty, and the image is deleted;
- a directory hard link extracts as an empty file; the image is deleted in every case.

## User Scenarios & Testing *(mandatory)*

### User Story 1 - A hard-linked file extracts with its data (Priority: P1)

A user opens a disc image whose HFS+ part holds hard-linked files (made on a Mac) and copies or unpacks
them. Each name of the file shows the file's real size and extracts with the file's real content.

**Why this priority**: today the user gets empty files where their data should be, and with "Delete
archive after unpacking" the image is gone - the item's main point.

**Independent Test**: Unpack the crafted `hfs_link.iso`: both names hold `LINKED`; the image is deleted
(the unpack is complete).

**Acceptance Scenarios**:

1. **Given** an HFS+ part with two hard links `a/link1.txt` and `b/link2.txt` to one file, **When** the
   user unpacks the whole image, **Then** both files hold the file's data and the panel showed the data's
   size for both.
2. **Given** the same image, **When** the user unpacks only `a/link1.txt`, **Then** it holds the data.
3. **Given** a hard link whose file is HFS+ compressed or held only in its resource fork, **When** it is
   unpacked, **Then** the existing refusal of feature 339 applies to it (no empty file counted as
   extracted).

---

### User Story 2 - No unexplained metadata files (Priority: P1)

The metadata folder's `iNode<n>` files (and anything else inside that folder) are not listed as user
files: they no longer appear at the root of `HFS (...)`.

**Why this priority**: the same defect; the iNode files are the visible half of it.

**Independent Test**: Unpack `hfs_link.iso`: no `iNode101` anywhere in the target.

**Acceptance Scenarios**:

1. **Given** the metadata folder "<4 x U+0000>HFS+ Private Data" with `iNode101` in the root, **When** the
   image is listed, **Then** `iNode101` is listed nowhere.

---

### User Story 3 - A hard link without its data is never taken as extracted (Priority: P2)

A hard link whose `iNode<n>` file is not in the image (a damaged catalog) is not extracted as an empty
file; the listing is marked incomplete so a whole unpack fails and "Delete archive after unpacking" keeps
the image.

**Independent Test**: Unpack `hfs_nolink.iso`: `link1.txt` is not extracted, `link2.txt` holds `LINKED`,
the image is kept.

**Acceptance Scenarios**:

1. **Given** a hard link to `iNode103` that does not exist, **When** the user unpacks the whole image
   with "Delete archive after unpacking", **Then** that link is not written, the rest is, and the image
   is kept.

---

### User Story 4 - A directory hard link is reported, not extracted empty (Priority: P3)

A directory hard link is not resolved (see Clarifications): it is not listed as an empty file; the
listing is marked incomplete (a whole unpack fails, the image is kept); the folder ".HFS+ Private
Directory Data<CR>" stays listed as before, so the linked folder's data is still reachable as
`dir_<n>`.

**Independent Test**: Unpack `hfs_dirlink.iso`: no `c/dlink` file, `.HFS+ Private Directory
Data_/dir_7/in.txt` extracted, the image kept.

**Acceptance Scenarios**:

1. **Given** a directory hard link `c/dlink` to `dir_7`, **When** the user unpacks the whole image with
   "Delete archive after unpacking", **Then** no empty file `c/dlink` is written and the image is kept.

### Edge Cases

- A file record of type `hlnk` / creator `hfs+` whose data fork or resource fork is not empty is not a
  hard link (TN1150's link records have empty forks): listed and extracted as before.
- A file record of type `fdrp` / creator `MACS` without the link-chain flag is a Finder alias, not a
  directory hard link: listed as before (feature 339 refuses its resource-only content). A directory
  hard link carries the flag and its alias record in the resource fork (review 1).
- Two `iNode<n>` files with the same number (damaged): the first in catalog order is used.
- An `iNode<n>` record that is damaged (feature 332's class) is not used: the link counts as without its
  data (User Story 3); the damaged record marks the listing incomplete anyway.
- A folder inside the metadata folder (not made by macOS): left out with its contents (not listed at the
  root).
- The metadata folder is recognised only as feature 332 recognises it (exact name, in the root).
- A volume with hard links but no metadata folder: every link counts as without its data.
- Two names of one file are two extractions of the same data (two independent files on Windows).

## Requirements *(mandatory)*

### Functional Requirements

- **FR-001**: A file hard link (file record, type `hlnk`, creator `hfs+`, both forks empty) MUST be
  listed under its own name and folder with the size, modification date and read-only state of its
  `iNode<n>` file record, where `n` is the link's iNode number (permissions *special* field).
- **FR-002**: Extracting a file hard link MUST write the data of its `iNode<n>` file (including feature
  339's refusal when that file's content is not in its data fork, and feature 338's tally) - on every way
  a listed file leaves the image (Unpack, Copy, View).
- **FR-003**: The contents of the metadata folder "<4 x U+0000>HFS+ Private Data" (as recognised by
  feature 332) MUST NOT be listed, at the root or anywhere, nor its subfolders' contents.
- **FR-004**: A file hard link whose `iNode<n>` file record is not found among the metadata folder's
  intact file records MUST NOT be listed and MUST mark the listing incomplete (a whole unpack fails, the
  image is kept), without a message (as feature 332's damaged records).
- **FR-005**: A directory hard link (file record, type `fdrp`, creator `MACS`, the link-chain flag 0x20 in
  its flags, an empty data fork; its resource fork holds an alias record) MUST NOT
  be listed as a file and MUST mark the listing incomplete, without a message. The folder ".HFS+ Private
  Directory Data<CR>" stays listed as before.
- **FR-006**: The rule that recognises link records, reads the link number and matches an `iNode<n>`
  name MUST be a pure, tested rule in `src/common/` (`saltests` checks).
- **FR-007**: Every other record keeps its behaviour (features 322, 327, 329, 332, 338, 339, 349); no UI
  string is added or changed.

### Key Entities

- **Link record**: a file record that names a hard-linked file or folder; carries the link number.
- **iNode file**: `iNode<n>` in the metadata folder; the hard-linked file's data and attributes.
- **Metadata folder**: "<4 x U+0000>HFS+ Private Data" in the root; holds the iNode files.

## Success Criteria *(mandatory)*

### Measurable Outcomes

- **SC-001**: Unpacking the crafted hard-link image gives both names the linked data (2 of 2, before 0 of
  2) and no `iNode` file (before 1).
- **SC-002**: A hard link without its data and a directory hard link keep the image under "Delete
  archive after unpacking" (2 of 2 rows, before 0).
- **SC-003**: The control image without links unpacks exactly as before (every file, image deleted);
  the probes of features 332, 339 and 349 pass unchanged.

## Clarifications

### Session 2026-12-15

- Q: Directory hard links - resolve them (list each link as a folder with the linked folder's contents)
  or report them? → A: Report: not listed as an empty file, the listing marked incomplete (a whole
  unpack fails, the image is kept), no message; the directory data folder stays listed, so the data is
  reachable as `dir_<n>`. Resolving needs every linked subtree listed once per link (Time Machine links
  one folder from many places) - a different listing model; only Time Machine makes them, they are not
  expected on disc images. (autonomous run: conservative)
- Q: How is a missing `iNode<n>` handled - list the link as an empty file, or leave it out? → A: Left
  out and the listing marked incomplete, as feature 332's damaged records: an empty file must never
  count as the extracted data. (autonomous run: conservative)
- Q: Should the metadata folder's iNode files be listed under an explanatory name instead? → A: No -
  not listed; their data is reachable through the links (the item allows either). An iNode no link
  names is metadata macOS deletes or keeps for an open-unlinked file, not a user file. (autonomous run:
  item)
- Q: Whose attributes does a link show - the link record's or the iNode's? → A: The iNode's (size,
  date, read-only), as macOS shows a hard link. (autonomous run: conservative)
- Q: Does a link extract with its data on every way out of the image (Unpack, Copy from the panel, View,
  a single selected file), or only on a whole Unpack? → A: Every way - they all extract a listed entry
  from the record the listing named for it; the probe drives the whole Unpack. (autonomous run:
  recommended)

### Maintainer decisions

The item has no `## Decisions` section - none.

## Assumptions

- Assumption (autonomous run): no Mac-made image is available; the crafted records follow TN1150 (link
  number in permissions *special*, `iNode<decimal n>`); a check with a Mac-made image is owed to a
  person (release checklist).
- Assumption (autonomous run): a file hard link is recognised by type, creator and both forks empty (the
  `kHFSHasLinkChainBit` flag not required); a directory hard link by type, creator, the flag and an empty
  data fork (its resource fork holds the alias record; review 1). xnu's creation-date test (a link's
  creation date equals the metadata folder's) is not used (review 2's note): a genuine link with another
  date would then extract empty and count as extracted, while a user file typed `hlnk` / `hfs+` by hand
  without an iNode of its number is left out and keeps the image - the rule errs on the side that keeps
  the image.
