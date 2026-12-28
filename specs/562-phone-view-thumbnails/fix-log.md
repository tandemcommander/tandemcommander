# Fix log: 562-phone-view-thumbnails

## Measured first (8fdaef030)

Code trace (nothing run yet - listing the devices opens every real device of the machine, so the simulated device first needs a way to keep them out):
`ListCurrentPath` -> `CWpdBaseContentEnumerator::MoveNext`: `Next(1)` + `GetValues` per object, main thread, no wait window; no `FS_SERVICE_VIEWFILE`;
`ExecuteItem` calls the empty `item.Execute()`; `UseThumbnails` only for `ptDisk`. All three parts of the item are present and reachable with default settings.

## Before (the old code with only the simulated device changed; `probe/result_before.txt`)

`wpd562_probe.ps1 -Label before -Limit 400` on the portable Debug edition, hidden desktop, simulated device only:

| Row | Result |
|---|---|
| LIST-SLOW | 3,000 files, 20 ms per request: the main thread answered nothing for **190.2 s** (Windows called the window "not responding" 327 times), no wait window, 6,011 requests |
| VIEW-TEXT | F3: no viewer |
| OPEN-ENTER | Enter: nothing started |
| THUMB | *Thumbnails*: 0 of 3 previews, the device was never asked for one |

A request that never returns (`hang=enum`) was not run on the old code: the main thread makes the request itself, so it would never answer again.

## After (the finished code; `probe/result_after.txt`, `probe/result_after_listing.txt`, `probe/result_433.txt`)

The same command without `-Limit`, the same simulated device: 113 PASS / 0 FAIL (105 lines of the whole run, the eight of four listing rows from a run of their own). LIST-SLOW: 3,000 files, 20 ms per request, are shown after about 3 s, the main thread answers within 70 ms all the time, wait window after
0.5 s, 71 requests instead of 6,011. VIEW-TEXT, OPEN-ENTER, THUMB pass (previews 3 of 3, 0 requests for the content of a picture). Requests that never return: rows CANCEL-*, *-HANG-*, EXIT-HUNG. The probe of
feature 433 (copy, move, delete, rename, new folder) on the same build: 93 PASS / 0 FAIL.
NOT DRIVEN: a real phone, a real keyboard and mouse (messages are posted on the hidden desktop); steps for a person in the release checklist.

## Decisions of the run

See *Clarifications* in spec.md.

## Design (what was built)

- **Lanes** (`wpdsession.cpp`): every request runs in a thread of the device (`wlMain`), of its previews (`wlPreview`) or of the device manager (`wlManager`), each with a connection of its own.
  The main thread waits in `WpdWaitForJobs`: it paints, shows the program's wait window after 500 ms and listens to *Cancel* / Esc. After *Cancel* the driver is asked to end (`IPortableDevice::Cancel`, in
  a thread of its own); a request that does not return is **left behind** with its thread and connection, the next request gets a new thread. At most 8 requests are left behind (previews: 4). A job owns everything it writes to.
- **Listing**: ids in batches of 100, their properties by `IPortableDevicePropertiesBulk`; what the answer leaves out, a driver without it, or 15 s of silence -> one request per object. The whole folder is read before the
  panel gets it; *Cancel* returns the panel to its old listing.
- **F3, Enter**: a whole copy in the disk cache (key: path, object id, size, time); a copy that is not whole is deleted. The copy for Enter is read-only and kept until the plug-in ends.
- **Thumbnails**: interface 114 (`CanHaveThumbnail`, `LoadThumbnail`), only `WPD_RESOURCE_THUMBNAIL`, decoded by WIC in the lane; no answer in 10 s ends the previews of the listing.

## Findings fixed on the way

