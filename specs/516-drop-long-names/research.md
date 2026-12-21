# Research - 516 drop long names

## R1 - Where the limits come from

- Decision: a dropped path is taken when it has fewer than 32,767 UTF-16 units (`SAL_MAX_PATH_W`);
  the command line additionally keeps its own limit (`GetCmdLineLimit`, the system shell's command
  length, set as the field's text limit).
- Rationale: the maintainer's decision (lengths follow Windows, in UTF-16 units). The program opens,
  runs and changes to paths of that length (features 004, 012, 280).
- Alternatives: keep `MAX_PATH` and refuse longer ones with a message - rejected, a Windows path
  that Windows accepts would be refused.

## R2 - Narrow file lists

- Decision: decode from the ANSI code page with `MB_ERR_INVALID_CHARS`; invalid bytes refuse the
  drop.
- Rationale: the narrow `DROPFILES` format is code-page text by definition (`DragQueryFileW` on such a
  block decodes it with `CP_ACP`). The item forbids converting Unicode *to* the code page and treating
  code-page bytes as UTF-8. Refusing invalid bytes instead of substituting avoids "another file".
- Alternatives: no flags (substitution) - rejected (guessing).

## R3 - The viewer's HDROP

- Decision: `DragQueryFileW` with the length query, not the shared parser.
- Rationale: `WM_DROPFILES` hands an HDROP built by the shell in our process; the documented API
  reads it; the length query makes the cut impossible. (Feature 515's first build did the same; it
  was reverted to leave the site to this item.)

## R4 - Does an edit cut inserted text at its limit?

- Decision: check the fit before inserting a path (`EM_GETLIMITTEXT`), refuse with a message.
- Rationale: an edit control inserts only what fits its text limit on `EM_REPLACESEL` (documented
  behaviour of `EM_LIMITTEXT`: text beyond the limit is not inserted / `EN_MAXTEXT`), so a long path
  would be cut silently.

## R5 - Drop onto an existing user menu button

- Decision: heap buffers for the expanded program name and the remembered drop-target name.
- Rationale: `ExpandCommand` refuses a name that does not fit (no cut), `CreateIDropTarget` /
  `GetShellFolder` take long paths (012), so only the bar's own buffers limited it.

## R6 - Not drivable on the hidden desktop

- Drag & drop needs the real mouse; the clipboard is shared with the maintainer's session; a
  `WM_DROPFILES` HDROP must be allocated in the target process (feature 102). The proof is the pure
  reader in `saltests` plus the measurement program; the GUI rows are owed to a person.
