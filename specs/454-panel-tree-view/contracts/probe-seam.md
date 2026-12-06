# Contract: the Tree view probe seam (Debug builds only)

The GUI probe `probe/tree454_probe.ps1` runs on the hidden desktop, where there is no keyboard state
and no real mouse. It drives and reads the tree through one registered window message. The seam is
compiled only in Debug builds (`#ifdef _DEBUG` in `src/fileswnt.cpp`, `CFilesWindow::TreeProbeMessage`);
a Release build has no handler and the message does nothing.

## Message

`RegisterWindowMessageW(L"TandemCommander.TreeProbe454")`, sent (`SendMessage`) to a panel's window
(`CFilesWindow::HWindow`).

| wParam | lParam | Effect |
|--------|--------|--------|
| 0 | - | Appends the panel's state to the file named by the environment variable `TC_PROBE_TREE_DUMP` (UTF-8, CRLF). Nothing when the variable is unset or too long. |
| 1 | `LOWORD` virtual key, `HIWORD` bits: 1 Shift, 2 Ctrl, 4 Alt | Calls the tree's key handler `TreeOnKeyDown` as if the key were pressed with those modifiers. |
| 2 | display row | Focuses the item shown on that row (`TreeItemOfRow`, `SetCaretIndex`). |
| 3 | `LOWORD` display row, `HIWORD` bit 4 = Alt | A click on that folder row's expander (`TreeOnClick` at the chevron's x). |
| 4 | - | The first press of Shift, as `OnSysKeyDown` handles `VK_SHIFT` (sets the selection anchor). |
| 5 | Back list entry (2 = one step back) | `PathHistory->Execute(lParam, FALSE, panel)`, as an entry picked from the Back button's list (review 3). |
| 6 | - | Find's *Focus*: sends `WM_USER_FOCUSFILE` with the folder and the name the file named by the environment variable `TC_PROBE_FOCUS_FILE` holds as `folder|name` (UTF-8) (review 4). |
| 7 | - | A direct disk path change (`ChangePathToDisk`, as the directory history Alt+F12 or a plug-in's `ChangePanelPathToDisk`) to the folder of the same file's `folder|name` (the name, if any, focused) (review 6). Ops 6, 7 and 8 read the file whole up to `2 * SAL_MAX_PATH_UTF8` bytes (test phase G4: the former `2 * MAX_PATH + 2` cut a path with a 255-character CJK or emoji name in the middle of a character). |
| 8 | - | The program's own change notice (`PostChangeOnPathNotification`) for the folder of the same file; `folder|1` = with its subfolders (review 7). |
| 9 | count | The next `count` tree reads are stopped as by Esc in their wait window (no wait for the window; 0 disarms) (review 8). |
| 10 | - | A machine-readable dump to the same file (test phase after review 21, `tree454_lib.ps1`): TAB-separated lines `H` (path, focus row, selected count, quick filter, tab, tree active, view, tree wanted, tabs, quick search mode, row count, disk, current root), one `R` per row (row, depth, `D`/`F`, flags `F S E U -`, name), `E T U C X` (the tree's sets: expanded, retry, unreadable, cycles, user-expanded links), `M` (the root memory serialized, its count), `Q` (`_CrtCheckMemory`, CRT normal blocks and bytes), `G` (GDI, USER, handles), `END`; names and paths as uppercase hex of their UTF-8 bytes. |
| 11 | n | A barrier: appends `barrier n` to the same file (the test posts it and waits for the line: every message posted before it was handled). |
| 12 | ms | Adds `ms` to every tree refresh's measured duration (a slow share; review 20, probe R74); 0 turns it off. |
| 13 | n | (test phase G2) Writes the CRT debug heap's live normal and client blocks (`_CrtMemDumpAllObjectsSince(NULL)` through a report hook that writes without allocating: request number, file(line), size, first bytes) and then the Debug handle monitor's table (`== HANDLES <count>`, one `HND` line per monitored handle: file, line, type, origin, value) to the file named by the environment variable `TC_PROBE_HEAP_DUMP`; then appends `heapdump n` to the dump file. Read by `probe/tree454_heapdiff.py`. |
| 14 | 0/1 | (test phase G2) The refresh rules take the main window for the foreground one (`SAL_MAIN_IS_FOREGROUND()` in `fileswnb.cpp`): on the hidden desktop no window is ever the foreground one, so without it only the inactive window's refresh path can be driven. Global (both panels). |
| 15 | 0/1 | (test phase G3) Faults in the tree's folder reads: 0 clears the table; 1 loads it from the file named by the environment variable `TC_PROBE_TREE_FAULTS` (UTF-8, one rule per line, `#` = comment): `path<TAB>error<TAB>after<TAB>delayMs<TAB>escAt<TAB>times<TAB>firstDelayMs` (missing fields: 0, -1, 0, -1, -1, 0). A rule applies to a read of `TreeReadFolderItems` - the one place that lists a folder for the tree (an expansion, a recursive one, a reveal, the re-read of the expanded folders by a refresh) - whose folder (full path, `SalPathEqualOrdinalCI`; a trailing `\*` = the folder and every folder below it) matches: it sleeps `firstDelayMs` before the listing (a share that hangs); with `error` != 0 and `after` = -1 the read fails at once with `error`; with `after` = N >= 0 the listing breaks off before entry N (as a `FindNextFile` that fails with `error`; entries counted as `FindNextFile` returns them, `.` and `..` included); it sleeps `delayMs` before each entry (a slow share); at entry `escAt` it arms op 9 for one read (the user's Esc - seen by the read's next poll, every 128 entries); `times` = -1 every read, N = the next N matching reads. Global (both panels). The root's own listing (`ReadDirectory`) is never faulted. Used by `probe/tree454_a5.ps1` and `probe/tree454_a3.ps1`. |

Op 10's dump also has an `A` line (test phase G3) before `END`: the number of tree folder reads so far
(both panels) and, per fault rule of op 15, the reads it applied to.

Op 10's dump also has a `P` line (test phase G2): the refreshes the panel's refresh handler did
(`WM_USER_REFRESH_DIR` and its delayed variants, counted after `RefreshDirectory`) and the milliseconds
they took, the panel's side (0 left, 1 right), whether it is the active panel, and whether a delayed
refresh is pending (`TreeRefreshTimerSet` or `InactiveRefreshTimerSet`).

The message returns `TRUE` when handled.

Sent or posted (test phase G2): a *sent* op is delivered also while the panel's thread waits inside a
cross-thread `SendMessage` (a refresh's `RefreshDirectory` does), so it can act on, or dump, a listing
that is being rebuilt (0 rows) - a state a real key or click never meets, as both are posted. Since G2,
`tree454_lib.ps1` therefore *posts* every op that acts (`Tl-SendOp` / `Tl-OpWin`, followed by a barrier)
and the op 10 dump (`Tl-DumpWin` waits for the `END` line); only ops 0, 10 (when asked with `-Sent`)
and 11 are still sent. The churn test's `B1.focus` row found this: with sent ops 2 of 60 focus steps
landed in a refresh and the dump showed 0 rows.

Debug builds also make a subtree watch fail (`src/snooper.cpp`, `SnoopFindFirstChange`) while the file named by the environment variable `TC_PROBE_REFUSE_SUBTREE_WATCH` exists, as a file system that watches only one folder does; the panel must then keep its flat watch (review 3).

## Dump format (wParam 0)

```text
== panel=L|R path=<panel path> tmpl=<view template index> tree=<IsTreeActive> wanted=<TreeWanted> focus=<focused row> sel=<SelectedCount> top=<top row> snoopRec=<recursive watch> qf=<QFActive> indent=<indent px> tabs=<tab count> tab=<active tab> nameW=<Name column width px> boxW=<file box width px> narrowed=<NarrowedNameColumn>
   root=<CurrentRoot> expanded=<count> memory=<remembered roots>
   info=<the information line's text>
row <r> item=<i> d=<depth> D|F <relative name>[ [F]][ [S]][ [E]][ [U]][ [-]] pfx=<prefix width px>
...
   memory=<serialized memory, field separator shown as '>'>
```

Markers: `[F]` focused, `[S]` selected, `[E]` expanded, `[U]` cannot be listed (unreadable, cycle or
too deep), `[-]` a folder known to have nothing to expand.

## Rules

- The seam only reads state or calls the same handlers a key or a click calls; it adds no behaviour.
- The probe also uses the existing seams of earlier features (WM_COMMAND for commands, dialog
  enumeration). Registry: the probe backs up the configuration key, restores it at the end and
  compares SHA-256 before and after (`Registry: restored; identical=True`).
