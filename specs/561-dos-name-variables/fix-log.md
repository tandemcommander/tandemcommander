# Fix log: DOS name variables (feature 561)

## Before (HEAD 8627b8770, Debug x64)

`probe/dos561_probe.ps1` on the hidden desktop, 58 s: **PASS 15, FAIL 15, NOT DRIVEN 0** (`probe/result_before.txt`).

- stored archiver commands with the four variables are not converted (`CONV-*`, `ONCE`);
- the archive in a folder without short names (a WSL share; on drive C every new file gets a short name): `tar.exe` ends with exit code 1 (`WSL-full`, `WSL-target`);
- the menus: 8 DOS entries in the user menu, both viewer pages and the editors, 2 in Make File List;
- `PACK-seven`: a packer with *Support long names* off is refused with "Path to file too long" (see *Findings*).

## What was done

- `src/common/salarcdosvar.h`: the conversion of one field; quotation state from the program to the arguments. `PackConvertDosVariables` at every load of the settings, after
  the migration to 106; `salamdr1.cpp` stores the settings at once when a command changed.
- `pack1/2/3.cpp`: the four variables, the substitute archive name (`PACKxxx`, renamed after the run) and both limits of DOS programs (128 / 80 bytes) are gone.
- Menus and texts of the core, Batch Rename and Registry Editor. The expansion tables outside the archivers are untouched.
- Left as it was: `DOSArchiveFileName` (an archiver that recreates the archive under its short name), short names for very long paths, *DOS Name (8.3)* of the Information Line.
- The option *Support long names* of an **unpacker** decided only about the limit of 128 characters, so it has no effect any more. The check box stays: removing it is a
  change of a page nobody asked for, and the value is still read by older versions.

## After

- `probe/dos561_probe.ps1`: **PASS 44, FAIL 0**, 67 s (`probe/result_after.txt`). An earlier run had `ONCE` FAIL by a mistake of the probe: the first run chooses packers in the
  dialogs, which changes the stored number of the last chosen one; the row now names what changed and allows only that.
- Probe of feature 554, its rows `X-dos*` (now converted commands), `X-full`, `X-file`, `X-target`: PASS 26, FAIL 0 (`probe/result_554_xdos.txt`).
- `build.cmd full`: BUILD SUCCEEDED, all guards 0 findings; `saltests`: 794,496 checks, 0 failed; `translator.vcxproj` Release|Win32 from scratch: built.

## Translations

Removed texts only: 8 in `salamand`, 9 in `renamer`, 9 in `regedt`. `translate.merge` for the three modules: 0 gaps in all 11 languages, 0 characters to DeepL, 0 validation
failures; `translate.slt --verify`: byte-exact. Only the removed entries (and the headers of their bundles) differ. 14 pins of removed texts left `ui-overrides.json`.

## Analyze

Every requirement FR-001 to FR-011 has a task (T002-T009) and a check (saltests or a probe row; FR-011 by reading). Both maintainer decisions are followed. No CRITICAL or
HIGH finding. MEDIUM: the spec left open what the option *Support long names* means for the list of files - answered in *Clarifications*.

## Findings fixed on the way (severity 5 or less)

