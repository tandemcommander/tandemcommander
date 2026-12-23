# Fix log - 544-email-default-mail-app

Backlog item `email-files-subject-heap-overrun`. Newest last.

## Measured before (c72f1da87)

- The subject loop of `CSimpleMAPI::SendMail`, copied verbatim into `overrun.cpp` (names of 200 bytes and `a.txt`), `cl /fsanitize=address`:
  `ERROR: AddressSanitizer: global-buffer-overflow ... READ of size 200 ... 0 bytes to the right of global variable '<C++ string literal>'
  ... is ascii string ', '`. The same `memcpy` writes 200 bytes with about 10 left in the heap block.
- Reachable: `CFilesWindow::EmailFiles` (Ctrl+E) → `SimpleMAPISendMail` → `SendMail`; no condition besides two files.
- Registry of the reported machine, read only: `HKLM\Software\Clients\Mail` = `Microsoft Outlook`; the app of `mailto` is the Store app
  `Microsoft.OutlookForWindows`; its manifest declares `mailto`, `.eml` and a share target, no `windows.mailProvider`; `HKCR\.eml` belongs to
  classic Outlook, so opening an `.eml` "the ordinary way" would start classic Outlook again.
- `probe/measure_mail_app.cpp` (reads only): for a Store app `AssocQueryString(mailto)` gives no command and no executable, but its app id and name.
  `SHAssocEnumHandlers(".eml")` lists that app with the same app id, "recommended" = it registered the type; browsers and editors are listed too, not recommended.
- The system's `mapi32.dll` names `windows.mailProvider`, `AlwaysUseLegacyMapiRegistration`, `DLLPath`, `DLLPathEx`.
- Web reports (2024-2026) about new Outlook and `X-Unsent: 1`: opens as a draft; body or attachments missing in versions of 2025; a file saved as
  UTF-8 (with a byte order mark) failed where ANSI worked; a repeated `Message-ID` blocked the second sending; saving fixed in 1.2026.105.
  Thunderbird honours the header since 91. Nothing official.
