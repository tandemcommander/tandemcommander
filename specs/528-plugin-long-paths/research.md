# Research - 528 plug-in long paths

## R1 Declaration of the plug-in
- Decision: a method with a body in the header at the plug-in level, returning a size; default `MAX_PATH`.
- Rationale: `ConvertPathToInternal` / `External` are called before a file system object exists. The version alone is not
  enough: a third-party plug-in that is merely rebuilt still has `MAX_PATH` buffers. The method has a body, so such a plug-in compiles.
- Alternatives: a flag in `GetSupportedServices` (per object, too late); the version number (overflows rebuilt plug-ins).

## R2 New methods or a larger space for the old ones
- Decision: new methods with sizes; the maintainer decided the old ones do not change.
- The program's wrappers (`CPluginFSInterfaceEncapsulation`, `CPluginInterfaceForFSEncapsulation`) take the size and pick
  the method. No other place of the program decides by version. An old plug-in gets a local `MAX_PATH` space through the wrapper.

## R3 Length rule
- Decision: `src/common/salfspathfits.h`, pure: whole path at most 32,767 UTF-16 units and below `SAL_MAX_PATH_UTF8` bytes; user part
  below the declared size; an old plug-in: user part below `MAX_PATH` bytes, as measured in 112. Checked by `saltests`.

## R4 Archives
- The methods pass constant pointers; only the listing (`sallistingname.h`), `FindDir` (`arcPath[MAX_PATH]`, unchecked copy, safe
  only thanks to the listing rule) and the enumeration (`_PanelSalEnumSelection`, four `MAX_PATH` fields) limit them.
- Decision: a limit per listing object, inherited by its sub-folders, set by the program before `ListArchive` and in
  `AllocSalamanderDirectory`; a limit per enumeration, taken from the plug-in that gets it.
- Depth: `CSalamanderDirectory` and plug-ins walk folders by recursion. A path of 98,301 bytes can be 16,383 folders deep, and an
  archive is foreign data: the stack must not overflow. Decision: the program's own walks along one path become loops; the tree
  walks (destructor, sizes, release of data) are measured, and `SAL_LISTING_MAX_DEPTH` refuses a deeper item with a safe margin.
- External archivers: unchanged (they do not use the interface).

## R5 Buffers in the program
- Decision: `CSalMaxPathBuffer` / `CSalHeapString` as in 525, NULL checked. `path_buffers.tsv` lines are removed with the buffers.

## R6 Stored values
- Decision: no format change. `CPathHistory::LoadFromRegistry` of 0.6.1 reads `SAL_MAX_PATH_UTF8` bytes and stops at the first value
  that does not fit, so a longer item is not saved. Tabs read twice that size.

## R7 Plug-ins
- Declared: ftp, sftp, regedt, portables, undelete, folders; archives zip, 7zip, tar, uncab, uniso - each only when all its
  user part buffers are converted. One that cannot be converted safely stays undeclared, with the reason in `fix-log.md`.
- Not declared: nethood, demoplug (shows how, in a comment and code), automation, unchm, unmime, unole, unrar (off or sample).
- Registry Editor: its own key path limit (`MAX_FULL_KEYNAME`) is looked at in its task.
- Local disk paths in FTP and the target folder of an extraction stay with their own backlog items.

## R8 Old plug-in control
- Decision: `regedt.spl` and `zip.spl` of the build at ea4a42b4f (interface 112) are kept outside the tree before any change and run
  in the new program. The plug-ins of the tree require the program's version *or newer*, so a 112 one loads.
