# Research: the sleep, and the two comparisons

## 1. A sleep is no silence

Measured at 4788dbd9b (client stopped for 3 s, time-out 1 s, 0.4 s used): mkdir, read and upload end at the first look after the sleep.

**Decision**: `OnWait` runs before each wait of the library and at least every 100 ms in it. When more than 1,000 ms lie between two looks (or between the beginning of the call and
the first one), `Deadline` moves by that time. So exactly what was left is left. The library has no time limit of its own here (573, patches 01 and 05).

- **The end is certain**: `Crumbs` counts up to 1,000 ms of every such gap, as before, so four time-outs of looks that brought nothing end the wait however often the computer sleeps.
- *Cancel* keeps its clock: the user has asked for the end, and its times are short.

**Alternatives**: a clock that stands during a sleep (`QueryUnbiasedInterruptTime`): it goes on when Windows stops only the programs (modern standby), and a stopped client could not
test it. A whole new time-out after each sleep: a dead connection would hold longer, and the item asks only for what was left.

## 2. The identity of the local file

**Decision**: the temporary file is compared (`SalFileIdMatch`) directly before `SalReplaceWithTempW`; "different" ends the download with an existing text, and the clean-up of 576 leaves the other file
alone already. For a move the download hands over the identity of the file in its final place (it is read for `NoteWritten` anyway), and `RemoveMovedFile` compares it beside the size - **after** the question to
the server, so no round trip lies between the comparison and the removal. Only "different" changes anything.

**Limits**: the moment between comparison and removal; a file on FAT made anew with the same number, size and date.
