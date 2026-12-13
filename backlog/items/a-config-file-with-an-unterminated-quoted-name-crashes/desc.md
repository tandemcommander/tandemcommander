---
title: A configuration file with an unterminated quoted value name crashes the import
type: bug
status: open
severity: 3
area: data-safety
source: analysis:2026_12_13
who: agent
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: S
feature: -
related: [a-refused-configuration-file-does-not-say-which-key-is]
depends-on: []
reason: -
---

# A configuration file with an unterminated quoted value name crashes the import

## Problem

reglib's `SeparateStr` returns NULL for a quoted value name without its closing quote or with an
unknown escape, and `Parse` dereferences the result without a check. A `config.reg` next to the
program or in %APPDATA% (or `-C`, or the portable edition's *Import Configuration*) with such a line
crashes the program during the in-memory parse - at every start while the file stays.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-053

Verified at 1c165131 by reading: `src/reglib/src/regparse.cpp:20-69` `SeparateStr` (returns NULL),
`:291-293` `Parse` (`s = SeparateStr(...); if (!*s)`), the other caller `:507-508` checks it.
Callers: `src/salamdr2.cpp:3133-3183` `ImportConfiguration` (start-up, `salamdr1.cpp:4472`),
`src/portstore.cpp:341-352`. Not the Registry Editor (it does not link reglib). The analysis's other
two claims (a 36-WCHAR read in `ConvertIfNeeded`, a value before any key) are not reproduced:
callers append a WCHAR NUL, and `CMemoryRegistry::SetValue` refuses a NULL key
(`reginmem.cpp:1017-1022`).

## Expected

A NULL from `SeparateStr` is a missing-quote parse error (the file is refused with the existing
message), as at `:507`; a saltests or reglib test with such a line.

## Notes

A NULL read is denial of service only; the file is the user's own configuration (whoever can write
%APPDATA% already owns the session).

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
