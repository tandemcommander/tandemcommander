# Closing report - 465-window-text-reads
Backlog item: under-the-utf-8-code-page-a-window-text-reads-into-small - Under the UTF-8 code page, A window-text reads into small buffers are left unterminated
Outcome: closed

## What changed

- New header-only rules `src/common/salwintext.h` (`SalWToCpBuf`, `SalGetWindowTextCp`,
  `SalGetDlgItemTextCp`, `SalGetWindowTextCpAlloc`, `SalWindowTextFitsCp`, `SalWindowTextCpLen`,
  `SalWindowTextWAlloc` / `SalWindowTextWFree`) and in `src/plugins/shared/splunicode.h`
  (`SplGetWindowTextU8`, `SplGetWindowTextU8Alloc`); contract `contracts/window-text-read.md`.
- 116 inventoried window-text reads of the core and the built plug-ins (ftp, zip, pictview, dbviewer,
  sftp, regedt, undelete, codeview, filecomp, shared winliblt) now read whole and terminated or refuse
  (table *Sites* of `fix-log.md`): UTF-8 user text wide, code-page user text whole or refused, numbers
  whole or invalid, labels terminated at a whole letter, no A fallback without memory.
- Master Password: code-page bytes as before (existing passwords keep working), a new one longer than
  127 bytes refused with `IDS_MASTERPASSWORD_TOOLONG`; the confirmation compared exactly.
- Packer, unpacker and external archiver pages: UTF-8 both ways (they read and wrote UTF-8 settings as
  code page), a value the loader cannot hold refused with `IDS_TOOLONGPATH`.
- Info line template refused when longer than its 199 bytes; its error selection in units.
- Edit list boxes: a rename starting with a CJK letter or an emoji is saved (was dropped under UTF-8).
- New strings `IDS_TEXTTOOLONG` (salamand 13909, ftp 10044, zip 1203, dbviewer 11524) and
  `IDS_MASTERPASSWORD_TOOLONG` (13908), translated (stop-rules §2.13).

## Measurements (before / after, commands)

Probe `probe/wt_probe.ps1` through `tools/run_on_hidden_desktop.ps1`, plain exe (ACP 1250) and a copy
with `<activeCodePage>UTF-8</activeCodePage>` merged into its manifest (`-Acp UTF-8`); registry
exported, restored and verified identical every run.

- Master Password rows, before (cedc5217): plain 8 / 0, UTF-8 copy 6 / 4 - access violation at 100
  and 128 Czech letters, 50 CJK letters silently cut to 42.
- Configuration field rows on the HEAD0 exe (built in a side worktree): plain 10 / 4 (long template cut,
  CJK archiver path stored as `????`), UTF-8 copy 11 / 3 (cut; archiver path cut to 261 bytes).
- `elb-*` on the build before the review-1 fix: UTF-8 copy 6 / 2 (renames lost), plain 8 / 0.
- `info-sel` before: selection 7..24 (shifted); `mp-case` before: OK enabled for `Probe!Pass1234` /
  `probe!pass1234`.
- After (final build): plain 34 PASS / 0 FAIL, UTF-8 copy 36 / 0 (`result_after_*.txt`).
- Known limits measured for Inbox items: `-Only limit` (`result_limits_plain.txt`).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0.
- `build.cmd full` BUILD SUCCEEDED after the translations; `build.cmd` BUILD SUCCEEDED after each review fix.
- saltests 657,762 -> 657,808 checks, 0 failed; the UTF-8 manifest copy of saltests.exe 657,731 / 0.
- Translations: DeepL 2,112 + 3 x 320 characters, pins in `translations/ui-overrides.json`,
  `slt --verify` byte-exact (306 files).
- Probe: see above.

## Reviews (findings and what was done)

- Review 1: MUST `edtlbwnd.cpp` `OnSaveEdit` A read into 2 bytes (renames dropped) - fixed, rows
  `elb-*`; notes: info line error selection (fixed), ZIP comment copy (fixed), `selfextr` sites
  listed, helper names without the feature number, 932 Master Password compatibility (person check).
- Review 2: no MUST - FTP LIST command / column name refused in `Validate` (were refused in
  `Transfer` after other fields were written back), Master Password confirmation `stricmp` -> `strcmp`
  (row `mp-case`), comment placement in `ftputils.h`; FR-009 stated as partial.
- Review 3: no MUST - two findings of severity 2-3 recorded in the Inbox (the maintainer's rule: a
  round with only severity 1-3 findings stops the fixing).

## Owed to a person (the lines added to the release checklist)

1 check added to `manual-checks-owed-before-the-next-release`: long texts typed into dialogs with the
real keyboard under Windows' system-wide UTF-8 setting (Master Password, info line, User Menu rename,
FTP / ZIP / DBViewer fields), and an existing Master Password on a Japanese (932) system.

FR-009 / *Expected* "a probe types up to each field's limit" is met in part: the probe types into the
Master Password, the info line, the external archiver program and the User Menu in-place edit; the
plug-in and number fields are covered by the readers' saltests (a real EDIT window) and the person
check above.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

Packer pages' code-page reading of UTF-8 settings; unpacker masks buffer; OldOK 100 bytes into 30; the
window-text dump iterator overrun; PictView `CleanNonNumericChars`; FTP `CheckboxEditLine` `strcpy`;
the configuration-import password cut inside a letter; silent cut of long templates and archiver
paths; the info line error selection; the ZIP comment after a refusal; the Master Password
confirmation compare; FTP refusals in `Transfer` (fix-log *Findings fixed on the way* 1-12).

## New Inbox items (slug - title)

- `core-dialog-fields-and-list-edits-cut-a-long-name-at-a-whole` - Core dialog fields and list edits cut a long name at a whole letter instead of refusing it
- `a-master-password-with-letters-outside-the-system-code-page` - A Master Password with letters outside the system code page is stored as question marks
- `dbviewer-csv-options-an-other-separator-refused-after-part` - DBViewer CSV options: an Other separator refused after part of the settings was written
- `ftp-parsing-rules-the-error-is-selected-at-a-byte-position` - FTP parsing rules: the error is selected at a byte position, shifted by non-ASCII letters
