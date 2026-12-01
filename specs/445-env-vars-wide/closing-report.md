# Closing report - 445-env-vars-wide
Backlog item: environment-variables-passed-to-the-program-arrive-as - Environment variables passed to the program arrive as question marks outside the code page
Outcome: closed

## What changed

- `src/common/salenvdiff.h` (new, header-only): `SalEnvNameCompare` (environment names by the system's rule,
  `CompareStringOrdinal(..., TRUE)`), `SalEnvParseBlock` (a `GetEnvironmentStringsW` block -> sorted exact
  entries, `=X:` skipped), `SalEnvFind` (a binary search that finds every present name), `SalEnvLauncherOnly`
  (the start snapshot minus the names of the regenerated one).
- `src/salamdr7.cpp`: `CEnvVariables` is wide - `GetEnvironmentStringsW` / `FreeEnvironmentStringsW`, the
  re-add `SetEnvironmentVariableW`; the same variables are re-added as before (nothing deleted, the
  regenerated value wins for a name in both); the 32-bit `PROCESSOR_ARCHITECTURE` correction wide.
- `src/salamdr5.cpp`, `src/salamand.h` (findings on the way): the DisallowRun / RestrictRun lists are read
  with `RegEnumValueW` into UTF-8 (a 256-unit value-name buffer: entries `10` and up are loaded now),
  compared with `SalNameEqualOrdinalCI`, and a name is compared whole however long (a name of 260+ bytes
  skipped DisallowRun). Debug-only probe seam `TC_PROBE_POLICIES_KEY` (`contracts/probe-seams.md`).
- `src/shellib.cpp`: the comment of the Debug seam `ProbeDocumentsPathW` no longer claims the copy is code page.
- `src/saltests/saltests.cpp`: `TestEnvDiff445`.

## Measurements (before / after, commands)

- Probe `specs/445-env-vars-wide/probe/env445_probe.ps1` on the hidden desktop
  (`powershell -File tools\run_on_hidden_desktop.ps1 -Log specs\445-env-vars-wide\probe\result_after.txt -CommandLine "powershell -NoProfile -ExecutionPolicy Bypass -File specs\445-env-vars-wide\probe\env445_probe.ps1 -Exe build\tandemcommander\Debug_x64\tandemcommander.exe -Label after"`):
  before (6ff2e85e, 10 rows) PASS 3 / FAIL 7 - CJK value 90 `?`, `à` -> `a`, `Ω` / emoji / CJK -> `?`, a
  non-ASCII name arrived as `TC445_ŘÍZENÍ_??`, the same after the "Environment" refresh; after: PASS 16 /
  FAIL 0 (ASCII, CJK, MIXED, NAME, KEEP, REGEN-CJK/-MIXED/-NAME, REGNEW, REGDEL, LATE, POLICY-OK/-CZ/-CJK/
  -TEN/-LONG).
- Negative controls: old environment code (review 1, worktree) 4 / 7 on the 11 environment rows (LATE fails
  too); old policy loader with the seam 12 / 3; old length guard 15 / 1.
- RestrictRun variant `probe/env445_restrict_probe.ps1` (review 4): PASS 19 / FAIL 0.
- Every probe run: the product's registry key restored identical, the probe's `HKCU\Environment` values and
  its `HKCU\Software\TC445Probe` key removed.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` -> `TOTAL: 0 finding(s)`; `tools/check_portable_regsites.py` OK (51 sites).
- `.\build.cmd` -> BUILD SUCCEEDED (Debug x64; no warning in the changed files).
- `saltests.exe` -> `saltests: 288122 checks, 0 failed`.
- Probes: 16 / 0 and 19 / 0 (above). No UI string changed - no `.slt` refresh.

## Reviews (findings and what was done)

Four refute-first reviews, no MUST in any.
1. No SHOULD. NOTE 3 (the command line reads COMSPEC through the code page) - fixed, then taken out (review 2).
2. SHOULD 1: that COMSPEC fix is the whole of the open item `command-line-comspec-read-wide` - taken out of
   445 and left to that item (the tested change stays in commit dc4b6e36:
   `git show dc4b6e36 -- src/editwnd.cpp specs/445-env-vars-wide/probe/env445_probe.ps1`; its probe row needs
   "Reload Environment Variables" off, the regeneration replaces a launcher's COMSPEC). SHOULD 2: the policy
   lists read through the code page and compared with `StrICmp` against UTF-8 names - fixed.
3. NOTE 2 (names of 260+ bytes skipped DisallowRun) fixed with probe row POLICY-LONG; NOTE 3 (probe
   criterion) and NOTE 4 (seam contract) done; NOTE 1 belongs to `command-line-comspec-read-wide`.
4. NOTE 1: its RestrictRun probe variant added (19 / 0); NOTE 2: as review 3 NOTE 1; NOTE 3: harmless guard;
   NOTE 4: leaf-only matching of a typed command is the policy's own limit (not enforceable through a shell).

## Owed to a person (the lines added to the release checklist)

None - every row was driven on the hidden desktop. The CHANGELOG has no `[Unreleased]` section, so its
entry is below for the maintainer to add:

```text
- **Environment variables passed to Tandem Commander keep their letters** (feature 445).
  - **Before:** a variable set by the program that started Tandem Commander (a shortcut, a script, another program) lost every letter outside the Windows ANSI code page - a folder name in Chinese became `???`, `à` became `a` - in Tandem Commander and in every program started from it (Command Shell, viewers, editors, user-menu commands, archivers), also after a change of the environment in Windows settings.
  - **Now:** such variables keep their exact name and value. The "Don't run / Run only specified Windows applications" policy lists now also match program names with letters outside ASCII, long names and the tenth and later entries.
  - **Limitation:** a command shell (COMSPEC) in a folder with letters outside the code page still cannot be started from the command line (a separate fix).
```

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- The binary search of `CEnvVariables` never checked its last candidate - at a refresh a launcher-only
  variable later added to the user's environment could be overwritten (severity 3; `SalEnvFind`, saltests
  negative control, probe row LATE).
- DisallowRun / RestrictRun lists: code-page read and compare against UTF-8 names, entries `10`+ never
  loaded (severity 4, review 2 SHOULD 2; rows POLICY-CZ / -CJK / -TEN, RestrictRun variant).
- A name of 260+ bytes skipped DisallowRun (severity 3, review 3 NOTE 2; row POLICY-LONG).

## New Inbox items (slug - title)

None. The command line's COMSPEC read stays with the existing open item `command-line-comspec-read-wide`
(its fix and probe row are ready in commit dc4b6e36; after 445 the policy lists are UTF-8, so that item's
*Notes* question about `GetMyCanRun(cmd)` is answered: it takes UTF-8).
