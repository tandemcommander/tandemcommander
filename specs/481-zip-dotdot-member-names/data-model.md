# Data model - 481

| Entity | Where | Notes |
|---|---|---|
| Stored name | central directory header (`CFileHeader` + `NameLen` bytes) | legacy code page or UTF-8; never changed by listing or extraction; copied unchanged when delete / add rewrite the archive |
| Converted name | `ProcessName` local (`sour`) | UTF-8, up to `MAX_HEADER_SIZE - 1` bytes (the pre-481 conversion cap stays) |
| Cleaned name | `ProcessName` output (`ZIP_NAME_BUFFER_SIZE` buffer) | `SalZipCleanMemberName(converted)`; relative, components separated by `\`, every component clean by 087's rule; length may exceed the stored one; what the panel shows and every operation uses |
| Folder mark | `CFileHeader::ExternAttr` | `FILE_ATTRIBUTE_DIRECTORY` set when the converted name ended with a separator (as before) |
| Member identity | `CZIPFileData::ItemNumber` | central-directory index; unchanged |

State transitions: none.
