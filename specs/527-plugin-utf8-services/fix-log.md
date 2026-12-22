# Fix log - 527-plugin-utf8-services

Backlog item `plugin-ansi-services-interface-decision`. HEAD at the start: 8e30da73b.

## Measured before the change

A probe plug-in (`probe/svcprobe.cpp`) calls every service of the item and writes the answers as bytes.
`probe/build_svcprobe.ps1 -Sdk old` compiles it with the plug-in SDK of 8e30da73b, so `svcold.spl` is the
**plug-in built before the change**. It ran in a copy (`%TEMP%\tc527\base*`) of the portable Debug edition built from
8e30da73b, in three languages: English, Czech, and English with letters outside the code page
(`probe/patch_slg.py`: every `e` is U+0436, every `o` U+4E2D). System code page 1250. The answers are
kept in `probe/before/old_en.txt`, `old_cs.txt`, `old_x.txt` (700 lines each).

| Service | Czech | letters outside 1250 |
|---|---|---|
| `PrintDiskSize` | UTF-8 spaces between digits and code-page words in one text (`18<C2 A0>446... bajt<F9>`) | `0 byt?s` |
| `PrintTimeLeft` | (words are ASCII in Czech) | `0 s?c` |
| `ExpandPluralFilesDirs` | code page | `1 fil?` |
| `ExpandPluralBytesFilesDirs` | UTF-8 (since 157) | right |
| `GetGFNErrorText` | code page, cut at a byte | `A s?rv?r nam? is missing` |
| `EnumConversionTables` | bytes of convert.cfg (8 names not ASCII) | the same |
| `GetSalamanderCommand`, `EnumSalamanderCommands` | code page | `&Vi?w<TAB>F3` |
| `GetTargetDirectory` | code page | a picked `C:\<Greek> <Chinese>` comes back as `C:\?<DF>? ??` = another folder |

The defect is present: the interface has no other variant and plug-ins repair the texts on their own
(`fieldlen.h` in DB Viewer, conversions in the Code Viewer, `FTPTextToU8` around results in the FTP client).

## Work log

- Trap: the working folder of the Bash tool stays where a `cd` left it; relative paths of the next command failed.
- Trap: a portable copy takes the language of `Configuration\Language` only when `Version\Configuration` is
  stored too; without it the first start picks the language of Windows and the measurement was Czech twice.
