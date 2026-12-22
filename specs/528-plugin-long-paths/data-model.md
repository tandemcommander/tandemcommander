# Data model - 528

| Entity | Fields | Rules |
|---|---|---|
| Path limit of a file system plug-in | size in bytes, kept in `CPluginData` and the wrappers | `MAX_PATH` below 113; else the plug-in's answer, limited to `MAX_PATH` ... `SAL_MAX_PATH_UTF8` |
| Path limit of an archiver | size in bytes, kept in `CPluginData` | the same |
| Listing (`CSalamanderDirectory`) | path limit, depth | default = old rule; sub-folders inherit; `Clear` keeps it |
| Enumeration (`CPanelTmpEnumData`) | name limit, four heap texts | default = old rule; set from the plug-in that gets the names |
| Whole path | `fsName:userPart` | at most 32,767 units, below `SAL_MAX_PATH_UTF8` bytes |

## Stored values

| Value | Older version reading a long plug-in path |
|---|---|
| panel path, tabs, history, hot paths | measured with the 112 build; where it would lose other settings, the long value goes under a name of its own (rule of 525) |
