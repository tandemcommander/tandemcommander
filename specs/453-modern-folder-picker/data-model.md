# Data model - feature 453

No stored data. One value object of the pure rule:

## Start folder candidate

| Field | Meaning |
|---|---|
| text | the caller's start folder (UTF-16; converted from UTF-8 / code page by the caller) |
| normalized | the absolute folder the picker tries first, or none |
| root length | units of the root that is never removed: `X:\` = 3, `\\server\share` = its length |

Rules (`SalFolderPickStartW`):
- accepted forms: `X:`, `X:\...`, `\\server\share[\...]`, the same with `\\?\` / `\\?\UNC\`;
  `/` counts as `\`; doubled separators after the root collapse; everything else (relative,
  `\\server` alone, `ftp://...`, empty) -> none;
- trailing separators removed except the root's; `X:` -> `X:\`; the drive letter is kept as
  given.

Transitions (`SalFolderPickParentW`): remove the last component; at the root -> no parent
(FALSE). The caller walks normalized -> parent -> ... -> root and takes the first existing
directory.
