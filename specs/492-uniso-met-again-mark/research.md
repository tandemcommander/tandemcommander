# Research - 492-uniso-met-again-mark

## R1 - Which walks share the ISO 9660 visited set?

- Decision: only the listing walk (`CISO9660::ListDirectory`, `FitCheck` FALSE) marks a folder met again.
- Rationale: `ListDirectoryRe` serves three walks - the fit walk (`FitCheck` TRUE, its own `fitVisited`
  set), the listing walk (its own `visited` set) and the Rock Ridge count walks of `CountUnder`
  (`FitCheck` TRUE, sharing the listing walk's set; they take their own keys out again via
  `VisitedLog`). A count walk meets the folders the listing walk met already by design (328: "the
  directories the walk it is part of met already stay empty here too"), so a mark there would fail
  unpacks of good images; the fit walk walks the same tree the listing walk walks after it. The reader
  already uses `if (!FitCheck) Image->ListingLeftOut.SetIncomplete();` for its other quiet-walk-aware
  marks (out of memory in a chain, a chain not listed) - the same convention.
- Alternatives considered: a separate "listing walk" flag (more state for the same meaning); marking in
  every walk (fails good unpacks through count walks - rejected).

## R2 - Can a well-formed image meet a folder again?

- Decision: no; nothing to guard beyond the walk kind.
- Rationale: "." and ".." records are skipped before descent (identifier byte 0x00 / 0x01; Joliet
  identifier length 1). Rock Ridge relocated folders: the `CL` placeholder is a file record, the
  relocated directory is walked once under `RR_MOVED`. Each volume's listing walk has its own set.
  Proven by the regression runs of 328 (genisoimage / xorriso trees) and 400.
- Alternatives considered: none.

## R3 - What does the user see?

- Decision: no box; the folder is listed empty as before; a whole unpack fails silently as for the UDF /
  Xbox rows XD-HLINK / UD-HLINK of 400 (no window, the image kept).
- Rationale: `uniso.cpp` `UnpackWholeArchive` returns FALSE when `pd->ListingLeftOut`; with
  `ListingLeftOut.Count == 0` no report is shown (`ReportListingLeftOut` only for counted entries).

## R4 - Loops

- Decision: unchanged - the set and the key (block, length; 401) are untouched; only the return path
  of a met-again folder sets a flag.