| Finding (severity) | Before | After |
|---|---|---|
| "Not responding" although the window was painted (4): Windows counts only a thread that asks for messages without a filter | rows LIST-NOBULK, LIST-BULKHANG: `IsHungAppWindow` true 80 / 161 times | 0; `PeekMessage` without a filter and without removing |
| Two folders that differ only by an accented letter (`Ê`, `Ú`) were one path (5): `IsCurrentPath` used the program's code-page fold; typing the other path left the panel where it was | row LIST-NAMES FAIL (the panel showed the content of `Ê`) | PASS; `SalNameOrderEqualCI`, as the item lookup |
| Assertion of the Debug program for a device that does not say its type (Release: the general icon) (2) | row ROOT-HANG: bug report | PASS, the general icon |
| End of the program while a request had not returned (Debug): 0xC0000005 in the destructors of the module, which stays loaded for its thread, after the program's own objects were gone (4) | row EXIT-HUNG: exit 0xC0000005 | exit 0; `SalamanderDebug` is cleared when a thread stays |
| The old picture stayed at a file that had changed and has no preview any more (3, new code of this feature only) | row THUMB: old picture | the icon of its type (`GetIconsAndThumbsFrom`) |

## Checks

- `saltests` (whole suite, Debug): 794,572 checks, 0 failed; `saltests --wpd562` runs the rules of the phone panel alone (122 checks, 1 s).
- `build.cmd full`: BUILD SUCCEEDED, all guards 0 findings; `check_encoding.py --strict`: TOTAL: 0.

## Translations

New: `portables` strings 19507-19512 (6). Dry run 6 gaps in each of 11 languages; 3,223 characters sent; no validation failure; no control laid out anew. Read back whole. Reviews 1 and 3 brought three more (19513-19515), done the same way. Pins (`ui-overrides.json`, `_feature_562`):
French 4 (*appareil*, three dots), German 1 (*Dateifenster*), Slovak 1 (*zložka*), Hungarian 1, Chinese 2 (three dots). `slt --verify`: byte-exact.

## Review

### Round 1 (two independent reviewers on `8a5b45cd4`: the whole feature; threads and lifetimes)

