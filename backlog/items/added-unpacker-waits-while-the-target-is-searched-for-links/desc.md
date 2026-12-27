---
title: Unpacking a marked archive by an added unpacker waits while the target is searched for links
type: bug
status: open
severity: 4
area: archives
source: review:556
who: agent
created: 2026-12-27
updated: 2026-12-27
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# Unpacking a marked archive by an added unpacker waits while the target is searched for links

## Problem

An unpacker added in the settings, whose command does not name `$(TargetPath)`, unpacks an archive with the Mark of the Web straight into the target folder. When it has ended, the program looks
through the whole target for links (junctions, symbolic links, mounted volumes), because what the unpacker wrote through one of them has to get the mark too. In a big target (Documents, the
root of a data disk) the wait window stays for seconds to half a minute after every such unpack, also when one file was unpacked and there is no link at all. The window answers and has *Cancel*;
a Cancel then says that the marking was stopped, although all files may have the mark.

## Evidence

Feature 556, `specs/556-mark-without-freeze/fix-log.md`, *Review 5*, S2; measured at d7ad2000d by the reviewer with the same walk, read only: a network folder with 238,000 folders 29 to 31 s, a
whole data disk 15 s cold and 4 s warm. `research.md` R5: 8,171 folders 0.9 s; 238,402 folders with 2.5 million files 5.5 s in eight threads.

Code: `CSalZoneRun::FinishWatch` in `src/common/salzonerun.h` - the second `SalZoneWalk` for a place with `All` (the target), run even when the watch lost nothing.

## Expected

- After an unpack of a marked archive by an added unpacker the wait does not grow with the number of folders that were in the target before; a target with 200,000 folders and no link in it adds
  at most about a second.
- What the unpacker writes through a link in the target, also one that was there before, still gets the mark (probe rows JUNC and the tests of `TestZoneRun556` / `TestZoneRules556` pass).
- Nothing the program opens keeps the unpacker or its script from renaming, moving or deleting a folder (probe row RENAME).

## Notes

- The code and the fix-log named here are on the branch `556-mark-without-freeze`, which is not in `main` yet (its item is blocked): take this one only after it has landed.
- Looking for links while the unpacker runs was considered in 556 and left: a folder open for reading refuses the rename of a folder above it, whatever sharing is given (`research.md` R5).
- To be weighed: the walk only of folders the watch reported a change in, with links known otherwise (the list of all reparse points of an NTFS volume, if it can be read without administrator
  rights); a walk before the program starts that ends as soon as it takes too long; a short open of one folder at a time with a retry. Not verified.

## Log

- 2026-12-27 — created (source review:556)
- 2026-12-27 — moved to Inbox
- 2026-12-27 — moved to Next position 4
- 2026-12-27 — after mark-only-files-in-the-target-folder (the maintainer's decision of 2026-12-27: only the target folder) the search for links may be gone; check at HEAD first
