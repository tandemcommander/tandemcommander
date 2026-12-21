# Data model - feature 523

## State
- `Name`: `cp1250-lpe1`, `cp1250-lpe0`, `utf8-lpe1`, `utf8-lpe0`
- `CodePage`: 1250 | 65001 (registry, then sandbox restart); `LongPathsEnabled`: 1 | 0
- Measured: `GetACP`, `GetOEMCP`, `RtlAreLongPathsEnabled` of the state script (recorded in `state.txt`)
- Order: cp1250-lpe1, cp1250-lpe0, (restart) utf8-lpe1, utf8-lpe0

## Manifest item (`_manifest.csv`, UTF-8 BOM, ASCII content)
- `Id` (E0001...), `Category`, `Kind` (File | Dir), `RelHex` (UTF-16 units of the path relative to the root,
  4 hex digits each), `RelEsc` (readable, `\uXXXX` for non-ASCII), `PathLen` (UTF-16 units of the full path
  under the generation root), `Utf8Bytes` (WTF-8 length), `Size`, `SHA256`, `Note`
- Verification statuses: OK, MISSING, TYPE_MISMATCH, SIZE_MISMATCH, HASH_MISMATCH, EXTRA, ENUM_ERROR, ERROR

## Test row (`results-<state>.jsonl`, one JSON object per line, UTF-8, non-ASCII escaped)
- `State`, `Test` (stable id, e.g. `copy_unicode`), `Op`, `Data`, `Verdict` (PASS | FAIL | KNOWN),
  `Reasons` (list: `crash: ...`, `missing: n`, `timeout`, `not started`, ...), `Crash` (events, dumps, reports,
  fatal windows), `Exit` (how the program ended), `Disk` (verification summary), `Dialogs` (texts of the
  windows met), `Notes`, `Sec`, `Known` (slug when KNOWN)

## Known failure (`known-failures.json`)
- list of `{ "test": id, "states": [names] or ["*"], "match": regex over the non-crash reasons, "slug": backlog
  slug, "why": text }`; never applies when the row has a crash reason.

## Run summary (`summary.txt` on the host)
- one line per row: `<state> <test> <verdict> <reasons>`; totals per state; exit code = FAIL count, 100+ when
  the run could not start (no sandbox, sandbox busy, build missing).
