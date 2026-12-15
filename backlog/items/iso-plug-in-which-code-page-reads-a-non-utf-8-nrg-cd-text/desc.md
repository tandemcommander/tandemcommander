---
title: ISO plug-in: which code page reads a non-UTF-8 NRG CD-Text title
type: decision
status: new
severity: 3
area: archives
source: review:499
who: person
created: 2026-12-15
updated: 2026-12-15
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# ISO plug-in: which code page reads a non-UTF-8 NRG CD-Text title

## Problem

Since feature 499 the ISO plug-in lists an NRG audio track's CD-Text title that is not UTF-8 as ISO
8859-1 (CD-Text's default character code), with the bytes 0x80-0x9F read as windows-1252 - the same
characters on every system. Before 499 the raw bytes reached the core, which showed them through the
system's ANSI code page. A title burnt on a Czech system by a Windows program in code page 1250
(`P\xEDse\xF2`, "Píseň") therefore showed right on a 1250 system before 499 and is now listed as
`01 Píseò`; a title burnt in 1252 shows right everywhere now and wrongly on a 1250 system before.
Display only: audio tracks are never extracted.

## Evidence

- `src/common/salnrgcdtext.h` `SalNrgCdTextCodePoint` / `SalNrgLabelToU8Alloc` (feature 499,
  branch `499-nrg-audio-names`); the item `iso-plug-in-nrg-audio-track-names-are-listed-without`
  asked for "CD-Text's ISO 8859-1 text converted".
- Review 2 of feature 499, NOTE 1 (`specs/499-nrg-audio-names/fix-log.md`, *Review*): inferred from
  the measurement before (`specs/499-nrg-audio-names/probe/result_before.txt`, row L-LATIN1: `na EF
  ve.` shown as `naďve.` on code page 1250), not driven with a 1250-burnt title.
- The other readers of the ISO plug-in convert a non-UTF-8 name with the system code page
  (`EnsureU8Name`, `src/plugins/uniso/uniso.cpp`), because ISO 9660 / Xbox name fields carry no
  encoding; CD-Text declares one (its size-information pack, code 0x00 = ISO 8859-1).

## Expected

The maintainer chooses which reading applies; a follow-up item implements it if it is not the
current one.

## Notes

- Not reproduced with a real Nero image burnt on a non-1252 system; whether Nero writes the system
  code page or ISO 8859-1 into CD-Text is not verified.

## Question

Which code page reads a CD-Text title that is not valid UTF-8?

## Options

- **A — ISO 8859-1 with 0x80-0x9F as windows-1252 (as built in 499).** Follows the CD-Text standard
  and the item; the same name on every system. Titles a Windows program wrote in another code page
  (1250, 1251, ...) show wrong accented letters.
- **B — the system's ANSI code page (as `EnsureU8Name`).** Titles burnt on a system with the same code
  page show right (as before 499); a standard ISO 8859-1 title shows wrong letters on a non-1252
  system; the same image lists different names on different systems.
- **C — the character code the disc declares, else A.** Needs reading the size-information pack;
  does not help when a program declares ISO 8859-1 but writes another code page.

## Recommendation

A: it follows the format and the item, gives one name per image on every system, and a wrong letter
in an audio track's display name loses nothing; revisit with a real image showing B's case.

## Log

- 2026-12-15 — created (source review:499)
