---
title: A custom unpacker that names the archive by $(ArchiveFileName) unpacks nothing
type: bug
status: in-progress
severity: 5
area: archives
source: review:554
who: agent
created: 2026-12-26
updated: 2026-12-26
verified: 2026-12-26 28cbc3956
effort: S
feature: 555
related: []
depends-on: []
reason: -
---

# A custom unpacker that names the archive by $(ArchiveFileName) unpacks nothing

## Problem

An external unpacker added in the settings whose command does not name `$(TargetPath)` and gives the archive by its bare name (`$(ArchiveFileName)`, `$(ArchiveDOSFileName)`) no longer unpacks when the Unpack dialog is confirmed as it opens (an empty target = the folder of the archive). The user gets "External program ... has returned an error: Exit code 1" and no file. It worked before feature 554: a regression, on `main`, in no released version.

## Evidence

Independent verification of feature 554 at 5451dded9, Debug, hidden desktop, against a build of 731b3b2a9: `tar.exe -xf "$(ArchiveFileName)"`, an unmarked archive, the target field left empty. Before: 3 of 3 files, no window. After: 0 files, exit code 1.

`CUnpackerConfig::ExecuteUnpacker` (`src/packers.cpp`, about lines 1486-1492 at 5451dded9): since 554 a command that does not name its target (`SalUnpackCommandNamesTarget`, `src/common/sallonglimits.h`) runs in the temporary folder of the unpack, where the bare name of the archive is not found. The menu of the settings page offers `$(ArchiveFileName)` (`src/pack3.cpp`), so such a command is easy to make. No row of `specs/554-mark-of-the-web/probe/motw554_probe.ps1` uses it (all use `$(ArchiveFullName)`); `CHANGELOG.md` does not name it.

## Expected

Every custom unpacker that worked before feature 554 works again: with `$(ArchiveFileName)` and `$(ArchiveDOSFileName)`, with the target left empty and with the archive's own folder typed in. What 554 brought stays: files from a marked archive get its mark, existing files are asked about, a target of 247 to 258 characters works for a command that names it.

Checked by new rows of the 554 probe (this case with a marked and an unmarked archive, an existing file, a program that ends with an error), run on the build before 554, before the fix and after it; by a table of every variable the page offers against an empty, the same and another target; by the older probes of the area (204, 176, 153, 113, 524, 093 command line); and by an independent review that looks for further differences from 731b3b2a9 in `ExecuteUnpacker`.

A limit written into `CHANGELOG.md` is not a repair. Two more differences from 731b3b2a9 belong to this item, for a command that does not name its target:

- a program that ends with a non-zero exit code (many do so for a mere warning) left what it had unpacked in the target; since 554 nothing is kept (measured: 3 files before, 0 after). The files are to be kept again, marked, and an existing file is still never replaced without the question;
- a 7-Zip command without the variable and a target of 247 to 258 characters is refused since 554 (`CHANGELOG.md`): it has to work wherever it worked before.

The limits in `CHANGELOG.md` that are no longer true are removed.

## Decisions

- Everything has to be repaired and working (the maintainer's words on this regression: "vsechno musi byt opravene a funkci") - feature 554 must not cost anything that worked before it (2026-12-26)

## Log

- 2026-12-26 — created (source review:554)
- 2026-12-26 — moved to Next position 1
- 2026-12-26 — added to Decisions
- 2026-12-26 — added to Expected
- 2026-12-26 — verified at 28cbc3956: reproduced at 28cbc3956 by new rows of the 554 probe: bare archive name 0 of 3 files, exit code 1 keeps 0 of 3, 7-Zip without the variable refused at 250 to 258 characters
- 2026-12-26 — run started, feature 555
