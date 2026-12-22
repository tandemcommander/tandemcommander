# Research

## Table 1: sites and decisions

| # | Site | Defect | Decision |
|---|---|---|---|
| F1 | `fileswn6.cpp` GetADSStreamsNames, `dialogs6.cpp` CConfirmADSLossDlg | names through CP_ACP, list cut at 5,000 bytes; unreadable names = no question | heap text, UTF-8 to the dialog, unreadable = the question with a generic text |
| F2 | `editwnd.cpp` GetCmdLineLimit, WindowProc | COMSPEC by the A call; limit in bytes; policy asked with the quotes | `SalGetEnvVarU8`, units, policy before the quotes |
| F3 | `shellib.cpp` GetSHObjectName | CP_ACP, cut | whole UTF-8 on the heap |
| F4 | `shares.cpp` Refresh, GetUNCPath, `dialogs6.cpp` DeleteShare | CP_ACP when it does not fit; computer name by the A call | `SalWToU8Alloc`, `GetComputerNameW`, heap name |
| F5 | `geticon.cpp` | a code-page copy for a comparison with "*" | compare wide |
| F6 | `pack1.cpp` PackListName | a name the OEM code page lacks is re-read as ANSI | refuse; bytes that are not UTF-8 as before |
| F7 | `codetbl.cpp` MsgPath | long path read as ANSI | the shared conversion |
| F8 | `shellib.cpp` name comparison | wide name to CP_ACP | compare wide |
| F9 | `geticon`, `shellib`, `salamdr2`, `salshelllink.h`, `fileswn1`, `shiconov` | low memory = read as ANSI | the shared conversion |
| F10 | `packac.cpp`, `dialogs.cpp` progress title | a text that does not fit is read as ANSI | cut at a whole character (display only) |
| F11 | `shellib.cpp` CTextDataObject | CF_TEXT gives UTF-8 bytes | code-page text, as the format says |
| F12 | `mainwnd3.cpp` help error | text to CP_ACP in a UTF-8 message | UTF-8 |
| P1 | PictView IDS_LOADEXIF message | path to CP_ACP | UTF-8 |

## Decisions

- **Unreadable streams**: ask. Alternative "refuse the copy" rejected: the user can still decide to go on.
- **Text of unknown origin**: strict UTF-8 first, then the code page. Alternative "always UTF-8" rejected: old plug-ins give code-page text.
- **A build gate for new code-page lines**: rejected; the item asks for a sorting, and file calls are already refused by the compiler (520, 521).
- **activeCodePage**: `recommendation.md`, written from the table.
