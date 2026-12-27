---
title: The same unpack repeated after Cancel can leave or delete an empty folder
type: bug
status: open
severity: 3
area: archives
source: review:558
who: agent
created: 2026-12-27
updated: 2026-12-27
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# The same unpack repeated after Cancel can leave or delete an empty folder

## Problem

An external program unpacks into a new target folder and the user presses *Cancel*: the program removes the folder again in the background, only the empty folders that were there at *Cancel* (feature 558). When the user starts the same unpack again within seconds, the second one takes the folder over. In that short time some rare cases end with an empty folder too many or too few. No file is ever lost: only empty folders are concerned.

## Evidence

Review 3 of feature 558 on `5aa4fc565` (severity 1 to 3, none a MUST), `specs/558-mark-target-only/fix-log.md`, *Review*:

- `src/arcmark.cpp` (`RemoveNewUnpackFolders`, `KeepNewUnpackFolders`): after a take-over the second *Cancel* lists the folders anew, so an empty folder the user made between the two goes too (3).
- The same functions and their callers in `src/fileswn7.cpp`: when the second unpack's path is refused, or its dialog is closed after the take-over, the folder taken over is forgotten and stays (3).
- The same folder typed another way (a drive path and the network path of the same place) is not recognised, so the empty folder of a successful second unpack can be removed (2).
- A successful second unpack into a parent of the pending folder leaves the empty folder of the first one (2).
- A folder made by the ended unpacker's last call after the list stays; a folder deleted and made again under a listed name goes (1).
- No automatic test calls `KeepNewUnpackFolders`, `RemoveNewUnpackFolders` and `AddNewFolder`; the probe rows NEW-again and NEW-twice do (1).

## Expected

- After *Cancel* and a repeated unpack exactly the empty folders the two unpacks made are removed; an empty folder of the user stays in every case above.
- A refused or closed second unpack leaves the removal of the first one as it was.
- The decision which folder belongs to which unpack is a rule in `src/common/` with checks in `saltests`.

## Approach

Hand the first list (the `CSalZoneRemover` objects) over to the second unpack instead of the path only; forget the folders taken over only when the second unpack really starts; compare the folders by identity (`src/common/salsamefile.h`), not as typed.

## Log

- 2026-12-27 — created (source review:558)
- 2026-12-27 — moved to Next position 1
- 2026-12-27 — moved to the top of Next: a fault brought by the batch is repaired in the batch (maintainer 2026-12-26); findings of the verification of 558 are added first
