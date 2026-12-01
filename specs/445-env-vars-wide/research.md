# Research - 445 env-vars-wide

## R1 Where the text is rewritten

- Decision: both ends of the copy are code page: `GetEnvironmentStrings` (the ANSI block -
  `?` / best-fit for anything outside ACP 1250 on the measuring machine) and `SetEnvironmentVariable`
  (ANSI -> wide through the code page). The regeneration itself (`RegenerateUserEnvironment`, shell32)
  is wide: measured - a CJK user-registry variable (`TC445_REG`) arrives exact before the fix.
- Rationale: probe `env445_probe` before: CJK 90 `?`, `à` -> `a`, `Ω` / emoji -> `?`, a CJK name -> `?`.
- Alternatives: none - the wide API pair is what the item names.

## R2 Name comparison

- Decision: `CompareStringOrdinal(a, la, b, lb, TRUE)` on UTF-16 names.
- Rationale: Windows compares environment names case-insensitively with the NLS upper-case table
  (`RtlEqualUnicodeString(..., TRUE)` in `RtlSetEnvironmentVariable`); `CompareStringOrdinal` with
  `bIgnoreCase` uses the same operating-system upper-case table (the rule `SalNameOrderCompareCI` already
  relies on, feature 092). Being a total order it also serves the sort and the merge.
- Alternatives: `_wcsicmp` (CRT locale dependent), `CompareStringEx` linguistic (not the system's identity
  rule) - rejected.

## R3 The lookup bug

- Decision: replace `FindItemIndex` (`while (left < right)`, never checks the last candidate) by a standard
  binary search `while (left <= right)`.
- Rationale: at a refresh a remembered launcher-only variable that the user has since added to their
  environment must not be overwritten; with the old loop a present name is reported absent whenever the
  search narrows to one element (e.g. a 1-element array, or the first element of 2). Severity <= 5 (wrong
  value after a rare sequence), fixed here with a saltests negative control.

## R4 Container

- Decision: `std::vector<SalEnvEntry>` with `std::wstring` name and value in the header; the core already
  uses `std::vector` (`portstore.cpp`).
- Alternatives: keep `TDirectArray` + malloc'd buffers - not usable from a header tested by `saltests`
  without dragging core types in.
