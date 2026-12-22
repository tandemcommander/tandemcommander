# Research

- **Type**: `CSalMaxPathBuffer` (feature 088, 70 uses in the core) for a buffer a function fills; `CSalHeapArray<T, N>`
  for another element type or size; `CSalPathBuf` / `CSalHeapString` for a built path. Alternative: a new string class for
  all - rejected: 940 sites use `char*` services with a size.
- **Growth check**: a list with one entry per buffer (file, function, name, size), not one total: a total lets a new
  buffer replace a removed one. Line numbers are left out (they move).
- **Stack**: 89 functions had a frame of 32 KB or more, the largest 592,232 bytes (`CProgressDialog::SetDlgTitle`)
  (`probe/frames_before.txt`, Debug objects at c206c9616). Release inlining only merges frames, so 0 long-path arrays in
  the source is the rule that holds for both.
- **Relative path**: `GetFullPathNameW` tells the needed size; the result is taken whole.
- **Change notification**: `FindFirstChangeNotificationW` got a path cut at 780 characters; it takes the `\\?\` form.