1. Packing with *Support long names* off (severity 4, since feature 069): `SalGetShortPathName` makes a relative name absolute first, so the list got full paths (built on
   the program's own current folder) and the check counted the folder twice; an ordinary folder was over the 80 characters. Now the short form of `folder\name`, its part below
   the folder. `PACK-seven`: refused -> packed.
2. Batch Rename and Registry Editor offered nine DOS variables for their editor (severity 2): no longer offered, stored commands work.
3. Tests: `saltests --dosvar561` runs the rules of this feature alone (2 s; the whole suite takes about 8 minutes in Debug).

## Review

**Review 1** (independent, refute-first): one MUST, one SHOULD, three NOTE.

| Finding | Done |
|---|---|
| M1 (6): the opening mark behind a backslash (`$(ArchivePath)$(ArchiveDOSFileName)`, `C:\B\$(ArchiveDOSFileName)`) reads as an ordinary character, the command that worked before fails; the same with two quoted texts beside each other | the mark goes in front of what ends with a backslash, texts beside each other become one, `\"` is read as the program reads it. Probe row `UNP-path`: FAIL (measured by the reviewer) -> PASS |
| S1 (3): the tests compare text only | `DosVar561Same` compares the arguments the program gets before and after (`CommandLineToArgvW` and the reading of 7-Zip), also for 60,000 commands put together at random. Negative control: it found the first version's `"C:\d\\"` beside a variable (doubled backslashes without the mark behind them), corrected |
| N1 (2): the menus of Batch Rename and Registry Editor are not driven | the ids of the removed texts no longer exist, so the menus cannot hold them (the compiler refuses); read by both |
| N2 (2): the check box of an unpacker without an effect is not in the changelog | added |
| N3 (1): settings older than version 6 are converted at the second start | accepted: sections older than version 105 are reset to the defaults, there is no command left to convert |

**Review 2** (independent, refute-first): one MUST, two SHOULD, five NOTE. Review 1 confirmed as repaired; 23.5 million conversions with exact buffers under the address sanitizer: no memory error.

| Finding | Done |
|---|---|
| M1 (5): `cmd /c "C:\a b\x.cmd" $(...DOS...)` fails after the conversion, `cmd.exe` takes the outer marks away | `SalConvertArchiverDosCommand` reads the text behind `/c` as `cmd.exe` does and puts a pair of marks around the result; tests with that reading, probe rows `UNP-cmdq`, `UNP-cmdall` (before: fails, measured by the reviewer; now PASS) |
| S1 (4): text in marks for an interpreter breaks with a space in a name | `cmd /c "..."` works now (`UNP-cmdall`); PowerShell and `bash -c` follow the item's rule and are named in the changelog |
| S2 (3): the changelog promises too much | corrected |
| N1 (2): the program is not recognised with arguments behind it or with `/` in the path | `SalArchiverProgram` looks at every name in the field |
| N2 (2): `"$(ArchivePath)\"$(ArchiveDOSFileName)` | the backslash of the value counts; the random test no longer leaves it out |
| N3 (2): a batch file with marks of its own around `%1` | named in the changelog |
| N4, N5 (1) | the note on the length and this table corrected |

**Review 3** (independent, refute-first, about 45 commands run before and after by the real programs): two MUST, one SHOULD, four NOTE. Reviews 1 and 2 confirmed as repaired;
6 million conversions with exact buffers under the address sanitizer: no memory error; both decisions followed.

| Finding | Done |
|---|---|
| M1 (5): `cmd /c "tar -xf $(...DOS...)"` with something behind the closing mark (a space, `>nul`, `& exit`) fails after the conversion | the reading of `cmd.exe` is followed exactly (`SalArcCmdStrips`): two marks stay only around the name of a program, else the outer ones go; the result gets a pair of marks around the whole text |
| M2 (4): `/c "script"` in the program field | the command is read as a whole, the two fields joined as they are when it runs; the pair of marks goes over both |
| S1 (3): the tests cannot see it | 12 more checks; probe rows `cmdnul`, `cmdprog`; `probe/cmd561_compare.cpp` runs random commands by the real `cmd.exe` before and after the conversion (below) |
| N1, N2 (2): a mark opened in the program field; the archive itself run by `/c` | work now, tested |
| N3 (1): `7z.24` as a folder name | `.exe` or the end must follow the name; a switch ` /cmd` is no name |
| N4 (1): two statements of the spec | corrected |

**`probe/cmd561_compare.cpp`** (8,000 random commands for `cmd.exe`, each run with short names before and long names after; seed 2028, with the address sanitizer): 3,305 worked before,
**3 differ after**, 0 with names without spaces. The three have `$(TargetDOSPath)\"`, a backslash in front of a mark: they already handed `&&` and the next command to the first
program as arguments. The version of review 2 under the same comparison: 123 of 830 wrong, 24 of them also without spaces.

Found on the way: the probe removed `%TEMP%\tc561` also when it had refused to start because that folder was there (severity 3) - it removes only what it made now.

**Review 4** (independent, refute-first): two MUST, one SHOULD, three NOTE. Reviews 1-3 confirmed as repaired; 11.6 million conversions with exact buffers under the address sanitizer: no memory error.

| Finding | Done |
|---|---|
| M1 (5): `cmd /c $(SevenZipExecutable) x $(ArchiveDOSFullName)` fails after the conversion, the value of this variable (and of `$(Rar32bitExecutable)`) has quotation marks of its own | such a text gets the pair of marks; 5 checks, probe row `cmd7z`, both variables in `cmd561_compare.cpp` |
| M2 (4): `hh.exe -decompile` takes no quotation marks at all | a consequence of maintainer decision 1 (the variable is converted to the long name in quotation marks); named in the changelog with what to do |
| S1 (3): `for /f` reads a name in quotation marks as text | named in the changelog (`usebackq`); adding the option for the user would change how the rest of that text is read |
| N1 (2): `extrac32` and a backslash behind the target in marks | named in the changelog |
| N2 (2): programs of Git / MSYS and `"..."\sub` | accepted: contrived (`tar.exe` of Windows and the C runtime read it right) |
| N3 (1): `$(TargetDOSPath)\"` with a second command behind it | the comparison leaves out commands that handed `&&` to the first program, they did not work before |

`cmd561_compare.cpp`, seed 561, with the two variables: 8,000 cases, 3,698 worked before, **0 differ after**.

**Review 5** (independent, refute-first, half of it on the rest of the change): one MUST, one SHOULD, three NOTE. Packing, the moment of the conversion, the menus, the removed texts and the 11 languages: no finding.

| Finding | Done |
|---|---|
| M1 (5): `cmd /c "$(SevenZipExecutable)" x $(ArchiveDOSFullName)`, the variable in marks: with the marks of its value there are four | `SalArcQuotedValue` is asked in both places; 2 checks, probe row `cmd7zq`, the forms in `cmd561_compare.cpp` (the reviewer: 67 of 1,255 wrong with them before the repair) |
| S1 (2): the help page of the unpackers describes the removed limit of 127 characters | corrected |
| N1 (1): the header needs `<initializer_list>` | added |
| N2 (2): a DOS variable typed now fails until the next start | accepted, in the spec |
| N3 (2): `cmd /c start $(ArchiveDOSFullName)` takes the name as a title | accepted: contrived (it opens the archive, it does not unpack it) |

`cmd561_compare.cpp`, seed 5561, with the marked variables, programs by `$[E]` and a script beside the archive: 12,000 cases, 5,794 worked before, **0 differ after**.

**Review 6** (independent, refute-first): **no MUST**, two SHOULD, three NOTE. Reviews 1-5 confirmed as repaired; the comparison with another seed and with `A & (b) c` as the name: 0 differ;
650 commands of its own compared by the files they make; moving into an archive with *Support long names* off works on drive C and on a disk without short names.

| Finding | Done |
|---|---|
| S1 (4): a second `cmd /c "..."` inside the command breaks for names with spaces | the item's rule (in marks already: nothing is added); named in the changelog, as the reviewer proposes |
| S2 (3): a program that reads `\"` as a mark and is not in the list (Delphi, a renamed 7-Zip) | recognised by the mark the other reading leaves open; 2 checks |
| N1 (1): a width (`:200`) stands inside the marks | accepted: nobody writes it, 7-Zip needs a width as long as the path |
| N2, N3 (1): packing through `cmd.exe` from a server folder; the listing of a name with a code page | not of this feature, the source files stay; behaves as before |

After it: `build.cmd full` succeeded, `dos561_probe.ps1` PASS 44, `cmd561_compare.cpp` seed 661: 4,000 cases, 1,963 worked before, 0 differ after; `translator.vcxproj` from scratch: built.
