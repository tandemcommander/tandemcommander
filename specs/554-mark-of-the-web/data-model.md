# Data model - 554

- **Mark** (`CSalZoneMark`): the bytes of the archive's `Zone.Identifier`, 0 to 65,536 bytes. Empty = no mark.
  - stream missing, empty, or the volume has no streams: empty
  - longer than 64 KB: `[ZoneTransfer]`, `ZoneId=<the zone found in the first 64 KB, else 3>`
  - there but unreadable: `[ZoneTransfer]`, `ZoneId=3`
- **Scope** (`CArchiveMarkScope`): mark, thread, target folder, previous scope. Lives for one unpack call.

Nothing is stored in the configuration.
