# Research - 524 byte limits kept

All measurements on Windows 11 Pro 10.0.26300, `LongPathsEnabled = 1`, with
`probe/m524.cpp` built twice (`m524_lpa.exe` with `probe/lpa.manifest` = long-path aware like
`tandemcommander.exe`, `m524.exe` without it). Folders of CJK letters (1 UTF-16 unit each) under
`%TEMP%\m524root`.

## R1 - A program's current folder (CreateProcessW `lpCurrentDirectory`, SetCurrentDirectoryW)

`m524_lpa.exe <root> cwd` / `m524.exe <root> cwd`:

| folder units | CreateProcess plain | CreateProcess `\\?\` | SetCurrentDirectory (lpa / not) |
|---|---|---|---|
| 200, 247, 248 | OK | OK | OK / OK |
| 258 | OK | FAIL 267 | OK / OK |
| 259 | FAIL 267 (`ERROR_DIRECTORY`) | FAIL 267 | OK / FAIL 206 |
| 260 ... 5,000 | FAIL 267 | FAIL 267 | OK / FAIL 206 |

- **Decision**: the current folder of a started program (an external archiver, a User Menu command,
  a viewer/editor) fits when the folder **with its trailing backslash** has at most 259 UTF-16 units
  (`MAX_PATH` with the terminator); long-path awareness of the parent does not change it. When it does
  not fit, the folder's short (8.3) form is used if that fits (the same folder - feature 518 used the
  short form in the same way), else the start is refused with a message.
- **Rationale**: Windows' own limit at this place; the short form makes deep folders work on volumes
  with 8.3 names ("better than Explorer", maintainer decision 3).
- **Alternatives**: refusing at once without the short form (works less often); `\\?\` form (fails
  earlier, measured).

## R2 - 7-Zip console program (`7z.exe` 22.01 x64), the external archiver of the default configuration

`m524_lpa.exe <root> 7z "C:\Program Files\7-Zip\7z.exe"`:

| what | units | result |
|---|---|---|
| `a` (pack) with the archive path of | 257, 258, 298, 998, 4,998 | archive created, exit 0 |
| `l` (list) of that archive | same | lists the member, exit 0 |
| `x -o<target>` with the target of | 259, 260, 300, 1,000, 5,000 | file extracted, exit 0 |
| `a` with the **working folder** of | 259 ... 5,000 | process not started (267) - R1 |
| `a -scsUTF-8 @list` with the list file and the listed name of | 268 ... 5,009 | archive created |

- **Decision**: 7-Zip takes archive, target and list-file paths up to Windows' long-path limit; it gets
  no limit of its own beyond the command line (32,767 units) and the working folder (R1).
- **RAR** (`Rar.exe`) is not installed on the machine and cannot be measured: it keeps Windows'
  classic limit, **259 UTF-16 units** (counted in units now, not bytes) for the archive name - the
  conservative answer (spec *Clarifications*); an Inbox item asks a person to measure it.
- The path *inside* an archive (`archiveRoot`) keeps its 259-byte limit: it lives in
  `CSalamanderDirectory`, shared with plug-ins (`plug-in-interface-for-long-paths`, out of scope).

## R3 - Icon of a file (`ExtractIconExW`, `SHGetFileInfoW`)

`m524_lpa.exe <root> icon` (a copy of `notepad.exe`):

| file units | ExtractIconEx plain | ExtractIconEx `\\?\` | SHGetFileInfo plain / `\\?\` |
|---|---|---|---|
| 200 | 2 icons | 2 icons | icon / none |
| 259 | 2 icons | fails | icon / none |
| 260, 300, 1,000 | fails | fails | icon (generic) / none |

- **Decision**: the User Menu icon file (read with `ExtractIconEx`) fits at 259 UTF-16 units; a longer
  path is read through its short form when that fits; otherwise no icon is read (the default icon is
  shown as for a missing file - nothing is cut).

## R4 - Command line of a started program

`CreateProcessW` takes a command line of up to 32,767 UTF-16 units including the terminator
(documented; `PACK_CMDLINE_MAXLEN` was 1,040 bytes). **Decision**: archiver and User Menu command
lines are built on the heap and checked in units against 32,766.

## R5 - Hand-over of `-L/-R/-A` between running copies (shared process list)

- `CProcessList` (`src/tasklist.h`, `#pragma pack(4)`): 3 x 4 + 500 x 56 (`CProcessListItem`) + 16 +
  `CCommandLineParams` 1,848 = **29,876 bytes**; the section is committed in pages, a view covers
  **32,768 bytes** (8 pages) - every copy, also an older one that created the block, leaves 2,892 bytes
  after the structure.
