# Should the program set `activeCodePage=UTF-8`?

**Recommendation: no, not now.** Nothing was switched on. The table behind this text is
`code-page-lines.tsv` (225 lines of code, all sorted; `python check_lines.py` proves it).

## What the lines are

| Kind | Lines | Meaning |
|---|---|---|
| data | 88 | the bytes really are in the code page: old files, passwords, archives, old servers, CF_TEXT |
| fallback | 30 | text that is not UTF-8 (LoadStr, old plug-ins); a valid UTF-8 text never gets there |
| text | 39 | ASCII or text of our own resources |
| limit | 19 | an interface that takes only code-page text; what does not fit is refused or goes another way |
| test | 5 | asks whether the code page is UTF-8 |
| name | 3 | a name that still passes through the code page (below) |
| not built | 41 | tools, plug-ins that are off, Debug tracing, old compilers |

The three names: the folder a plug-in gets from `GetTargetDirectory` (the FTP plug-in asks for one) and the start
folder of the old file dialogs - `SalU8ToACP` puts a similar letter or `?` for one the code page lacks, item
`plugin-ansi-services-interface-decision`; the next cabinet of a split CAB archive (own item
`uncab-a-code-page-next-cabinet-name-makes-the-whole-cabinet`), and the FTP server's host name in the
certificate check (ASCII in practice; anything else fails the check, it never passes it).
The names this feature removed are listed in `fix-log.md`.

## What the switch would misread

Today these read the code page of the user's Windows (1250 on a Czech one). With the switch the code page is
65001 for **every** user, and the same bytes are not valid UTF-8.

| Data | Where | What would happen | What it would take |
|---|---|---|---|
| old text files | File Comparator, Code Viewer, Markdown Viewer, Git diff | letters outside ASCII turn into U+FFFD | read them in `SalLegacyAnsiCodePage()` |
| old text files | the internal viewer: the starting conversion table, what Find looks for, Copy of a selection | the content is drawn as UTF-8, Find looks for UTF-8 bytes and finds nothing, the copied letters are wrong | the same |
| stored passwords | master password, passwords of older configurations, FTP bookmarks | a password with letters outside ASCII gives other bytes: the stored passwords do not open | try both forms, then store again in UTF-8 |
| archive passwords | ZIP, 7-Zip, RAR and others made by older versions | the code-page form is no longer tried | add the form in the legacy code page to the candidates |
| FTP | listings and names of servers without UTF-8 | names are misread, files are not found | the legacy code page per server |
| Registry Editor | narrow values, Find in narrow text and hex | misread, not found | the legacy code page |
| checksum lists, `convert.cfg`, stored table names, FAT undelete | | misread letters | the legacy code page |
| old plug-ins (interface older than 104) | names and texts they give | misread or refused | `SalLegacyToU8Alloc` already copes with texts; names need a decision (`plugin-ansi-services-interface-decision`) |
| PictView's closed `PVW32Cnv.dll` | runs in its own process | it would get UTF-8 bytes as a code-page name and not find the file | pass names in that process's own code page |

Archive item names in ZIP, TAR, CAB and ISO are right already: feature 523 reads them in the old code page of
the system when the active one is UTF-8.

The same losses meet a user who turns on the Windows setting "Beta: Use Unicode UTF-8" today. The program runs
there (features 464, 465, 523), but the rows above apply. They were found by reading, not measured on such a system.

## What the switch would bring

- `LoadStr` could write every language: the item `under-a-code-page-that-cannot-write-the-ui-language-loadstr` would go away.
- A forgotten code-page call would no longer damage a name.

The second gain is small now: the compiler refuses code-page file calls (520, 521), and the core has one place left that
sends a name through the code page with a loss (`SalU8ToACP`, above).

## When to look at it again

1. The data rows above read `SalLegacyAnsiCodePage()` instead of `CP_ACP`. That is worth doing by itself: it helps the
   users of the Windows setting, and changes nothing for others.
2. The stored passwords have a tested way to the new form. This is the only row that could lose something for good.
3. The program's own drawing with the narrow GDI calls is gone in the plug-ins
   (`plug-ins-draw-their-own-code-page-text-with-gdi-a-functions`): GDI does not follow the manifest (measured in 464).

After these three the switch is safe to try, and `LoadStr` is its real gain.
