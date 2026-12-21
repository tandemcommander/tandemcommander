---
title: Other archive plug-ins read legacy names as UTF-8 under the Beta UTF-8 setting
type: bug
status: new
severity: 4
area: archives
source: leftover:523
who: agent
created: 2026-12-21
updated: 2026-12-21
verified: -
effort: M
feature: -
related: [lossy-code-page-fallbacks-for-icons-shares-and-streams]
depends-on: []
reason: -
---

# Other archive plug-ins read legacy names as UTF-8 under the Beta UTF-8 setting

## Problem

With the Windows setting "Beta: Use Unicode UTF-8 for worldwide language support" the system's ANSI and
OEM code pages are both UTF-8. An archive that stores names in a legacy code page (an old TAR, CAB, ISO
9660 8-bit name, a MIME attachment name without a charset, an old RAR without Unicode names) then shows
and unpacks every non-ASCII letter as U+FFFD, and names that differ only in such letters become one name.
Feature 523 fixed this for ZIP; the other archive plug-ins still read such names in the system code page.

## Evidence

- Measured for ZIP by the regression suite of feature 523 (`tools/regression`, row `unpack_legacy_cp852`,
  states `utf8-lpe1` / `utf8-lpe0`): a CP852 archive unpacked as `\uFFFDlu\uFFFDou\uFFFDk\uFFFD k\uFFFD\uFFFD.txt`;
  fixed there by `SplLegacyNameCodePage` (`src/plugins/shared/spllegacycp.h`, saltests `TestLegacyCp523`).
- Not measured, the same pattern in the code at 523: `src/plugins/tar/tardll.cpp` (`ConvertNameToU8`,
  `MultiByteToWideChar(CP_ACP, ...)`), `src/plugins/uncab/uncab.cpp` (`MultiByteToWideChar(CP_ACP, ...)` for a
  name without `_A_NAME_IS_UTF`), `src/plugins/uniso/uniso.cpp` (`EnsureU8Name`, `CP_ACP`),
  `src/plugins/unmime/parser.cpp` (`CP_ACP`), `src/plugins/unrar/unrar.cpp` (`CP_OEMCP` for an old name).
  The regression suite has no legacy archive of these formats yet.

## Expected

Under the UTF-8 code pages each of these plug-ins reads a legacy name that is not UTF-8 in the system
locale's legacy code page (`SplLegacyNameCodePage`), as ZIP does since 523; valid UTF-8 names stay as they
are. The regression suite gets a legacy sample of each format (its `make_testdata.ps1`), so a row shows it
in the UTF-8 states.

## Log

- 2026-12-21 — created (source leftover:523)
