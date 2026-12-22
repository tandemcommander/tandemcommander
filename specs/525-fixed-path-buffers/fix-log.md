# Fix log - 525-fixed-path-buffers

## Before (c206c9616)

- `python tools/check_path_buffers.py --list`: 940 fixed path-sized arrays (826 local, 85 members, 14 globals, 15 static), 128 of the long-path size.
- `probe/frames.py` on the Debug objects: 89 functions with a frame of 32 KB or more, largest 592,232 bytes (`probe/frames_before.txt`).
- `SalPathToWExtAlloc` refuses a relative path of 520+ units (WCHAR full[2 * MAX_PATH]).
- `snooper.cpp` cuts a panel path at 780 characters (converted through CP_ACP then): the panel's automatic refresh is lost there.

