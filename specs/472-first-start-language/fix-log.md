# Fix log - 472-first-start-language

Backlog item `first-start-language-dialog-blocks-managed-profiles` - First start shows a blocking
language dialog for unsupported UI languages. No maintainer decisions on the item.

## Measurement before (main at 2e6ac3b6)

By reading: `WinMainBody` (`src/salamdr1.cpp`) reads `Configuration\Language` early (before the
`config.reg` import, which itself needs a loaded language module for its messages). When it is
empty (fresh or non-persistent profile), it calls
`CLanguageSelectorDialog::GetPreferredLanguageIndex(NULL, TRUE)` (`src/dialogs2.cpp`): an exact or
primary-language match of `GetUserDefaultUILanguage()`, else -1 -> `slgDialog.Execute()`, the modal
"Select Language" window whose Cancel reads "Exit" and goes to `EXIT_1a` (the program ends). A
remembered module that is gone shows "File ... was not found ..." and then goes the same way
(`goto FIND_NEW_SLG_FILE`). `FindLanguageFromPrevVerOfSal` is dead with the single root of 343
(it reads only roots with index != 0).

Reachable: any user whose Windows display language is not one of the 9 enabled modules' languages,
first start or every start of a non-persistent profile.

Reproduced: `.\build.cmd` (HEAD, BUILD SUCCEEDED) and `.\build.cmd portable` (Debug x64 portable).
The maintainer's installed copy ran during the run (`C:\Program Files\Tandem Commander`, pid 2488),
so the installed-edition probe (which deletes and restores `HKCU\Software\Tandem Commander`)
refused (exit 99, by design). The probe was extended to run the portable edition: copies of the
program under `%TEMP%\tcfirstlang`, each with its own `settings\tandemcommander.reg`; HKCU is only
exported and hashed before and after. The Debug portable build carries only `english.slg`; the
probe copies the modules of the Debug build (`-LangDir build\tandemcommander\Debug_x64\lang`).

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log <scratch>\result_before.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File <scratch>\firstlang_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -LangDir build\tandemcommander\Debug_x64\lang -Repo D:\Projects\tandemcommander -Label before"
```

Result (`probe/result_before.txt`): **2 PASS / 5 FAIL**, Windows UI cs-CZ (1029):

- COPY (copy without `czech.slg`, no seam): FAIL - the language selector ("[Button id=2] &Exit"),
  Exit ended the process, no main window. **The defect.**
- PL 0415, PTBR 0416, DEAT 0C07, STALE: FAIL - no seam exists at HEAD, `czech.slg` loaded
  (expected: they turn PASS only with the fix and its seam).
- CS 0405, KEPT (configuration names `german.slg`): PASS.
- HKCU `Software\Tandem Commander` identical before / after.

Debug-only observation: STALE shows a first box from the `HANDLES` check ("Zadany modul nebyl
nalezen" for the missing `.slg`) before the program's own "not found" box - Debug diagnostics, not
in Release; not a finding.

## Scope decisions (spec Clarifications)

- Built: no selector at start-up; the automatic order exact -> primary -> English -> first.
- Deviation (stop-rules §2.14): "a machine default language (policy or HKLM preference) read before
  the user's locale" - the policy root is the maintainer's open decision
  (`enterprise-decide-policy-root-and-semantics`), a new HKLM location is registry layout; Inbox
  item `leftover:472`.

## Implementation

- `src/common/salslgpick.h` (new, header-only): `SalSlgPickIndex` (exact -> primary -> English ->
  first; `exactOnly` gives -1 instead of the fallback) and `SalSlgParseProbeLangId` (1-4 hex
  digits, not 0).
- `src/dialogs2.cpp`: `GetPreferredLanguageIndex` keeps its name match, then delegates to
  `SalSlgPickIndex` (same order as before; an empty list still answers 0 / -1 as before).
  `GetUILanguageForSLGChoice()`: `GetUserDefaultUILanguage()`, in `_DEBUG` builds replaced by
  `TC_PROBE_UI_LANGUAGE` when it parses. The seam also reaches the pre-selection of the selector on
  the Languages page and of the plug-in alternative-language selector (Debug only, harmless).
- `src/salamdr1.cpp` (`WinMainBody`, `FIND_NEW_SLG_FILE`): with no stored module,
  `GetPreferredLanguageIndex(NULL, FALSE)` and `GetSLGName` - the selector, its Exit and the dead
  `OFFER_OTHERLANGUAGE_VERSIONS` block are gone from the start-up. `newSLGFile` / `langChanged`
  and the saving of `Configuration.SLGName` are unchanged (FR-003a). The "not found" box of a
  remembered module that is gone stays.
- The selector's start-up-only branches (`Execute` loading a module itself, the "Exit" caption)
  are unreachable now and left as they are (no string or dialog change).
- `help/src/hh/salamand/configuration_reg.htm`: one paragraph on the automatic first choice.
- `src/saltests/slg472_tests.inc` + `saltests.cpp`: 34 checks.

## Checks

- `.\build.cmd` -> BUILD SUCCEEDED; `.\build.cmd portable` -> BUILD SUCCEEDED.
- `saltests.exe` -> `saltests: 657942 checks, 0 failed`.
- Negative control of the checks: `SalSlgPickIndex` made to return -1 after the primary step (the
  old exact-only start-up) -> `8 failed` (rows 34-43 of `slg472_tests.inc`); restored -> 0 failed.
- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`.
- clang-format: the new header, the tests and `dialogs2.cpp` clean; `salamdr1.cpp` has 8 older
  hunks outside the change.
- The seam read is inside `#ifdef _DEBUG` (FR-006).
- No UI string, menu or dialog changed -> no `.slt` refresh (stop-rules §2.13 not triggered).

## Measurement after

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\472-first-start-language\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\472-first-start-language\probe\firstlang_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -LangDir build\tandemcommander\Debug_x64\lang -Label after"
```

`probe/result_after.txt`: **7 PASS / 0 FAIL** (before 2 / 5): COPY, PL, PTBR -> `english.slg`
without any window; DEAT -> `german.slg`; CS -> `czech.slg`; KEPT -> `german.slg`; STALE -> the
"not found" box, then `english.slg` without the selector. HKCU identical before / after.

Not driven here: the installed edition's start (the maintainer's copy ran; the probe refuses then -
the language code is shared by both editions, `#ifdef TC_PORTABLE` does not touch it). Owed to a
person: a first start of the Release installer build on a profile with an unsupported Windows
display language.

## Deviation (stop-rules §2.14)

The machine default language (policy / HKLM preference) is not built: Inbox item
`machine-default-ui-language-for-first-starts-policy-before` (`leftover:472`, depends on
`policy-layer-foundation`, related `enterprise-decide-policy-root-and-semantics`).

## Review
