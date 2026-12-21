# Research - feature 522

## R1 Which files the strict plug-in scan fails on

- Decision: reuse `tools/check_cp_calls.py` (`guarded_projects`, `project_sources`): the x64-built
  projects of `salamand.sln` under `src/plugins/<name>/` whose `<name>` is `on` in `plugins.cfg`
  (helper projects such as the Git Client's `tcgitaskpass` included; vendored projects excluded as
  there). A finding fails when its file is one of those projects' compiled sources. The shell
  extension is not a plug-in and is not part of the plug-in scan.
- Rationale: one definition of "shipped plug-in source" in the tree (feature 521 already handles
  wildcards, `;`-lists, unreadable items); a file under `shared/` counts exactly when a shipped project
  compiles it (`shared/lukas/utildlg.cpp` is compiled by none).
- Alternatives: folder name only (`src/plugins/<on>/`) - wrong for `shared/` and for sources an off
  plug-in's folder lends to another project; a hand list - goes stale.
- Fail closed: project findings of `guarded_projects` / `unreadable_items` (an on plug-in without a
  built project, an item the check cannot read) also fail the strict scan - a file it cannot see is
  not checked.

## R2 The name probe of TAR and UnISO

- Decision: a name is kept byte for byte when it is ASCII or valid WTF-8 (`SplIsWtf8`); otherwise the
  code-page conversion runs as before. Header-only `splnameread.h` (`SplStoredNameIsU8`).
- Rationale: the program's names are WTF-8 (066); `SplIsWtf8` is exactly the core's acceptance
  (feature 381, exhaustive `saltests` check). Strict UTF-8 is a subset, so every name kept before is
  kept now.
- Risk accepted: code-page bytes that happen to form `ED A0..BF 80..BF` (cp1250 "í", NBSP, "€") are now
  kept as bytes - the same kind of ambiguity the strict probe already has for code-page bytes forming
  valid UTF-8.

## R3 HFS+ names

- Decision: `SplWToU8` (WTF-8, total) for entry names and the volume name. The volume name buffer in
  `udfiso.cpp` grows to `3 * 255 + 1` bytes; `partPath` grows to hold `\HFS (<765 bytes>)`. The label
  is used only when the folder part after appending stays within `SAL_LISTING_PATH_MAX_BYTES` (the
  listing's own rule for a folder part, feature 222/329); otherwise the part is `\HFS` (refused label,
  never cut). Before: names of 128+ bytes failed the conversion and showed no label.

## R4 DB Viewer length text

- Decision: `DbvSizeTextToW(full, num, cp, out, outLen)`: `full` = `PrintDiskSize(..., 2)` (code-page
  words around the number), `num` = `NumberToStr` of the same value (UTF-8). The first occurrence of
  `num` in `full` is decoded as UTF-8, the text before and after it in the code page; when `num` is
  not found the whole text is shown as display text (UTF-8 if it is, else the code page). Handed over
  with `ListView_SetItemTextW`.
- Alternatives: a plug-in interface variant of `PrintDiskSize` with UTF-8 words (maintainer-owned);
  a new DB Viewer string "bytes" (translations, and a second word for the same thing); dropping the
  word (changes what the user sees).

## R5 Renamer preview

- Decision: `SplU8ToW` (WTF-8) first, `CP_ACP` fallback kept for resource strings.

## R6 Git Client askpass

- Decision: false positive; marker on both lines (`ToU8`'s two conversion calls): the texts are a
  prompt shown to the user, the pipe name and token made by the program (ASCII), `get`/`store`/`erase`,
  and an image name compared with `ssh.exe` - no file is found or created by them.

## R7 Fixtures

- HFS+ and Joliet images: WSL `xorriso` (as features 322-505) with ASCII placeholders, patched by
  `img522.py` to the lone surrogate (UTF-16BE `D8 00` replacing one placeholder unit; single file in
  its folder, so catalog / directory order is not affected).
- TAR: Python `tarfile` (`encoding='utf-8', errors='surrogatepass'`) for `a<U+D800>č.txt`; a code-page
  control name written as cp1250 bytes.
- Renamer: a file named `Lone<U+D800>.txt` created on NTFS by the probe.
- DB Viewer: a CSV whose first column is 1024 characters long, opened in DB Viewer, *Columns* dialog
  read with `LVM_GETITEMTEXTW` (the machine's locale cs-CZ has U+00A0 as separator).
