# Data model - 524

| Entity | Where | Before | After |
|---|---|---|---|
| Command-line panel paths of a start | `CCommandLinePanelPaths` (new, in-process, heap) + `CCommandLineParams` fixed fields | 3 x 520 bytes | whole (up to the Windows limit); fixed fields only when < 520 bytes |
| Shared hand-over | `CCommandLineParams` appended fields, `CProcessListItem::Capabilities` | - | see `contracts/command-line-handover.md` |
| Hot path | `CHotPathItem::Path` (heap, escaped) + registry value `Path` | stored < 520 bytes, buffers 1,040 bytes | expansion up to the Windows limit; registry value longer, same name/type |
| Rescue path | `Configuration.IfPathIsInaccessibleGoTo` | `char[MAX_PATH]` | heap string, registry value same name/type |
| User Menu item | `CUserMenuItem::Arguments/InitDir/Icon` (heap) + registry | load/edit in 260 / 32,772 bytes | whole; limits of the place in units |
| In-place list edit text | `CEditListBox::Buffer` | 260 bytes | 3 x `MAX_PATH` bytes, 259 units |

Validation rules: every check is `SalPathFitsU8` with the target of the place (`CLASSIC`, `EXTENDED`,
`WORKDIR`, `CMDLINE`, `NAME`); a value that does not fit is refused with a message, never cut.
