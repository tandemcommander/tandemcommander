# Contract: plug-in interface 114 - thumbnails of a file system

Append-only: two methods with bodies at the end of `CPluginDataInterfaceAbstract` (`spl_com.h`). The core calls them only when the plug-in was built for
interface 114 or later, only for a panel of a plug-in file system, only in the *Thumbnails* view.

```cpp
virtual BOOL WINAPI CanHaveThumbnail(const CFileData* file) { return FALSE; }
virtual BOOL WINAPI LoadThumbnail(const CFileData* file, int thumbWidth, int thumbHeight,
                                  CSalamanderThumbnailMakerAbstract* thumbMaker) { return FALSE; }
```

| | `CanHaveThumbnail` | `LoadThumbnail` |
|---|---|---|
| thread | main, at most once per file of a new listing (hidden, filtered and ambiguously named files are not asked about) | the thread that reads icons |
| may wait | no | yes, but it must return within about 100 ms after `thumbMaker->GetCancelProcessing()` is TRUE: a change of the path waits for it |
| `file` | item of the panel's listing | the same item; valid during the call |
| result | TRUE = ask for a thumbnail later | TRUE = the thumbnail was handed to `thumbMaker` (`SetParameters`, `ProcessBuffer`); FALSE = there is none, the icon of the type stays |

Icons of the type `pitFromRegistry` are required (the icon shown without a thumbnail comes from the system). Folders are never asked.
Thumbnails are kept over a refresh while name, size and time of the file are the same; a plug-in that gives size or time only through its own columns
(`VALID_DATA_PL_*`) has them read again.

Compatibility: a plug-in built for 113 or older is never asked; its *Thumbnails* view shows icons as before. A plug-in that requires 114 refuses an
older core by the usual version check of its entry point (Portables does); one that asks for less runs there without thumbnails.
