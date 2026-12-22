# Contract: hand-over of `-L/-R/-A` paths between running copies (feature 524)

Shared memory: the process list `CProcessList` (`src/tasklist.h`), object names of feature 495.
Layout only grows at its end; every copy keeps working with a block created by another version.

## Layout (pack 4)

`CProcessListItem` (unchanged size, 56 bytes): `Reserved1` is renamed `Capabilities`.

| value | meaning |
|---|---|
| 0 | a copy before 524: reads only `LeftPath/RightPath/ActivePath` (520 bytes each) |
| `TL_CAPS_LONG_CMDLINE_PATHS` (0x524C5031) | a copy of 524 or later: also reads the long-path fields below when `Version == 2` |

`CCommandLineParams` (last member of `CProcessList`) - appended after `MainWindowIconIndex`:

| field | type | meaning |
|---|---|---|
| `LongPathsPID` | DWORD | the requesting process that holds the mapping; 0 = no long paths |
| `LongPathsSize` | DWORD | bytes of the mapping's content |
| `LongPathsMapping` | UINT64 | the mapping's handle value in `LongPathsPID` |

`CProcessList` grows from 29,876 to 29,892 bytes; the view of a block created by any version is 32,768
bytes (8 pages), so the fields lie inside every view. A copy checks the view's committed size before it
reads or writes them.

## Content of the mapping

Three UTF-8 (WTF-8) strings, each terminated by 0, in the order left, right, active (an empty string =
not given). `LongPathsSize` covers all three terminators; the receiver rejects content whose third
terminator is missing.

## Protocol

Requester (a new start with one-instance mode):
1. Chooses the receiver as before (first running copy of its class).
2. Every given path < 520 bytes: the old route (`Version = 1`... long fields zero) - any receiver.
3. Some path >= 520 bytes and the receiver's `Capabilities == TL_CAPS_LONG_CMDLINE_PATHS` and the view
   holds the new fields: creates an unnamed mapping with the content, writes the fields, `Version = 2`;
   the fixed fields of the long paths are empty, the short ones are filled as before.
4. Some path >= 520 bytes and the receiver lacks the capability: nothing is sent; the requester shows
   "too long path" and exits without activating the receiver.
5. Waits for "processed" (as before), then closes its mapping handle.

Receiver (control thread, before it signals "processed"):
1. `Version == 2 && LongPathsPID != 0 && LongPathsSize` in 3 .. 3 x `SAL_MAX_PATH_UTF8`: opens the
   requester with `PROCESS_DUP_HANDLE`, duplicates the mapping, maps it read-only, validates the three
   terminators, copies the strings to a global under `CommandLineParamsCS`, unmaps and closes.
2. Any failure: the long paths are dropped and the request is carried out with the fixed fields only
   (an empty field = that panel is not changed) - never a cut path.

An older requester writes `Version = 1` after its own copy, so stale long-path fields are ignored.
