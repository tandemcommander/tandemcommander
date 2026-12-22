# Contract: plug-in interface 113 - paths longer than 259 bytes (feature 528)

`LAST_VERSION_OF_SALAMANDER` 112 -> **113**. Append-only: methods at the **end** of `CPluginFSInterfaceAbstract`,
`CPluginInterfaceForFSAbstract` (`spl_fs.h`) and `CPluginInterfaceForArchiverAbstract` (`spl_arc.h`). These three are
implemented by the **plug-ins** and called only by the program, so every new method has a body in the header (not pure):
a plug-in that is only rebuilt compiles unchanged and behaves as before. No existing method changes. History entry in `spl_vers.h`.

## 1. Who gets long paths

| Plug-in | File system paths | Paths inside archives |
|---|---|---|
| built for less than 113 | old limits; the program never calls a new method (its tables do not have them) | old limits |
| built for 113, nothing declared | old limits (the default answer is `MAX_PATH`) | old limits |
| built for 113, declared | the limits of section 2 | the limits of section 2 |

"Old limits": exactly what the program did in 112, including its refusals. In particular the program never passes such a
plug-in a user part of `MAX_PATH` bytes or more, in **any** method (also `IsOurPath`, `IsCurrentPath`, `ChangePath`,
`GetDropEffect`, `GetAllowedDropEffects`), and never uses a longer one as its path.

## 2. The limits

- A path of a file system, `fsName:userPart`: at most 32,767 UTF-16 units (as Windows counts them) and it fits
  `SAL_MAX_PATH_UTF8` bytes with the terminator. `fsName` stays below `MAX_PATH` bytes.
- A path inside an archive (folder part and name together): the same number. A folder's name in it: at most 255 units.
  A file's name: as in 112 (at most 255 units; below 780 bytes). At most `SAL_LISTING_MAX_DEPTH` folders deep.
- All sizes are in **bytes with the terminator**. All texts are UTF-8 (WTF-8).
- Over the limit = refused; nothing is ever cut. A method that cannot give its text whole returns failure.

## 3. CPluginInterfaceForFSAbstract, in this order

```cpp
// the size in bytes of the space for a user part this plug-in works with, for all its file systems. MAX_PATH = the old
// limits. A plug-in that returns more implements the methods ...Ex below and in CPluginFSInterfaceAbstract, and takes a
// user part of up to this size (without the terminator: size - 1) in every method that has one.
// The program limits the answer to MAX_PATH ... SAL_MAX_PATH_UTF8. A constant; asked once after the plug-in is loaded.
virtual int WINAPI GetPathBufferSize() { return MAX_PATH; }

// as ConvertPathToInternal / ConvertPathToExternal; 'fsUserPart' has 'size' bytes. FALSE = the result does not fit;
// the content of 'fsUserPart' is then not used
virtual BOOL WINAPI ConvertPathToInternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size)
virtual BOOL WINAPI ConvertPathToExternalEx(const char* fsName, int fsNameIndex, char* fsUserPart, int size)
```

Default of the two: `size >= MAX_PATH` and the text shorter than `MAX_PATH` -> the old method, TRUE; else FALSE.

## 4. CPluginFSInterfaceAbstract, in this order

Called instead of the old method when the plug-in declared more than `MAX_PATH`, and only then.

```cpp
virtual BOOL WINAPI GetCurrentPathEx(char* userPart, int userPartSize)
virtual BOOL WINAPI GetRootPathEx(char* userPart, int userPartSize)

// as ChangePath; 'cutFileName' (may be NULL) has 'cutFileNameSize' bytes. A name that does not fit: 'cutFileName' = ""
virtual BOOL WINAPI ChangePathEx(int currentFSNameIndex, char* fsName, int fsNameIndex, const char* userPart,
                                 char* cutFileName, int cutFileNameSize, BOOL* pathWasCut, BOOL forceRefresh, int mode)

virtual BOOL WINAPI QuickRenameEx(const char* fsName, int mode, HWND parent, CFileData& file, BOOL isDir,
                                  char* newName, int newNameSize, BOOL& cancel)
virtual BOOL WINAPI CreateDirEx(const char* fsName, int mode, HWND parent, char* newName, int newNameSize, BOOL& cancel)

// as CopyOrMoveFromFS / CopyOrMoveFromDiskToFS; 'targetPath' has 'targetPathSize' bytes and holds fsName:userPart, a
// Windows path or (modes 3 and 5) two strings; the second terminator counts
virtual BOOL WINAPI CopyOrMoveFromFSEx(BOOL copy, int mode, const char* fsName, HWND parent, int panel,
                                       int selectedFiles, int selectedDirs, char* targetPath, int targetPathSize,
                                       BOOL& operationMask, BOOL& cancelOrHandlePath, HWND dropTarget)
virtual BOOL WINAPI CopyOrMoveFromDiskToFSEx(BOOL copy, int mode, const char* fsName, HWND parent, const char* sourcePath,
                                             SalEnumSelection2 next, void* nextParam, int sourceFiles, int sourceDirs,
                                             char* targetPath, int targetPathSize, BOOL* invalidPathOrCancel)
```

Defaults (a declared plug-in that forgot one): the old method when the size is at least the old one and the text given in
fits the old size; otherwise the refusal that does nothing: FALSE for the first three; TRUE with `cancel` /
`cancelOrHandlePath` / `invalidPathOrCancel` = TRUE for the operations. So no old method ever writes past its space.

The methods that already name the size of their space (`GetFullName`, `GetFullFSPath`, `CompleteDirectoryLineHotPath`,
`GetPathForMainWindowTitle`) stay; a declared plug-in gets a larger size in them. `GetFullFSPath` must respect `pathSize`.

The program uses at least these sizes for a declared plug-in: user part = the declared size; `cutFileName`, `newName` and
`targetPath` = `SAL_MAX_PATH_UTF8` (`targetPath` one byte more, for the second terminator).

## 5. CPluginInterfaceForArchiverAbstract

```cpp
// the size in bytes of the space for a path inside an archive this plug-in works with ('archiveRoot', 'nameInArchive',
// names from the enumeration functions, 'path' of CSalamanderDirectoryAbstract::AddFile / AddDir). MAX_PATH = the old
// limits. Limited and asked as GetPathBufferSize
virtual int WINAPI GetArchivePathBufferSize() { return MAX_PATH; }
```

A declared archiver:
- `AddFile` / `AddDir` of the `dir` given to `ListArchive`, and of an object from `AllocSalamanderDirectory`, take paths up
  to the limit; still FALSE for a longer one (the caller frees the item and goes on or stops, as before);
- the enumeration functions give names (relative to `archiveRoot` or to the source path) up to the limit instead of
  leaving them out; `CPluginDataInterfaceAbstract::GetFileDataForNewDir` gets the whole path;
- the archive root given to `PackToArchive` may be as long.

The disk folder `targetDir` and names in it follow the rules they have (interface 107); a target that gets too long is the
plug-in's to refuse.

## 6. Services of the program

`ChangePanelPathToPluginFS` takes a user part up to the limit of the plug-in that owns `fsName`; longer = failure as for
a path that cannot be opened (`CHPPFR_INVALIDPATH`), with the message it had. `suggestedFocusName` is used whole or not at
all. `GetPanelPath` and the others that name a size are unchanged: a text that does not fit is a failure, never cut.

## 7. What is stored

A path below `MAX_PATH` is stored as before. A longer user part is stored so that an older version reads the rest of its
settings: section *Stored values* of `data-model.md`.
