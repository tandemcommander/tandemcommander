# Closing report - 546-loadstr-ui-letters
Backlog item: under-a-code-page-that-cannot-write-the-ui-language-loadstr - Under a code page that cannot write the UI language, LoadStr texts lose their letters
Outcome: closed

## What changed

- Every text of the program - the core and the 21 plug-ins that are on - keeps its letters on a Windows whose code page lacks them (Czech
  under 1252). A text is loaded as UTF-8 (`LoadStrU8`) or UTF-16 (`LoadStrW`), joined with names in UTF-8 and shown by the helpers of
  `src/common/saltextu8.h` or a `W` function: windows, dialogs and their titles, menus, lists, tool tips, messages, status bars, column names.
- The 3,529 places that loaded or showed such a text are listed with a judgement in `text-places.tsv`. Texts that are stored, compared or
  handed to an older plug-in keep their old form there; the reason stands at the place (`// code-page text: <reason>`).
- `src/common/salnocptexts.h` (the compiler) and `tools/check_cp_texts.py` (every build) refuse a new code-page text.
- The plug-in interface is unchanged; older plug-ins get the same texts as before.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Letters missing in the program's texts when Windows uses another code page than the program's language** (feature 546): with Czech
  texts on a Windows set to Western European (code page 1252) the program showed `Zmenit atributy` or `?` instead of the right letters - in
  messages, menus, dialog titles, lists and in the plug-ins. Now every text of the program and of the plug-ins it ships with keeps all its
  letters on any Windows, also when it is joined with a file name. Under the usual code page, names with letters of other languages in an
  archive's panel title, in the overwrite question and in an FTP download are shown right as well. Limit: a plug-in made for an older
  version still gets its texts in the code page, as before.

## Measurements

- Windows Sandbox, Czech, code page 1252, texts of the windows compared: before 139 windows with a lost letter, after none; 212 of 214 windows
  have the same texts under 1252 and 1250 (the two others are not texts of the program). Files `probe/result_1252_before.txt`,
  `probe/result_1252_1250_after.txt`.
- Host, modules with letters outside every code page: before 156 rows FAIL, after 0 rows with a lost letter, 240 PASS.
- An older plug-in (interface before): 654 lines and 41 texts the same in the old and the new program.

## Checks

- `build.cmd full` (Debug) and `build.cmd full release portable`: BUILD SUCCEEDED; `saltests` 777,684 checks, 0 failed.
- `check_cp_texts.py` 0 findings, its self-test and its negative control (all 23 parts of the tree) pass; encoding guard `TOTAL: 0 finding(s)`;
  code-page calls, plain paths, path buffers, plug-in services and probe captures 0 findings.

## Reviews

1. Two MUST of severity 4: PictView copied a tip of over 300 bytes into 255 (Russian and Ukrainian, languages that are off); UnISO's information
   text had raw bytes of the image beside UTF-8 sentences - fixed with four notes, both builds, unit tests and probes repeated.
2. No MUST: one finding of severity 3 and one of 2 to Inbox, two notes of severity 1 left; the build before fails 23 rows of its probe run.

`codex` was asked for a second opinion: none on the whole diff (no answer, then refused by its content filter), no defect in the dialog titles.

## Maintainer decisions

One feature, never split; the plug-ins that are on together with the core, the off ones left out; everything tested: followed. The stop limits
of ten are a decision about the procedure, marked so in the spec; no limit was reached.

## Owed to a person

One check added to `manual-checks-owed-before-the-next-release`: the places the probes could not drive (PictView *Page*, *Delete*, *Copy To*;
Registry Editor *Edit value*, *Properties*; the folder history; an FTP server that refuses the connection).

The CHANGELOG entry above. The Inbox item `plug-in-captions-and-column-names-only-in-the-code-page` describes a part of what this feature did;
the maintainer decides its status.

## Findings fixed on the way

The list is in `fix-log.md`, *Findings fixed on the way* and *Review*.

## New Inbox items

- `pictview-exif-copy-puts-another-text-on-the-clipboard` - PictView Exif Copy puts another text on the clipboard than the list shows (3)
- `window-probe-of-546-the-db-viewer-case-has-no-table` - Window probe of 546: the DB Viewer case has no table to open (2)
