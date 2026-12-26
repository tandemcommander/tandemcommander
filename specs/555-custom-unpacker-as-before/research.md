# Research - 555

## R1 How the archive is found from the temporary folder

- **Decision**: `$(ArchiveFileName)` / `$(ArchiveDOSFileName)` at the start of a relative path gets `../` in front. Every path made of the name leads to the same file as before 554, volumes of the archive included.
- **Alternatives**: the full path instead of the name (GNU tar reads `C:` as a computer, an unquoted name breaks on a space in the folder, WSL does not know it); a hard link in the temporary folder (no exFAT, no OneDrive, no volumes; gzip refuses a file with two links); running in the target (554's mark and questions lost).

## R2 `../` or `..\`

Measured from a subfolder with 14 ways to start an unpacker (bsdtar, GNU tar, unzip, gzip, 7-Zip, expand, `python -m`, `python -c`, PowerShell, `bash -c`, wsl): `../` works with all of them; `..\` fails for `python -c`, `bash -c` without inner quotes and wsl, which read the backslash as an escape. Commands of cmd.exe itself are the opposite: `type "../a.zip"` and `copy "../a.zip"` fail.

- **Decision**: `../`; `..\` for cmd.exe, a batch file and the RAR variable.

## R3 7-Zip and a long target

A working folder fits 259 units, the temporary folder is longer than the target. 7-Zip takes `-o` before its command letter (measured, 22.01) and paths of any length: it runs in the target and is told the temporary folder. A relative `-o` of the user's stays below it; an absolute one is left as it is.

## R4 Other programs

7 programs unpacked a relative name of 270 units here, but this computer has `LongPathsEnabled`; with Windows' default a program without its own long-path code stops at 259. The folder is `~` and a hexadecimal number, so at most 3 characters are lost for its files (12 since 554); a target up to 256 characters is taken (246 before 554).

## R5 Error codes and Cancel

Before 554 the files were in the target already, so both kept them. **Decision**: the message first, then the mark and the ordinary move with its questions.
