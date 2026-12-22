# Research - 527-plugin-utf8-services

Measurements: `fix-log.md`. Encodings of every service: `service-encodings.tsv`, summarised in the contract.

## R1. Where the new services go
- **Decision**: appended to the end of `CSalamanderGeneralAbstract`, interface **112**; names end with `U8` (UTF-8) or `W` (UTF-16).
- **Rationale**: a virtual table only grows at its end; 105-111 did the same.
- **Alternatives**: changing the old services (decision B forbids it); a second interface object (one more thing to obtain and version, no gain).

## R2. UTF-8 or UTF-16
- **Decision**: UTF-8 for texts that join names and sentences in plug-ins (sizes, times, counts, names of tables, modules, commands, folders); UTF-16 for the file dialogs, whose structure goes to Windows as it is.

## R3. A text that does not fit
- **Decision**: refused, with an empty text. The size of a sufficient space is a constant of the SDK.
- **Rationale**: standing rule; a cut size or name is a wrong one.
- **Consequence**: the program composes into its own large space and copies only a whole text. The old code of sizes and plurals cuts its templates at 180-200 bytes; the new services do not use those limits.

## R4. Names of conversion tables
- **Measured**: 8 names of `convert\centeuro` are not ASCII; their bytes are in the code page named by `WINDOWS_CODE_PAGE_IDENTIFIER` of that file (1250), whatever the system uses. The viewer's fix of 069 reads them back through the *system* code page.
- **Decision**: each table gets its UTF-8 name once, when the file is loaded: valid UTF-8 is kept, other bytes are read through the file's own code page, else the system's. The old list keeps the raw bytes.
- **Stored names**: a plug-in stored the raw bytes through the configuration, which converts them with the system code page. So a stored name is (a) the UTF-8 name, (b) the raw bytes, (c) the raw bytes read through some system code page and written as UTF-8, (d) on a system set to UTF-8 before feature 464, the raw bytes with U+FFFD for each wrong one. The review of the contract measured that (c) loses letters on 932, 936, 949 and 950 (5 to all 8 of the 8 names), so the stored form cannot be turned back: the lookup converts the raw names forward, as the earlier versions did, and compares; (d) is the same rule with UTF-8. It counts only when every match is the same table.
- **Alternatives**: store a number of the table (breaks stored settings); convert stored names at load in each plug-in (each would repeat the rule).

## R5. Services with a twin
- `CopyTextToClipboard` has `CopyTextToClipboardW`, `LoadStr` has `LoadStrW` (and `SplLoadStrU8`): no third one. The old copy service stays for the *content* of a file in a code page (hex view, 8-bit cells): it keeps the bytes; UTF-16 would lose some (review of the contract, M2). The check asks for a mark at such a call.

## R6. How it is proved that old plug-ins work
- A plug-in compiled with the SDK of 8e30da73b (`svcold.spl`), never rebuilt, run in the program before and after; all answers compared byte for byte, in three languages.

## R7. Keeping the tree clean
- `tools/check_plugin_services.py`: a scan of every plug-in's sources for calls of the replaced services; run by `build.cmd`. A compile-time guard was rejected: the pack of a deprecated attribute would warn third parties and does not reach plug-ins that are off.
