# Contract - SalUndeleteItemNameUsableU8 (src/common/salundeletedisk.h, header-only)

`BOOL SalUndeleteItemNameUsableU8(const char* name)` - TRUE when `name` (UTF-8, a deleted file's or
folder's own name as read from a volume) can be joined to a restore target as ONE path component.

- FALSE: NULL, "", any `\`, `/` or `:`, a name made only of dots and spaces (".", "..", "...", ".. ", " ").
- TRUE: every other name - names starting or ending with dots or spaces when another character is
  present (".hidden", "a.", "x "), bytes >= 0x80 (never a separator), characters Windows forbids
  otherwise (`*`, `?`, `"`, `<`, `>`, `|`, control characters: the file system refuses them itself).
- Equal to `SalCacheTmpNameIsOneComponentU8` (feature 477) for every input; differs from
  `SalUndeleteStreamNameUsableU8` (491) only on dots-and-spaces names.

Callers: `CopyFile` (restore, not View) and `CopyDir` of `src/plugins/undelete/fs2.cpp`, on the name as
listed and on the name chosen after the FAT first-character repair; `CFileList::RenameDuplicateFiles` (a
refused name is not numbered).
