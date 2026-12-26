# Research - 554

## R1 Where the files are made

`grep SafeFileCreate src/plugins`: 7zip (`7zthreads.cpp`, through a message to the progress window, so on the main thread; the stream is then opened again with OPEN_ALWAYS), tar (`untar.cpp`, 4 sites, also deb, rpm and single compressed files), uncab, uniso (iso9660, hfs, rawfs, udf, xdvdfs), zip (`extract.cpp SafeCreateCFile`); also the plug-ins not shipped (unrar, unmime, unchm). No shipped archive plug-in writes an unpacked file any other way (`GENERIC_WRITE` / `CREATE_ALWAYS` sites read).

- **Decision**: the core marks in `SafeFileCreate`, while it runs one of the three unpack calls.
- **Rationale**: one place; also plug-ins of others; no interface change.
- **Alternatives**: a header each plug-in calls (5 plug-ins, 13 sites, easy to miss one); 7-Zip's own zone mode (that plug-in only); marking the target after the unpack (would mark files that were there before).

## R2 What Windows does (`probe/ads_facts.py`)

| Question | Measured |
|---|---|
| a stream opened while the file itself is open with share 0 | works; sharing is per stream |
| the file was created read-only | error 5; works after the read-only bit is cleared through the open handle, and it can be set again |
| time of a finished file after its stream is written | becomes now; can be put back through a handle |
| reading the stream through a symbolic or hard link | works |
| no mark / no file | error 2 |
| the mark held open by another program | error 32 |
| SMB share of an NTFS disk | has the named-streams flag, works |
| WSL share (9P) | no named-streams flag, yet the open succeeds and leaves a separate file `name<U+F03A>Zone.Identifier` in the folder |

- **Decision**: a mark is written only on a volume with `FILE_NAMED_STREAMS`; written right after the file is created, before its data and before the plug-in sets its time.

## R3 Which files belong to the unpack

- **Decision**: a process-wide scope as `CUnpackRootScope` (204). A created file belongs to it when it is created on the thread that called the plug-in, or lies below the unpack's target folder (a plug-in's worker thread).
- **Alternatives**: thread-local only (misses worker threads of other plug-ins); process-wide without a test (would mark a file another window makes meanwhile).

## R4 The Windows setting

`SaveZoneInformation` (REG_DWORD) under `Software\Microsoft\Windows\CurrentVersion\Policies\Attachments`: 1 = do not preserve, 2 = preserve. The computer's value (HKLM) wins, then the user's (HKCU), as Windows reads its Explorer policies.

## R5 External archivers

`PackUniversalUncompress` and `PackUnpackOneFile` run the program into an empty temporary folder of ours beside the target, then move. The files are marked there: their time and attributes are put back. Links are not followed.