- `CProcessListItem::Reserved1` is always 0 in every Tandem Commander since 079; the process list name
  is scoped (feature 495), so only Tandem Commander copies of the same user and integrity level meet.
- **Decision**: append 16 bytes to `CCommandLineParams` (the last member of `CProcessList`):
  `LongPathsPID`, `LongPathsSize`, `LongPathsMapping` (handle value in the requesting process); raise
  `CCommandLineParams::Version` to 2 when they are valid. A copy of this version marks its own list
  item with a capability value in `Reserved1` (renamed `Capabilities`). A requester whose paths do not
  fit the 520-byte fields and whose receiver has the capability puts the three paths whole into an
  unnamed file mapping and names it in the new fields; the receiver's control thread duplicates the
  handle from the requester (`PROCESS_DUP_HANDLE`, same user and integrity level), copies the paths
  and closes it before it signals "done" (the requester waits for that signal). A receiver without
  the capability (an older copy) gets the request only when every path fits its fields; otherwise the
  requester refuses with "too long path" and nothing is sent. An older requester writes `Version = 1`
  (after its `memcpy`), so the new fields are ignored.
- The view size is checked (`VirtualQuery`, `SalIpcViewTrusted`) for the old size to open the list
  and for the new size before the new fields are used: a smaller block (never measured, but possible in
  principle) only disables the long hand-over.
- **Alternatives**: a 300 KB shared block (an older copy that created the block makes it small; the
  long paths would fail whenever an older copy started first); a named mapping per request (needs the
  trust checks of 495 for a new object class).

## R6 - Shared in-place list edit (`CEditListBox`)

Its edit takes `MAX_PATH` UTF-16 units (`EM_SETLIMITTEXT MAX_PATH`), its buffer holds `MAX_PATH` bytes:
259 CJK letters (777 bytes) cannot pass. **Decision**: buffer `3 * MAX_PATH` bytes (one unit is at most
3 bytes of UTF-8; a surrogate pair is 2 units / 4 bytes), the text measured in units (259 at most); every
owner (archiver auto-configuration, Find, User Menu, viewers/editors, plug-ins page, ...) is checked so
that none stores more than its own storage holds (refused, never cut).

## R7 - Rescue path

`Configuration.IfPathIsInaccessibleGoTo` is `char[MAX_PATH]` in the global `Configuration`; it is never
copied as a whole structure (`CConfiguration` has one global instance). **Decision**: a heap string
(`SAL_MAX_PATH_UTF8` bytes at most), `GetIfPathIsInaccessibleGoTo(path, size)` takes the buffer size;
plug-ins asking for `SALCFG_IFPATHISINACCESSIBLEGOTO` get the path when it fits the interface's
`MAX_PATH`, otherwise the Windows drive root as before (interface unchanged, nothing cut).

## R8 - What stays

- A plug-in built for an interface older than 107: 259 **bytes** (its own buffers) - item, Notes.
- An older running copy of the program: 519 **bytes** per path (its own shared fields) - the hand-over
  refuses longer paths for it.
- Paths inside archives and plug-in file-system paths (plug-in interface, out of scope).

## R9 - Starting a program by its own path (CreateProcessW, the program's path)

`m524_lpa.exe <root> exe` / `m524.exe <root> exe` (a copy of `where.exe`):

| program path units | long-path-aware parent | other parent |
|---|---|---|
| 200, 259 | started | started |
| 260, 300, 1,000 | FAIL 206 | FAIL 2 |

- **Decision**: a program the program starts (an external archiver, found by the archivers
  auto-configuration in a folder of its list) has Windows' classic limit, **259 UTF-16 units**, for its
  own path. The shared in-place list edit (259 units) therefore matches Windows' limit for the
  auto-configuration folders; the archivers' configured program paths are held for 259 units of any
  characters (`3 * MAX_PATH` bytes), not 261 bytes.