| Finding | What was done |
|---|---|
| MUST: a request that changes the device and is left 15 s after *Cancel* was not reported (the operation was "cancelled", so nothing was said) - worst: the old file stays under a temporary name and nobody knows | `WPD_E_MAYBEDONE`, `CWpdOp::DeviceError`: always told; two new texts (19513, 19514) in 11 languages. Rows CHANGE-HANG-ASIDE / -WRITE / -DELETE |
| MUST: *Cancel* while the device creates the new file, and the request then succeeds: the open stream stayed in the connection, an unfinished file on the device (reproduced 3 of 3 by the reviewer) | `CWpdObjects::TakeStream` closes a stream nobody took over. Row CANCEL-LATE-CREATE |
| MUST: *Cancel* of a copy that replaces a file, while a block takes more than 2 s: the connection was left and the old file could not get its name back (reproduced once) | while the old file is aside, creating and writing wait like the other changing requests (15 s after *Cancel*, never cancelled in the driver). Rows CANCEL-REPLACE-700 / -6000 |
| A copy changed on the disk was shown later as the phone's file | size, time and read-only state of the copy are compared; a changed one stays untouched and the file is read again beside it. Row OPEN-ALTERED |
| A preview request of the other panel could wait for ever in a lane that was left | the jobs of a left lane are answered. Row ICON-BESIDE |
| The limit of left requests was common to all devices | counted by device. Row HANG-MANY |
| `IPortableDevice::Cancel` could reach the next request | the lane waits for it, and is left when it does not return |
| A driver that leaves out a size in a bulk answer; an object without an id | asked one by one; the listing fails instead of being short |
| CHANGELOG said the panel stays in the folder after an unplug; FR-002 said 5 s for every request; research.md named a row that does not exist | texts corrected |
| Plug-in unloaded while its module stays; exceptions in the icon thread | device list and icon indexes forgotten; caught |
| One hang at the exit of the program in the row VIEW-TEXT, no window open, not repeated in 52 runs of the reviewer | see *Hang at exit* |
| Not changed: *Cancel* of a typed `pd:` path brings the *Change Directory* dialog back (the core's way for every file system) | - |

### Round 2 (one independent reviewer on `ddd797b0f`: the whole feature, with special care for the repairs) - no MUST

The repairs of round 1 were checked with negative controls (the row fails when the repair is taken out): 1, 2, 3, 4, 5, 7. The 433 probe on that build: 93 PASS, 0 FAIL (run by the reviewer).

| Finding | What was done |
|---|---|
| SHOULD (3, measured): one file renamed on the phone switched off every later preview of the folder | only that file has none. Row THUMB-RENAMED |
| SHOULD (3): a preview was matched to its file by the name only | size and time are compared too |
| SHOULD (2-3): module not kept when a thread and a bulk object are both outstanding | pinned whenever something is outstanding after two seconds |
| Probe rows of an upload fail sometimes (the command is posted before the program enables it) | `Open-Again` in the probe |
| No row for a late driver Cancel | row CANCEL-LATE-DRIVER (`delay.cancel` of the simulated device) |
| Panel not read again after "not known whether this was done" of a rename or a new folder | it is |
| Not changed: after a driver that never returns from Cancel the next action ends with "The device does not answer" (nothing is done) - the connection cannot be trusted, the next one is new | - |
| Not measurable here: the limit of hanging requests by device (one simulated device) | read by the reviewer |

### Round 3 (a fresh reviewer, by reading, on `efa486726`: the last repairs first, then the whole) - no MUST

| Finding | What was done |
|---|---|
| SHOULD (4), from round 2's repairs: *Skip all* did not silence "The file was not transferred whole" | `ErrorAlsoCancelled`: told after *Cancel*, not after *Skip all*. Row SIZE-SKIP-ALL |
| SHOULD (3): two messages that contradict each other when only the check after a finished transfer fails | one: the new file is in place, the original is kept as ... Row LATE-HANG-ASK |
| SHOULD (3): "The new file could not be written" said when that is not known (the last request of a transfer never returned) | a text of its own (19515, 11 languages; pins for French, German, Hungarian); the old file is not given its name back over a new one that may be there. Row LATE-HANG-COMMIT |
| SHOULD (2-3): no rows for these ends | LATE-HANG-COMMIT, -ASK, -DELETE, -BACK; the simulated device can hang one kind of change (`commit`, `rename`, `back`, `delete`) |
| NOTE: a read error of the disk hid "not known" of a connection that was left | "not known" is told (the read error is not: *Cancel* was pressed before) |
| NOTE: a folder made without an id was told as not made | told as not known, and the panel is read again |
| NOTE: a comment, this file's missing section | corrected |
| NOTE: EXIT-VIEW-* pass when the program ends at the second request only | kept: the number is in the row; no close was refused in any run |

### Round 4 (a fresh reviewer, by reading, on `6f2019831`: the last commit and the upload of one file, request by request) - no MUST, no SHOULD

Four notes of severity 1-2, no lost file in any of them. The first was a wrong sentence in this file (corrected). The others are one Inbox item, `phone-upload-messages-and-names-in-rare-ends`: a file the device
made without telling its id is not known to the next file of the same operation; a move of a new file cancelled during the last check says nothing about the original that stays; two texts say a little more than
is known. The section below was checked against the code: a Release build cannot hang that way.

### Hang at exit (seen by reviewer 1 once, in my runs twice) - found, not in the shipped program

The program did not end within 30 s after WM_CLOSE. It was caught with the stacks of all threads in the 34th run of a third series of VIEW-TEXT (6 + 40 + 60 runs before it, 1 failure among them):

- the main thread unloads the Code Viewer plug-in (`CPlugins::UnloadAll` -> `FreeLibrary` -> `DllMain`), whose Debug build shows the note "monitored handles remained opened" there (`C__Handles::~C__Handles`);
- the box activates the main window, whose `CFilesWindow::Activate` asks for the path of the panel in a thread of its own and waits for it ("press the ESC key to cancel");
- that thread cannot start: Windows starts no thread while a library is being unloaded (`LdrInitializeThunk` waits).

The note exists only with `MHANDLES_ENABLE`, set in `plugin_debug.props` alone: a Release build has no such box, so the user cannot meet this. It has nothing to do with the phone's files; the row only shows a text in the Code Viewer. Nothing was changed for it in the program. The probe library now writes what is open after 30 s and, with `TC562_HANGSTACKS`, the stacks. The first explanation (a close refused while the program is busy) was wrong, and so was a "reproduction" at 11:30: the new rows EXIT-VIEW-* did not press OK in that note.

### Two failures seen once (28 December, first whole run on the finished code: 109 PASS, 3 FAIL)

One of the three was the probe's (CHANGE-HANG-WRITE read the simulated device's own file in use; corrected). The other two:

