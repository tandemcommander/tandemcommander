# Research - 481 ZIP member names

## R1 - Where the name is cleaned

- **Decision**: in `CZipCommon::ProcessName`, the one routine all seven consumers call (list.cpp
  listing, extract.cpp `FindFile` / `MatchFilesToMask`, common.cpp `MatchFiles` (panel extract and
  delete), del.cpp root count, add.cpp case-twin scan and overwrite matching).
- **Rationale**: the panel shows `ProcessName`'s output and every operation matches against it; cleaning
  anywhere else would make the shown name differ from the matched one (a member shown as `x\f` but
  stored as `x/../f` could not be deleted). Measured consumers: `grep -n ProcessName src/plugins/zip`
  (7 call sites, all listed).
- **Alternatives**: clean only in the listing and at extraction (the item's literal wording) - rejected,
  breaks delete / add identity (the item's Notes); clean only at extraction - the panel would show
  names that are never written.

## R2 - Identity and collisions

- **Decision**: no new identity code. Panel items carry the member's index (`CZIPFileData::ItemNumber`);
  `BSearchName` matches files by name **and** index, so delete / panel extract address only the selected
  member even when two share a cleaned name. Folders match by name (all members below), as before.
  Add / update: `SalZipMemberIs` against the cleaned name; several matching members -> one question each
  (feature 110's existing rule, a member deleted only once its replacement is stored).
- **Rationale**: 087's contract: "two entries that become the same name after cleaning: both extract,
  the usual overwrite prompt applies"; 089 made the 7z update replace the cleaned-name item - the same
  here. Measured before: delete of `CON` and of one of `a.` / `a_` worked by index (probe DEL rows).
- **Alternatives**: a "stored name preferred" rule like 089's `NameIsStoredName` - not needed, ZIP asks
  per member instead of choosing one.

## R3 - Buffer size, never cut

- **Decision**: `ZIP_NAME_BUFFER_SIZE = 3 * MAX_HEADER_SIZE` for every `ProcessName` output buffer;
  `SalZipCleanMemberName` needs `3 * (len + 1)` bytes: the cleaned name (at most
  `len + len/4 + 2 <= 2 * (len + 1)`: one `_` per device-name component of >= 3 bytes plus the separator,
  `_` for an empty name) and a scratch copy of the old pass's output at offset `2 * (len + 1)`.
- **Rationale**: 087's `SalArcCleanItemPath` cannot work in place (a device name grows); a malloc per
  member would add a failure path to a routine whose callers expect no failure. The existing cut of a
  legacy code-page name that grows past 64 KiB on conversion (pre-481) is left as is (spec Assumption).
- **Alternatives**: malloc scratch per call - failure path, slower; in-place cleaning with the first
  letter overwritten for device names (`CleanOneName`'s `overwriteWhenFull`) - names would differ from
  the 7-Zip plug-in's.

## R4 - The join check

- **Decision**: `SalZipMemberPathIsSafe(rel)` - true when `SalArcCleanItemPath(rel)` returns `rel`
  unchanged (heap buffer `2 * len + 2`; out of memory -> false, fail closed). Refusal:
  `ProcessError(IDS_ERRFORMAT, 0, name, PE_NORETRY | DialogFlags, &SkipAllDataErr)` - the existing
  "Incorrect data format." box with the member's name; Skip goes on, Cancel stops.
- **Rationale**: 087 cleans again at the join; here the name is already clean, so cleaning again would
  only matter if a future change bypassed `ProcessName` - and then a longer cleaned name would overrun
  the join buffer sized from `NameLen`. Refusing is the conservative answer (CLAUDE.md: refuse, never
  guess). No new UI string (no `.slt` refresh).
- **Alternatives**: a canonicalize-and-compare containment check (analysis recommendation 2) - the clean
  components (no `.`, `..`, `:`, separators inside) make an escape impossible; the check by rule is
  simpler and testable.

## R5 - Performance

- **Decision**: measure with a timing harness (`probe/timing481.cpp`) running the old pass and the new
  function over 100,000 realistic names, plus opening a 100,000-member archive in the program before /
  after (median of 5).
- **Rationale**: SC-006; the new function adds one copy and one linear pass per name.
