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

## Measured in Windows Sandbox (26100, code page 1250): `probe/mail544_measure_in.ps1` with the stand-in clients `probe/fakemapi.cpp`

| Question | Result |
|---|---|
| Which client does `mapi32.dll` call? | the default value of `Software\Clients\Mail`, although `mailto` belonged to Edge - so never the default mail app as such |
| UTF-8 names through `MAPISendMail` (the program before) | the client gets the UTF-8 bytes; it finds neither `žluť α 日.txt` nor `voilà.txt` (`opensA=0`): **confirmed, accented names do not arrive** |
| `MAPISendMailW`, client with a wide function | exact names, the files open |
| `MAPISendMailW`, client without it, names outside of the code page | error 2, the client is not called |
| the same with `voilà.txt` on code page 1250 | the system converts by best fit: the client gets **`voila.txt`, another file** - so the names are checked before |
| No default app, two candidates | `mailto` = `OpenWith.exe`, ProgId `Undecided` |
| Edge as the default app | no `.eml` handler: it takes addresses only |
| A Store app and an ordinary app that registered `.eml` | both listed as "recommended", the first with its app id, the second with its program file |