- **CANCEL-REPLACE-700 - explained by the computer.** The panel had not opened the device at the start of the program, so the copy went to a folder of the disk; nothing on the device changed. The program started at 12:12:45
  and the row took 41 s instead of 9: NTFS event 147 records a write to `C:` that was stuck for 31 s until 12:13:19, and the simulated device is a folder of that disk. Repeated: 63 of 63 PASS.
- **ICON-BESIDE - NOT explained.** The main window did not answer for 7.0 s (otherwise 64 ms). The row ran from 12:13:57 to 12:14:36, between two recorded stalls of the disk (31 s until 12:13:19, 48 s from 12:15:27), and took 39 s
  instead of 26; a slow computer is likely, but nothing recorded proves it. (I first wrote that both rows lay in the stalls; the start times of the programs in the event log showed that this one did not.) Repeated: 22 of 22 PASS.
  What the code can do there was measured by six new rows (`probe/result_after_icon.txt`, 15 PASS, 0 FAIL): when the list of devices is left while the icon of the device is asked for, the main thread waits for the reader of icons
  - 0.9 s at most in the rows ICON-ASKED-* and ICON-QUEUED-*; the limit is 2 s for the request and as long for its turn, once for a device in a run of the program. Two such waits do not make 7 s, and no other wait was found.

The probe now writes a recorded stall of a disk into its result, says when the panel did not open the device at the start and which message was shown then; `TC562_REPEAT` repeats a row, `TC562_GAPSTACKS` takes the stacks while
the window is silent, so the next occurrence would show its cause.

### Hollow listing rows (my mistake in the probe, found by the coordinator of the run on 28 December, 12:49)

The repeat mode (`TC562_REPEAT`) gave `Run562` a variable `$n`. The blocks of a row see the variables of the functions they run below, so `List-Row` made its folder with 1 file instead of 3,000 / 300 / 120 / 120: in the
second whole run LIST-SLOW, LIST-GAP and LIST-BULKHANG passed without proving anything (LIST-BULKHANG without one bulk request), LIST-NOBULK failed. It was the probe, not the program; the first whole run was made before that change.

- The variables have names of their own now. All 36 rows and the 82 functions of the probe and its library were searched (by the syntax tree) for a variable that `Run562` / `Run562One` hides: `$n` of `List-Row` was the only one;
  `$Dev`, `$Disk`, `$Tmp` are set there on purpose, to the folders of the row.
- A listing row fails when the folder does not hold the number of files it asked for; LIST-SLOW, LIST-GAP and LIST-BULKHANG also when no bulk request was made. Control: with the old mistake put back on purpose (the block sees 1 instead of its number)
  all four rows FAIL ("1 files of 3000", "1 files of 300", "8 files of 127", "1 files of 120"). The first form of the check compared with a variable that the same mistake hides as well, and LIST-GAP still passed;
  the number is therefore kept in the scope of the script.
- The repeats of the two rows above had the right fixtures: the question of all 60 runs of CANCEL-REPLACE-700 kept in the record names 15 bytes to be replaced by 3,000,000, every one of the 10 runs of
  ICON-BESIDE kept in the record drew 5 of 5 previews. Neither row uses a variable of that name.
