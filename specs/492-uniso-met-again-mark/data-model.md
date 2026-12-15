# Data model - 492-uniso-met-again-mark

- **Visited set** (`std::set<unsigned long long>`, `CISO9660::Visited`): the `SalIsoFolderVisitKey(block,
  length)` pairs a walk met. The listing walk owns one; count walks run inside it share it and remove
  their own keys afterwards (`VisitedLog`); the fit walk owns another.
- **Walk kind**: listing (`FitCheck` FALSE) or quiet (`FitCheck` TRUE: fit walk, count walk).
- **Listing mark** (`CSalListingLeftOut::Incomplete`, `Image->ListingLeftOut`): set once; a whole unpack
  of a marked listing fails and "Delete archive after unpacking" keeps the image.

Rule (`SalIsoMetAgainMarks(quietWalk)`): a folder met again is listed empty in every walk; it marks the
listing only when the walk is not quiet.

| Walk | Folder met again | Listing marked |
|------|------------------|----------------|
| listing | listed empty (not descended) | yes (new) |
| fit (quiet) | not descended | no |
| count (quiet) | not descended | no |
