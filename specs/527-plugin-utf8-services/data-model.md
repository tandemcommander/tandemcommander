# Data model - 527-plugin-utf8-services

**Conversion table** (program, loaded once, never released before exit)

| Field | Meaning |
|---|---|
| Name | bytes of convert.cfg; given by the old service, never changed |
| NameU8 | the same name as UTF-8; given by the new services; stored by plug-ins from now on |
| Table | 256 bytes |

**Stored conversion name** (configuration of DB Viewer, File Comparator, Code Viewer): any spelling of research R4.
Read: looked up with `GetConversionTableU8`; the plug-in keeps the returned canonical name. Unknown name: "none", as before; nothing is written until the configuration is saved.
