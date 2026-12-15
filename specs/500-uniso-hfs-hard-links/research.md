# Research - feature 500

## R1 How HFS+ stores a file hard link (TN1150, "Hard Links")

- Decision: a file record with `userInfo.fdType` = `hlnk` (0x686C6E6B), `fdCreator` = `hfs+`
  (0x6866732B) and both forks empty is a link; its link number is `permissions.special` (`iNodeNum`,
  bytes 44-47 of the file record, the record type first); the data is the file record named `iNode<n>`
  (decimal, as macOS writes it with `%d`) whose parent is the folder "<4 x U+0000>HFS+ Private Data" in
  the root.
- Rationale: TN1150 and the Linux `hfsplus` driver (`HFSP_HARDLINK_TYPE`, `HFSP_HFSPLUS_CREATOR`, the
  `iNode%d` name lookup) agree. Since Mac OS X 10.5 the iNode's CNID equals the link number as well, but
  the name is what both readers use, and it also covers older volumes.
- Alternatives: requiring `kHFSHasLinkChainBit` (0x20 in `flags`, 10.5+) or Linux's creation-date test -
  rejected: a record that looks like a link but has no iNode is handled fail-closed anyway, and the extra
  tests would let a genuine older link extract empty.
- A record of these type / creator with a non-empty fork is not a link (links have empty forks): listed
  as before.

## R2 Directory hard links

- Decision: a file record with `fdType` `fdrp`, `fdCreator` `MACS`, `kHFSHasLinkChainMask` (0x20 in the
  record's `flags`) and an empty data fork is a directory hard link (Mac OS X 10.5+, Time Machine; its
  folder `dir_<n>` in ".HFS+ Private Directory Data<CR>"). Corrected by review 1: macOS writes a 464-byte
  alias record into the link's resource fork (xnu `cat_createlink` / `cat_makealias`) so older systems see
  an alias, and tells a directory link from a Finder alias by the flag (`cat_lookupbykey`) - the first rule
  required both forks empty and never matched a Mac-made directory link.
  Not resolved: not listed, the listing marked incomplete; the directory data folder stays listed.
- Rationale: resolving would need each linked subtree listed under every link (Time Machine links one
  folder from many snapshots) - the listing maps one folder ID to one path. A Finder alias to a folder
  has the same type / creator but not the flag: aliases stay as they are (339 refuses their
  resource-only content).
- Alternatives: list the link as an empty folder (would extract as an empty folder counted as success -
  data loss with "Delete archive after unpacking"); resolve a single link by mapping `dir_<n>`'s ID to
  the link's path (wrong for the second link, depends on catalog order).

## R3 Where the reader can resolve a link

- Decision: in `CHFS::ListRecord`, swap the file record for the iNode's before the size / date /
  read-only are read and set `CFilePos::Extent` to the iNode's record index. `CHFS::UnpackFile` reads the
  record at `Extent` and needs no change; every extraction path (whole Unpack, Copy / View of a selected
  file) goes through it.
- The metadata folder's subtree: its folder ID added to 329's `CSalLeftOutIds` at the start of the
  listing - `Under` then skips every record below it silently (also a subfolder, also in 349's order,
  where a pending folder is taken through `ListRecord`).
- The metadata folder is found by the exact test of feature 332 (parent 2, the 21-unit name); the iNode
  index holds only records of 332's class FILE whose parent is that folder.

## R4 Test images

- No Mac-made image is available (WSL has no `hfsplus` writer). Seed by xorriso `-hfsplus` (as 332 / 349),
  records rewritten by `probe/img500.py` (rename a folder, re-sort the leaf records, set type / creator /
  special of an empty file record), the same re-laying code as 349's `img349.py`.