- The four rows were run again on the finished code (`probe/result_after_listing.txt`: 11 PASS, 0 FAIL); only these results count for the listing. In
  `probe/result_after.txt` the eight lines of these four rows are void (said at its top); the other 105 lines are not touched by the mistake and all PASS.

## Outside helpers (`agy`, `codex`; input only, not review rounds)

First try, one question about the whole diff with about ten subjects: no usable answer from either.

| Helper | Command | Exit | Output |
|---|---|---|---|
| agy 1.6.4 | `timeout 900 agy --mode plan --print-timeout 14m -p '<question>' </dev/null` | 0 | 119 bytes: "I'll start by reading the feature 562 specification documents ..." - and the end |
| codex 0.179.0 | `timeout 900 codex exec -s read-only --ephemeral '<question>' </dev/null` | 0 | 4,729 tokens, no command run: "... I need access to the repository contents. No review findings have been verified yet." |

Cause: the question, not the tools. No usage limit, login error, timeout or refused access was reported; both ended their turn after an announcement, without reading a file. Control: the same commands with a
small question naming one file (`BULK_SILENCE` in `wpdsession.cpp`) were answered correctly by both, exit 0, `git status` unchanged (codex the same with and without `approval_policy="never"`, so its warning
about approvals was not the cause). Why a large question ends so is not known. Second try: one subject and its files per question, "read first, do not end before the findings".

Second try:

| Helper, subject | Result |
|---|---|
| codex: interface 114 | 7 findings. Confirmed in the code and repaired: the picture is handed over in parts (a change of the path waits for the call), TRUE is not returned after a cancel, every file is asked for its name (not only the first one of a connection), three sentences of the contract; the endless wait of a queued preview was the reviewer's finding too |
| agy, the same diff question for the core | exit 0, no answer: "a tool required the "command" permission that headless mode cannot prompt for, so it was auto-denied" (it wanted `git diff`). Its permissions were not loosened; asked again to read files only |
| agy: icon thread, thumbnails in the core (about 9 minutes) | 5 findings. Repaired: thumbnails of a file system that gives no size or time were kept over a quick refresh; a second identical request for a picture marked "only preview". Rejected: "lock-order inversion" of `ICThumbLoadSection` / `ICSleepSection` - the order is that of feature 064, the other side never holds both, no deadlock is possible. Left: names that begin with a backslash (icons read earlier than needed, no wrong picture) |
| codex: the repaired threads | 11 findings. Repaired: threads are kept by their handles, not by a counter (a counted-down thread could still run code of the module); a late callback of a bulk request keeps the module; the cancel thread belongs to one job; endless news of a bulk request could not be cancelled; a lost reference; limits also count threads that hang in closing or cancelling; a stream that cannot be closed ends the connection. Not a defect here: a torn 64-bit read (only x64 is built), made atomic all the same |
| codex: the threads after the repairs | 10 findings. Repaired: the module is pinned in every unfinished end; a pause after the last bulk object; a handle that cannot be duplicated; a lane is known by a number, not by its address. Not defects: `AddRef` under a lock (does not wait), a Cancel that hits a later step of the same cancelled job (wanted), the limit counts lanes only |
| agy: copying and the temporary copies | 7 findings. Repaired: a file of the wrong size that is on the device is told also after *Cancel* or *Skip all*; "the new file is in place" is not said of one that is not whole; an unknown result of renaming back or of deleting the old file is told as unknown; an upload left with a hanging request says that the result is not known; a copy read again is no longer removed at once when the viewer holds no lock. By design: temporary copies go at the end of the program (decision: changes are never written back) |

`git status --short` was the same before and after each call, apart from my own edits during one of them.

One of the repairs was wrong and my own probe found it (CHANGE-HANG-*, first run 3 FAIL): a device whose driver still held a request was not asked for its name, the panel then showed it as `tcfake:device` and
the path to its folder did not exist. What a device said about itself is remembered now.
