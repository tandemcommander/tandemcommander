# Research - 544

Measurements: `fix-log.md`. Decisions:

- **R1 The default mail app** - `AssocQueryStringW(ASSOCF_IS_PROTOCOL, "mailto")`: executable, app id, display name; `OpenWith.exe` or a failure = none.
  Alternatives: `Software\Clients\Mail` (old, not what Settings show), `UserChoice` directly (undocumented).
- **R2 Is it a Simple MAPI client?** - the clients of `HKCU` / `HKLM\Software\Clients\Mail` whose own `mailto` (or `open`) command starts the same
  program file (compared as files, not as text; `rundll32.exe` never matches).
  - Its own DLL (`DLLPath`) is loaded directly, as `mapi32.dll` does, so the selected client does not matter.
  - A client whose `DLLPath` is `mapi32.dll` or that has `DLLPathEx` (classic Outlook) works only through the system's `mapi32.dll`, therefore only when it is the selected client.
- **R3 Names on the Simple MAPI route** - `MAPISendMailW`. Where the client itself may lack it (own DLL without the export, or behind `mapi32.dll`), only names
  the code page carries exactly are given; a path of 260 or more characters never. Otherwise R4.
- **R4 Everything else** - an unsent message file (`X-Unsent: 1`) opened by the handler of `.eml` that belongs to the same app
  (`SHAssocEnumHandlers`, `IAssocHandler::Invoke`; app id for Store apps, program file for others; only handlers that registered the type).
  Never `ShellExecute` on the file: `.eml` may belong to classic Outlook (it does on the reported machine).
  Alternatives: the Share dialog (asks for the app again, not in Thunderbird), `mailto:` (no attachments), `ms-outlook:` (undocumented).
- **R5 The message file** - pure ASCII without a byte order mark; `multipart/mixed`; the text as HTML (reports: plain text lost more in new Outlook); attachments as base64
  `application/octet-stream`; names as Thunderbird writes them: RFC 2047 in `Content-Type; name`, RFC 2231 in `Content-Disposition; filename*`; a `Message-ID` of random digits,
  new for every message (reports: missing = no saving, repeated = no second sending); no `From`, `To`, `Date`; nothing about the program or the user.
- **R6 Where and how long** - `%TEMP%\TandemCommanderMail\<32 hex digits>.eml`, one hour; removed at start, exit, use and by a timer. Only names of exactly that form, never
  through a link. Not `GetUserDataFolderW`: the file is not kept.
- **R7 Which thread** - the message file is written on the main thread with the wait window and Esc, like the listing of folders just before it. The Simple MAPI call
  stays on its own thread (the call lasts as long as the window of the mail program); its failure is posted to the main window, which shows it when it is free.
