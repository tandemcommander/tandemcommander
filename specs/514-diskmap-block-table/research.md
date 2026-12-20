# Research: 514

## R1 - What fills the blocks

- Finding: not the scan but the layout: one `CCushion` (48 bytes) per non-empty file, one
  `CCushionDirectory` (88) per non-empty folder, one `CCushionRow` (56) per row. 1,000,000 equal files in
  one folder take 46 blocks, so 256 blocks end at about 5.5 million files. The layout runs on the
  window's thread after the scan and again at every resize and zoom.
- Decision: the fix belongs to the store and to `PrepareView`; the scan has its own allocations (R3).

## R2 - How a failure is reported

- Decision: `std::bad_alloc`, caught once per operation.
- Rationale: the upstream change throws it; the cushions are made by placement `new` deep in a
  recursion with no resource held on the way, so one catch replaces a check at every site ("every caller
  handles a NULL result" - there is no NULL result any more).
- Alternatives considered: NULL returns checked in `FillFiles` (three sites and every recursion level);
  a larger fixed array (only moves the limit).

## R3 - The scan

- Finding (harness, the n-th allocation fails): `CZFile` copies the name into an unchecked `malloc`;
  `TAutoDirectArray::Add` returns -1 and `PopulateDir` writes `At(-1)`; `new` ends the program; a path
  that could not be converted skips the folder without a word in the map.
- Decision: all of them throw; the thread procedure catches.

## R4 - The message

- Decision: in the window, the look of "File search cancelled...", one new string in free slot 47 of the
  bundle 32-47 (`IDS_DISKMAP_FIRST` moves from 48 to 47, so the localizer loads it).
- Alternatives considered: a message box (opens a loop of the window's thread, feature 143); the string at
  80 (a new bundle).
