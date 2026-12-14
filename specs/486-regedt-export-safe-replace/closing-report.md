# Closing report - 486-regedt-export-safe-replace
Backlog item: registry-editor-export-deletes-the-old-file-before-the-new - Registry Editor export deletes the old file before the new export succeeds
Outcome: closed

## What changed

- `src/plugins/regedt/export.cpp`, `ExportKey`: the existing target is no longer deleted after *Yes*.
  The target is taken as its full path (`GetFullPathNameW`); a file symbolic link is followed
  (`SalReplaceTargetOfLinkW`, 399); a `tcrXXXX.tmp` is reserved next to the target
  (`SalCreateTempNextToW`); `RunExportTool` starts `reg.exe ... EXPORT "<key>" "<tmp>" /y` or
  `regedit.exe /e "<tmp>"` (with `__COMPAT_LAYER=RunAsInvoker`), waits, and accepts only exit code 0
  with a non-empty file; then `SalReplaceWithTempW` (105). Every failure deletes the temporary file,
  keeps the target and says so; `srrLeftAtTemp` keeps the export and names it (new string
  `IDS_EXPORTLEFTAT`, `%ls`). Returns TRUE only on success (callers ignore it).
- `src/common/salregexport.h` (new, header-only): argument quoting by the CommandLineToArgvW rules,
  the command line (refuses an empty tool folder and a line over 32,766 characters), the environment
  block with one variable set, the success rule. `saltests`: `regexport486_tests.inc`.
- `regedt.rh2` / `lang/lang.rc2`: `IDS_EXPORTLEFTAT` (1166); the 8 enabled languages translated.
- Help `using_export.htm`: *Replacing an existing file*. `PRIVACY.md` *Temporary files*: the export's
  temporary file.

## Measurements (before / after, commands)

- Tools measured directly (fix-log *Measured first*): `reg.exe` without `/y` onto an existing file
  hangs at its hidden prompt; `regedit.exe` fails with 740 for a UAC administrator, works with
  RunAsInvoker; an unescaped `"` in a key name fails or changes the arguments.
- Probe `probe/regexport486_probe.ps1` on the hidden desktop
  (`powershell -File tools\run_on_hidden_desktop.ps1 -Log ... -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\486-regedt-export-safe-replace\probe\regexport486_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe"`):
  main d2166cae **4 PASS / 4 FAIL** (KEY-GONE, QUOTE, NO-CREATE, WHOLE each left no file) ->
  **12 PASS / 0 FAIL** (`result_after_review2.txt`; rows SLASH-NEW, SLASH-OLD, DOT, UNICODE added
  from the reviews; each reviewer's negative control fails the rows it targets on the older code).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` and `.\build.cmd full` -> BUILD SUCCEEDED.
- `saltests.exe` -> 659,014 checks, 0 failed.
- Translations: `slt --verify` byte-exact; DeepL 1,064 + 1,072 characters; no pins; no layout drift.
- Probe 12 / 0, registry restored identical.

## Reviews (findings and what was done)

1. No MUST; SHOULD: a path typed with forward slashes failed (temporary file in the current folder)
   - fixed (`ExportFullPathAlloc`), rows SLASH-*; NOTE: the link's real folder refreshed - fixed;
   NOTEs recorded as limits (partial write with exit 0, long path refused safely, link not driven).
2. No MUST; SHOULD: `IDS_EXPORTLEFTAT` `%s` with UTF-8 in a code-page template - fixed (`%ls`,
   retranslated); NOTE: question and replace saw different files for a trailing dot / space - fixed
   (row DOT); NOTE: refresh by the typed name - fixed.
3. No MUST, no SHOULD; four NOTEs of severity 1-3 -> Inbox (maintainer rule for such a round).

## Owed to a person (the lines added to the release checklist)

- `manual-checks-owed-before-the-next-release`: Export onto a file symbolic link (needs
  administrator rights or Developer Mode to create the link).
- Add the CHANGELOG entry below: `CHANGELOG.md` has no `## [Unreleased]` section (versions are the
  maintainer's / `/tandem-release`'s).

### CHANGELOG entry (to add under the next release)

- **The Registry Editor's Export deleted an existing file before the new export succeeded** (feature 486).
  - **Before:** exporting a registry key into a `.reg` file that already existed and answering *Yes*
    deleted the file first; when the export then failed (the key was deleted meanwhile, the folder
    did not allow creating files, a key name with a quotation mark, or the whole registry for an
    administrator - "Unable to start regedit.exe"), no file was left at all.
  - **Now:** the export is written into a temporary file in the same folder (`tcr`, four characters,
    `.tmp`) and replaces the existing file only when it is complete; a failed export leaves the file
    as it was and says so. Key names with quotation marks export correctly, a path typed with `/`
    works, and the whole registry can be exported without administrator rights (keys you cannot read
    are left out).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The whole-registry export never started for an administrator with UAC (740) - severity 5:
  RunAsInvoker.
- Export failure messages carried an unrelated stale system text - severity 2: explicit error codes.
- Review findings of severity 1-4 listed above (forward slashes, `%ls`, trailing dot, refresh folder).

## New Inbox items (slug - title)

- registry-editor-export-small-leftovers-of-review-486-link - Registry Editor Export: small leftovers of review 486 (link folder, error text, probe)
