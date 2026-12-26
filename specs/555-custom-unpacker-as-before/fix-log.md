# Fix log - 555-custom-unpacker-as-before

Backlog item `custom-unpacker-with-a-bare-archive-name-unpacks-nothing` (severity 5), a regression of feature 554, measured at 28cbc3956.

## Decision of the maintainer

"Everything has to be repaired and working ... feature 554 must not cost anything that worked before it" - followed: no difference that was found is
left as a limit in `CHANGELOG.md`.

## Measured before the fix

New rows of `specs/554-mark-of-the-web/probe/motw554_probe.ps1` (its `.DESCRIPTION`): 21 commands without `$(TargetPath)` against five targets, long targets, an
error code, Cancel. Debug x64, hidden desktop. `probe/result_before554.txt` (731b3b2a9), `probe/result_before555.txt` (28cbc3956).

| Case | before 554 | 554 |
|---|---|---|
| bare name, target empty or the archive's folder | 3 of 3 files, no mark | 0 files, "Exit code 1" |
| the same into another folder | error | error |
| full name, path + name, short full name | 3 of 3, no mark | 3 of 3, marked |
| a program that ends with code 1 | 3 of 3 kept | 0 kept |
| Cancel after the files were unpacked | 3 of 3 kept | 0 kept |
| 7-Zip without the variable, target of 250, 257, 258 characters | 3 of 3 | refused, "The path specified is too long." |
| another program, target of 250 characters | refused | refused |

A fault of the probe: rows `old` pressed End, which chose `doc554.txt` and not the archive; corrected after the first run of 731b3b2a9, so those rows of
that file say nothing.

## The change

- `src/common/salunpackcmd.h` (new, header-only): the rules on the text of the command.
- `CUnpackerConfig::ExecuteUnpacker` (`src/packers.cpp`): a command that names the target runs as it did; a 7-Zip command gets `-o"$(TargetPath)"` and
  runs in the target; any other runs in the temporary folder, with `../` before the bare name when the archive is in the target (by path, else by file identity).
- `PackUniversalUncompress` (`src/pack1.cpp`): for these commands a temporary folder named `~A`, and what an error code or Cancel leaves is marked and moved.

Which separator: `research.md` R2, measured with 14 ways to start an unpacker.

