---
title: A .gz stored name over 64 KiB with a short last part after a backslash is refused
type: bug
status: open
severity: 1
area: archives
source: review:478
who: agent
created: 2026-12-14
updated: 2026-12-14
verified: -
effort: S
feature: -
related: [a-gz-file-whose-stored-name-is-too-long-for-windows-refuse]
depends-on: []
reason: -
---

# A .gz stored name over 64 KiB with a short last part after a backslash is refused

## Problem

Since feature 478 the TAR plug-in keeps only the last component of a .gz file's stored original name,
after the last `/` or `\`. The reader that collects the name (`gunzip.cpp`) still restarts its 64 KiB
cap only at `/`. A stored name of more than 64 KiB whose parts are separated by `\` and whose last part
is short (for example 1000 x (100 x `x` + `\`) + `ok.txt`) is therefore marked "too long", and the
stream is refused with the system's "(206)" text, although the name that would be used (`ok.txt`)
fits. It refuses too much; nothing is written outside the target.

## Evidence

Review 2 of feature 478, NOTE-A (`specs/478-gz-stored-name-escape/fix-log.md`, *Review*), by reading
at ae577a9c: `src/plugins/tar/gzip/gunzip.cpp` `CGZip` header reader (`GZ_NAME_MAX`, `len = 0;
tooLong = FALSE;` only for `src == '/'`); `src/plugins/tar/fileio.cpp` `CDecompressFile::SetOldName`
(`SalArcStoredFileNameU8` takes the part after the last `\` or `/`); `src/plugins/tar/untar.cpp`
`CArchive::GetStreamHeader` (refuses when `IsOldNameTooLong()`). Not measured: no such fixture was built.

## Expected

The cap and the too-long flag follow the part that is kept. A crafted name like the one above is listed
and extracted as `ok.txt`. A last part that is itself too long stays refused, as feature 260 decided.
Mind the code page: the raw bytes are cut before decoding, and in a DBCS code page `\` can be a trail
byte. Either restart the cap at `\` only for a UTF-8 name, or cap per decoded component.

## Notes

Severity 1: it needs a crafted stored name of more than 64 KiB, and the result is a refusal, not data
loss. Related decision: `a-gz-file-whose-stored-name-is-too-long-for-windows-refuse` (whether to fall
back to the archive's name) would also cover it.

## Log

- 2026-12-14 — created (source review:478)
- 2026-12-14 — moved to Next
