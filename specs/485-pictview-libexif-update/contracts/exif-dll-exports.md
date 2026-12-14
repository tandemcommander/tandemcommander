# Contract - EXIF.DLL exports (unchanged by 485)

| Ordinal | Export | Signature (exif.h) |
|---|---|---|
| @1 | ConvertUTF8ToUCS2 | `void WINAPI (const char*, LPWSTR)` |
| @2 | EXIFInitTranslations | as in exif.h |
| @3 | EXIFGetInfo | `BOOL WINAPI (const char*, int, EXIFENUMPROC, LPARAM)` |
| @4 | EXIFGetOrientationInfo | as in exif.h |
| @5 | EXIFGetVersion | `DWORD WINAPI ()` - returns 9 after 485 (was 8) |
| @6 | EXIFReplaceThumbnail | as in exif.h |
| @7 | EXIFReplaceThumbnailW | as in exif.h (142) |
| @8 | EXIFGetInfoW | as in exif.h (142) |

Checked after the build with `dumpbin /exports exif.dll` (names and ordinals identical to the
build of HEAD 26410254).

Callback values: `EXIFENUMPROC` keeps receiving `tagNum` = Exif tag, or MakerNote id + 0x5678
(+ counter for repeated ids); the text arguments are NUL-terminated and at most 255 bytes.
