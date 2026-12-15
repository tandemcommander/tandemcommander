# Data model - 490

No persistent data. The plug-in-internal input state (`CInputManager`, `src/plugins/zip/inflate.h`):

| Field | Meaning | After `InputAtEnd(d, error)` |
|---|---|---|
| `NextByte` | next input byte | the read-only zero block |
| `BytesLeft` | bytes left at `NextByte` | `INPUT_END_PAD` (4) |
| `Error` | 0, or the error the refill met | `error` (`IDS_EOF`, a read error, `IDS_MACERROR`, 1 for `InflateBuffer`) |

States: *data* (a refill handed out bytes of the member) -> *end* (`InputAtEnd`; every further refill
calls it again). There is no way back to *data* within one member.
