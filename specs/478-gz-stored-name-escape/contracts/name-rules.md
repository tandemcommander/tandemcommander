# Contract - names of the TAR plug-in made safe (feature 478)

Header: `src/common/salarcname.h` (header-only, pure, UTF-8).

## `bool SalArcCleanPathComponentsU8(const char* in, char* out, size_t outSize)`

- `in`: a path normalized by `SalTarNormalizeNameU8` (components separated by single `\`, no
  leading separator, no `.` / `..` components, optional trailing `\`).
- `out`: each non-empty component cleaned by the one-name rule (`SalArcNameDetail::CleanOneName`
  semantics: forbidden characters and control characters -> `_`, trailing dots / spaces -> `_`,
  device name -> `_` prefix); every `\` copied as is (so the trailing folder mark and the number of
  components are kept). A `/` in `in` is treated as a separator and copied as `\`.
- Size: `outSize >= 2 * strlen(in) + 2` always suffices. Returns false (and `out[0] = 0` when
  `outSize > 0`) only when `out` is too small or `in` / `out` is NULL.
- Idempotent; a path whose every component is already safe is copied byte for byte.
- Empty `in` -> empty `out`, true (the caller's "empty name" rules apply, features 394 / 395).

## `bool SalArcStoredFileNameU8(char* name, size_t size)`

- `name`: a stored file name (UTF-8), in a buffer of `size >= strlen(name) + 2` bytes.
- Keeps the part after the last `\` or `/`, moved to the start of the buffer.
- When that part is empty, `.` or `..`: returns false - the caller ignores the stored name (uses
  the archive's own name). `name` is then unspecified.
- Otherwise cleans it in place by `SalArcCleanItemName` and returns true. Never fails for a usable
  part (the device prefix fits by the size contract; if it did not, the first letter becomes `_`).
- A safe one-component name is left byte for byte.

## Callers

- `CDecompressFile::SetOldName` (tar plug-in, `fileio.cpp`) - the stored gzip name.
- `CArchive::ReadArchiveHeader` (tar plug-in, `untar.cpp`) - member names and normalized link names.
