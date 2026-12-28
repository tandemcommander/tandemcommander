# Fix log: DOS name variables (feature 561)

## Before (HEAD 8627b8770, Debug x64)

`probe/dos561_probe.ps1` on the hidden desktop, 58 s: **PASS 15, FAIL 15, NOT DRIVEN 0** (`probe/result_before.txt`).

- stored archiver commands with the four variables are not converted (`CONV-*`, `ONCE`);
- the archive in a folder without short names (a WSL share; on drive C every new file gets a short name): `tar.exe` ends with exit code 1 (`WSL-full`, `WSL-target`);
- the menus: 8 DOS entries in the user menu, both viewer pages and the editors, 2 in Make File List;
- `PACK-seven`: a packer with *long file names* off is refused with "Path to file too long" (see *Findings*).

## What was done

- `src/common/salarcdosvar.h`: the conversion of one field; quotation state from the program to the arguments. `PackConvertDosVariables` at every load of the settings, after
  the migration to 106; `salamdr1.cpp` stores the settings at once when a command changed.
- `pack1/2/3.cpp`: the four variables, the substitute archive name (`PACKxxx`, renamed after the run) and both limits of DOS programs (128 / 80 bytes) are gone.
- Menus and texts of the core, Batch Rename and Registry Editor. The expansion tables outside the archivers are untouched.
- Left as it was: `DOSArchiveFileName` (an archiver that recreates the archive under its short name), short names for very long paths, *DOS Name (8.3)* of the Information Line.
- The option *long file names* of an **unpacker** decided only about the limit of 128 characters, so it has no effect any more. The check box stays: removing it is a
  change of a page nobody asked for, and the value is still read by older versions.

## After

- `probe/dos561_probe.ps1`: **PASS 30, FAIL 0**, 50 s (`probe/result_after.txt`). An earlier run had `ONCE` FAIL by a mistake of the probe: the first run chooses packers in the
  dialogs, which changes the stored number of the last chosen one; the row now names what changed and allows only that.
- Probe of feature 554, its rows `X-dos*` (now converted commands), `X-full`, `X-file`, `X-target`: PASS 26, FAIL 0 (`probe/result_554_xdos.txt`).
- `build.cmd full`: BUILD SUCCEEDED, all guards 0 findings; `saltests`: 794,390 checks, 0 failed; `translator.vcxproj` Release|Win32 from scratch: built.

## Translations

Removed texts only: 8 in `salamand`, 9 in `renamer`, 9 in `regedt`. `translate.merge` for the three modules: 0 gaps in all 11 languages, 0 characters to DeepL, 0 validation
failures; `translate.slt --verify`: byte-exact. Only the removed entries (and the headers of their bundles) differ. 14 pins of removed texts left `ui-overrides.json`.

## Findings fixed on the way (severity 5 or less)

1. Packing with *long file names* off (severity 4, since feature 069): `SalGetShortPathName` makes a relative name absolute first, so the list got full paths (built on
   the program's own current folder) and the check counted the folder twice; an ordinary folder was over the 80 characters. Now the short form of `folder\name`, its part below
   the folder. `PACK-seven`: refused -> packed.
2. Batch Rename and Registry Editor offered nine DOS variables for their editor (severity 2): no longer offered, stored commands work.
