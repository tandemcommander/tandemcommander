# Data model: 529

| Entity | Where | Fields (after) | Rules |
|---|---|---|---|
| FTP disk work | `CFTPDiskWork` (`src/plugins/ftp/operats.h`) | `char* Path`, `char* Name` (heap, owned), `TooLong`; `NameCut` removed | `TooLong` = `!SalPathJoinFitsU8(Path, Name)`; copy-in duplicates, copy-back skips Path/Name; allocation failure -> `ITEMPR_LOWMEM` |
| File to close | `CFTPFileToClose::FileName` | heap `char*` | the whole joined path; freed in the destructor |
| Data connection's target | `CDataConnectionSocket::TgtDiskFileName` (`datacon.h`) | heap `char*` + `TgtDiskFileNameTooLong` | too long = does not fit R1 |
| Batch Rename options | `CRenamerOptions` (`crenamer.h`) | `NewName`, `SearchFor`, `ReplaceWith` of `REN_MAX_PATTERN` bytes | the field takes 32,767 units; stored per `contracts/registry-values.md`; instances: the global `LastOptions`, the heap dialog's member - never on a stack |
| Panel folder | `CRenamerDialog::Root` | `REN_MAX_NAME` bytes | refused before the dialog only when it does not fit R1 |
| Manual lines | new `CManualLines` (renamer `utils.h`) | UTF-16 copy of the edit, heap array of line starts | split at CR LF / CR / LF; rebuilt on change |
| Subfolder walk | `LoadSubdir` (rendlg.cpp) | heap stack of `{path, find handle}` | no depth guard; a path over R1 -> the existing refusal |

State transitions of an FTP item are unchanged; the only new transition is a failed allocation of
the disk work's strings -> `sqisFailed` with `ITEMPR_LOWMEM`.
