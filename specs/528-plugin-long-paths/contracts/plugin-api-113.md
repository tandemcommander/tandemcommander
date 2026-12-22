# Contract: plug-in interface 113 - paths longer than 259 bytes (feature 528)

`LAST_VERSION_OF_SALAMANDER` 112 -> **113**. Append-only: methods at the **end** of `CPluginFSInterfaceAbstract`,
`CPluginInterfaceForFSAbstract` (`spl_fs.h`) and `CPluginInterfaceForArchiverAbstract` (`spl_arc.h`). These three are
implemented by the **plug-ins** and called only by the program, so every new method has a body in the header (not pure):
a plug-in that is only rebuilt compiles unchanged and behaves as before. No existing method changes. No new method is an
overload of an existing name (the compiler groups overloads and would move the table). History entry in `spl_vers.h`.
Reviewed before the code by two independent readers (`fix-log.md`, *Contract review*).

## 1. Who gets long paths

"Built for" = the version the program computes at load (`CPluginData::BuiltForVersion`: the higher of the required and the SDK version).

| Plug-in | File system paths | Paths inside archives |
|---|---|---|
| built for less than 113 | old limits; the program never calls a new method (its tables do not have them) | old limits |
| built for 113, nothing declared | old limits (the default answer is `MAX_PATH`) | old limits |
| built for 113, declared | section 2 | section 2 |

**Old limits** = what the program did in 112, refusals included:

- a user part given as a path (`IsOurPath`, `IsCurrentPath`, `ChangePath`, both conversions): below `MAX_PATH` bytes;
- `targetPath` of the two copy methods: the whole text with its terminators within `2 * MAX_PATH`; `newName`: `MAX_PATH`
  (`QuickRename`), `2 * MAX_PATH` (`CreateDir`); `GetFullName` and the other methods with a size: the sizes of 112.

**Each call is judged by the plug-in that receives it**, not by the one the path belongs to (a drag from an old file system
to a declared one; an archive listed by one plug-in and edited by another). A text over the receiver's limit is not passed:

| Method | Instead of the call |
|---|---|
| `IsOurPath`, `IsCurrentPath` | FALSE |
| `ChangePath`, `CopyOrMoveFromFS`, `CopyOrMoveFromDiskToFS`, archive operations | "The path specified is too long.", refused before anything is done |
| `GetDropEffect`, `GetAllowedDropEffects` | no drop |
| `AcceptChangeOnPathNotification` with a path of a plug-in's file system | not told (disk paths as in 112) |

The limit of a plug-in is known only once it is loaded: a user part of `MAX_PATH` bytes or more is judged after loading.

`targetPath` of the copy methods is limited for a declared plug-in by `targetPathSize` alone, not by its own declaration: it may name a
folder of a disk.

Deliberately different for an old plug-in (its `GetFullName` may answer up to 519 bytes, but no method of it takes such a path): an item whose
whole path does not fit the old limit is not opened in a new tab and its name is not copied to the clipboard (both say so), and it is not
dragged from the directory line. In 112 such a tab or text named a path the plug-in could not open.

## 2. The limits

- A path of a file system, `fsName:userPart`: at most 32,767 UTF-16 units (as Windows counts them) and it fits
  `SAL_MAX_PATH_UTF8` bytes with the terminator. `fsName` stays below `MAX_PATH` bytes.
- A path inside an archive (folder part, backslash, name): the same number; every folder in it at most 255 units; at most
  `SAL_LISTING_MAX_DEPTH` folders. An item with **no** folder part, and a file's name: as in 112.
- All sizes are in **bytes with the terminator**. All texts are UTF-8 (WTF-8). Nothing is ever cut.

## 3. CPluginInterfaceForFSAbstract, in this order

```cpp
// the size in bytes of the longest user part this plug-in works with, terminator included, for all its file systems.
// MAX_PATH = the old limits. A plug-in that returns more implements the methods ...Ex below and those in
// CPluginFSInterfaceAbstract. Limited by the program to MAX_PATH ... SAL_MAX_PATH_UTF8; a constant, asked once after loading.
virtual int WINAPI GetPathBufferSize() { return MAX_PATH; }

// as ConvertPathToInternal / ConvertPathToExternal; 'fsUserPart' has 'size' bytes. FALSE = the result does not fit;
// 'fsUserPart' is then not used: the program treats the whole path as too long (never shows or keeps the other form)
virtual BOOL WINAPI ConvertPathToInternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) { return FALSE; }
virtual BOOL WINAPI ConvertPathToExternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size) { return FALSE; }
```

## 4. CPluginFSInterfaceAbstract, in this order

Called **instead of** the old method when the plug-in declared more than `MAX_PATH`, and only then. A plug-in obeys the size
in the argument, never its own declaration (behind `fsName:` in one buffer less may be left; at least `MAX_PATH`).
The default bodies refuse without calling the old method: it may write more than the size given.

