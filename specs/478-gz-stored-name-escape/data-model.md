# Data model - 478

No stored data changes. Two name forms:

| Name | Source | Before | After |
|---|---|---|---|
| Stored gzip name | gzip FNAME field (NUL-terminated bytes) | part after the last `/`, `:` -> `_` | decoded to UTF-8, part after the last `\` or `/`, cleaned by the one-name rule; empty / `.` / `..` -> the archive's own name |
| Member name | tar / cpio header (ustar, GNU long, PAX path, cpio), rpm / deb payloads | `SalTarNormalizeNameU8` | `SalTarNormalizeNameU8`, then every component cleaned |
| Link name | tar link field (PAX linkpath, GNU 'K', ustar linkname) | normalized when it has no `..` | normalized and cleaned the same way when it has no `..` |

One-name rule (`SalArcNameDetail::CleanOneName`, features 326 / 327): control characters,
`\ / : < > " | ? *` -> `_`; trailing dots and spaces -> `_`; reserved device name (`CON`, `PRN`,
`AUX`, `NUL`, `CONIN$`, `CONOUT$`, `COM0-9`, `LPT0-9`, superscript-digit forms, also with an
extension) -> `_` prefix. Bytes >= 0x80 kept.
