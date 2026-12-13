# Closing report - 472-first-start-language
Backlog item: first-start-language-dialog-blocks-managed-profiles - First start shows a blocking language dialog for unsupported UI languages
Outcome: closed

## What changed

- A start with no stored language (fresh or non-persistent profile, or a remembered module that is
  gone) no longer opens the modal "Select Language" window, whose Exit ended the program. It
  chooses silently: the module of the exact Windows UI language, else of its primary language,
  else English, else the first installed module. The choice is stored as before; Options >
  Configuration > Languages changes it.
- `src/common/salslgpick.h` (new, header-only): `SalSlgPickIndex`, `SalSlgParseProbeLangId`.
- `src/dialogs2.cpp`: `GetPreferredLanguageIndex` delegates to the rule (same order); Debug-only
  seam `TC_PROBE_UI_LANGUAGE`.
- `src/salamdr1.cpp` (`WinMainBody`): the start-up selector and the dead
  `OFFER_OTHERLANGUAGE_VERSIONS` block removed.
- `help/src/hh/salamand/configuration_reg.htm`: one paragraph on the automatic first choice.
- `src/saltests/slg472_tests.inc` (34 checks), probe `probe/firstlang_probe.ps1`.
- No UI string, dialog, registry location, network use, plug-in interface or `PRIVACY.md` change.

## Measurements (before / after, commands)

Probe on the hidden desktop, portable Debug edition (the maintainer's installed copy ran):

```text
powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\472-first-start-language\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\472-first-start-language\probe\firstlang_probe.ps1 -Exe build\tandemcommander\Debug_x64_portable\tandemcommander.exe -LangDir build\tandemcommander\Debug_x64\lang -Label after"
```

- Before (main 2e6ac3b6): 2 PASS / 5 FAIL - COPY (a copy without `czech.slg` on cs-CZ): the
  selector with `&Exit`, the process ended, no main window.
- After: 7 PASS / 0 FAIL - COPY, PL (0415), PTBR (0416) -> English, no window; DEAT (0C07) ->
  German; CS -> Czech; KEPT (stored German) -> German; STALE -> the "not found" box, then English.
- HKCU `Software\Tandem Commander` identical before and after every run.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> TOTAL: 0 finding(s).
- `.\build.cmd` and `.\build.cmd portable` -> BUILD SUCCEEDED.
- saltests: 657,942 checks, 0 failed (negative control of the rule: 8 failed).
- Probe: 7 / 0 (before 2 / 5); reviewer's negative control against the pre-change
  `Release_x64_portable`: COPY fails with the selector.
- No `.slt` refresh needed (no string or dialog changed).

## Reviews (findings and what was done)

Review 1 (independent, refute-first): no MUST.
- SHOULD (procedure): justify the §2.14 deviation against "the only way to reach it is
  maintainer-owned" -> written in `fix-log.md` (*Deviation*): the maintainer's question is
  already recorded as `enterprise-decide-policy-root-and-semantics`; a stop would only duplicate it
  and hold back the fix of the main point; the run chose nothing on the maintainer's behalf.
- NOTE: the new Inbox item's claim about `config.reg`'s language corrected to an unmeasured
  reading. NOTE: low-memory fallback; NOTE: unreachable selector branches - recorded, no change.

## Deviation (stop-rules §2.14)

The item's *Expected* "a machine default language (policy or HKLM preference) is read before the
user's locale" is not built: the policy root and its semantics are the maintainer's open decision
(`enterprise-decide-policy-root-and-semantics`), an HKLM location is registry layout. Inbox item
`machine-default-ui-language-for-first-starts-policy-before`.

## Owed to a person (the lines added to the release checklist)

- 1 check added to `manual-checks-owed-before-the-next-release`: the installed Release build's
  first start with an unshipped Windows display language starts in English with no language window
  (feature 472).
- The CHANGELOG entry below (the tree has no `## [Unreleased]` section).

### CHANGELOG entry (for the next release's section)

```text
- **A first start in a Windows language Tandem Commander does not ship stopped at a language window** (feature 472).
  - **Before:** with a Windows display language that has no Tandem Commander translation (Polish, Italian, Swedish, Japanese, Portuguese, Russian, Ukrainian, ...), the first start showed a "Select Language" window before the main window, and its Exit button closed the program. On mandatory or non-persistent profiles (virtual desktops) this happened at every sign-in.
  - **Now:** the program starts without asking - in the language of Windows when it is installed (or another variant of the same language, e.g. German for German (Austria)), otherwise in English. The language is changed in *Options > Configuration > Languages* as before. An administrator cannot yet preset the language for new profiles; that waits for the planned Group Policy support.
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

None.

## New Inbox items (slug - title)

- machine-default-ui-language-for-first-starts-policy-before - Machine default UI language for first starts (policy) before the Windows language