```cpp
// FALSE = failure, also when the path does not fit
virtual BOOL WINAPI GetCurrentPathEx(char* userPart, int userPartSize) { return FALSE; }
virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize) { return FALSE; }

// as ChangePath; 'cutFileName' (may be NULL) has 'cutFileNameSize' bytes, a name that does not fit is given as "".
// The plug-in never enters a path GetCurrentPathEx could not return in the declared size: in mode 3 it refuses it with a
// message (FALSE), in modes 1 and 2 it shortens the path as for one that cannot be opened
virtual BOOL WINAPI ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex, const char* userPart,
                                 char* cutFileName, int cutFileNameSize, BOOL* pathWasCut, BOOL forceRefresh, int mode)
                                 { return FALSE; }   // default: also cutFileName = "" and pathWasCut = FALSE when given

// as QuickRename / CreateDir. After a success a name for the focus that does not fit is given as "" and the result stays
// TRUE. On an error (mode 2) a corrected text that does not fit is not written: 'newName' stays as it came
virtual BOOL WINAPI QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                  char* newName, int newNameSize, BOOL& cancel) { cancel = TRUE; return FALSE; }
virtual BOOL WINAPI CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize, BOOL& cancel)
                                { cancel = TRUE; return FALSE; }

// as CopyOrMoveFromFS; 'targetPath' has 'targetPathSize' bytes; in modes 3 and 5 it holds two strings, both terminators
// count. The focus name after a success: as QuickRenameEx
virtual BOOL WINAPI CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs, char* targetPath, int targetPathSize,
                                       BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
                                       { cancelOrHandlePath = TRUE; return TRUE; }

// as CopyOrMoveFromDiskToFS. Mode 1: FALSE when the target does not fit; 'invalidPathOrCancel' is NULL there
virtual BOOL WINAPI CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent, const char* sourcePath,
                                             SalEnumSelection2 next, void* nextParam, int sourceFiles, int sourceDirs,
                                             char* targetPath, int targetPathSize, BOOL* invalidPathOrCancel)
                                             // default: mode 1 FALSE; else TRUE and *invalidPathOrCancel = TRUE when not NULL
```

- `cutFileName` and `newName` have at least `2 * MAX_PATH` bytes; `targetPath` at least `SAL_MAX_PATH_UTF8 + 4`
  (a backslash, `*.*` and the second terminator behind the longest path).
- The names `next` gives (and their DOS names) keep the limits of 112 for every file system plug-in: they are local disk names.
- A name for the focus of 780 bytes (`SAL_FIND_NAME_U8`) or more is not used.
- Methods that already name a size: `GetFullName` - FALSE when it does not fit. `GetFullFSPath` - does not fit: the plug-in
  shows the message and returns TRUE with `success` = FALSE (FALSE means "not implemented"); it must respect `pathSize`.
  `CompleteDirectoryLineHotPath` - does not fit: `path` stays as it came. A declared plug-in gets `SAL_MAX_PATH_UTF8` in all three.

## 5. CPluginInterfaceForArchiverAbstract

```cpp
// the size in bytes of the longest path inside an archive this plug-in works with, terminator included. MAX_PATH = the
// old limits. Limited and asked as GetPathBufferSize
virtual int WINAPI GetArchivePathBufferSize() { return MAX_PATH; }
```

A declared archiver gets paths up to the limit in: `archiveRoot`, `nameInArchive`; the names of the enumeration functions in
every mode, relative to the archive root or to the source folder (DOS names too); `GetFileDataForUpDir`,
`GetFileDataForNewDir` and `SetupView` of `CPluginDataInterfaceAbstract`. It gives them in `AddFile` / `AddDir`.

`AddFile` / `AddDir` (of the object given to `ListArchive` and of one from `AllocSalamanderDirectory`, which has the limit
of the calling plug-in; without an archiver interface, or during the entry call: the old one):

- the whole path is checked before any folder is made; a refused item leaves the listing unchanged and is freed by the caller;
- after FALSE, `GetLastError()` read at once is `ERROR_FILENAME_EXCED_RANGE` for an item refused for its length or depth (skip it,
  tell the user once, go on) and `ERROR_NOT_ENOUGH_MEMORY` otherwise. In older versions of the program it says nothing.
- `SAL_LISTING_MAX_DEPTH` is defined in `spl_com.h`: it holds for every listing (255 bytes cannot get there). A plug-in walks a
  listing in a loop: a recursion this deep leaves about 700 bytes of the main thread's stack for one level (measured: the
  program's own recursion of destructors overflowed it in a Debug build and became a loop).

`targetDir` keeps its limit (interface 107, feature 525); a target file that gets too long is the plug-in's to refuse.
External archivers keep their limits: an `archiveRoot` over the old limit is refused before the archive is touched.

## 6. Services of the program

`ChangePanelPath`, `ChangePanelPathToPluginFS`, `ChangePanelPathToDetachedFS`, `ChangePanelPathToArchive`, `FocusNameInPanel`
and `SalParsePath` take paths up to section 2, judged by the plug-in that owns the target; longer = the failure and the
message they had. `suggestedFocusName` is used whole or not at all. `GetPanelPath`: unchanged - a path that does not fit is
FALSE, never cut. Clipboard and drag data carry a path whole or not at all.
`CallPluginOperationFromDisk`: the names keep the limits of 112.

## 7. What is stored

Formats do not change: tabs and histories have read values of at least `SAL_MAX_PATH_UTF8` bytes since 0.5 (measured in
the sources of 0.6.1); an older version that opens such a path refuses it with its message. A history item whose whole text
is `SAL_MAX_PATH_UTF8` bytes or more (an archive with a very long name and inner path) is not saved: reading would end at it.
