# Closing report - 450-prohlizec-souboru-pomaly
Backlog item: prohlizec-souboru-pomaly - F3 shows an empty viewer window for about 10 s before the content appears
Outcome: closed

## What changed

- `src/common/webhost/webhost.cpp`: `TcWebApplyDataFolderSettings()` - the one place of the
  WebView2 settings that act on the whole engine data folder (reputation / SmartScreen checking
  off, read back, debug trace); the viewers' host calls it in place of its own lines (021).
- `src/common/webhost/webkeeper.cpp`: the engine keeper calls it first in `ControllerReady` -
  the measured cause of GitHub #38 (the keeper's controller left SmartScreen on for every view).
- `src/common/webhost/webenvopts.h`: the declaration.
- `tools/check_webview_settings.py` + `tools/test_check_webview_settings.py` (18 tests), run by
  `build.cmd`: one writer of the setting, every controller creator calls the function, one home
  of the engine's arguments and options.
- `architecture/11-webview2-integration.md`: a differing argument set is not ignored (measured);
  settings that act on the whole data folder; the keeper's call; the guards automatic.
- `specs/081-mdview-shared-webhost/probe/mdview_probe.ps1`: skips the Windows 11 `UAC ... Input
  Indicator` windows (finding on the way).
- `CHANGELOG.md` (*Unreleased*). `PRIVACY.md` unchanged - its "SmartScreen checks" sentence is
  true from this build on.

Maintainer decisions: decision 1 (the whole fix, the keeper included) followed - **except the
item's Approach B** (a resolver rule in the browser arguments): measured (research R2), two
instances whose argument sets differ cannot share the engine - the second loses its viewers - so
the rule would break this version or a running 0.4.0; FR-003 provided for leaving it out.
Decision 2 ("above all test...") is a procedure decision (step 3.0), marked so in the spec; the
run tested before and after, in pairs and for regressions as far as the machine allowed.

## Measurements (before / after, commands)

`specs/450-prohlizec-souboru-pomaly/probe/run450.cmd before|after <scenario>` on the hidden
desktop, lookup of the made-up hosts slowed to ~7 s, content = the page's content request:

| Scenario | Before | After |
|---|---|---|
| keeper (default), 5 views | 2037-2285 ms, SmartScreen 4 - FAIL | 264 cold, 68-94 ms - PASS, 0 |
| nokeeper | 246-264 ms, 0 (the control: no keeper, no wait) | 254-297 ms, 0 |
| burst, 10 views of 1.2 s | content on 0 of 10 - FAIL | 278 cold, 66-82 ms on 9 - PASS |
| rearm | - | 238 / 99 ms, keeper re-armed - PASS |

Pair with the build before (`runpair450.cmd`): no dialog in either order; with the old instance
first, SmartScreen stays on while it runs (limit). Step-3 measurements and the pair experiment of
research R2: `fix-log.md`, `evidence/`.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict` - TOTAL: 0 finding(s)
- `.\build.cmd` - BUILD SUCCEEDED (with the new guard: OK, 2 controller creators); `build.cmd full`
  once (language modules)
- `saltests` - 288707 checks, 0 failed
- guard tests 18 OK; negative controls: main's tree fails G2; the guard before review 1 fails the
  3 new creator cases
- probes: 450 all scenarios PASS after; 081 regression 24/24 before and after; 262 / 408 / 424 /
  430 NOT DRIVEN (they refuse while any instance runs - the maintainer's ran all session)

## Reviews (findings and what was done)

Review 1 (refute-first): no MUST. SHOULD 1 guard missed `...WithOptions` / composition
controllers - fixed with tests; SHOULD 2 architecture/11 worded the engine's rule too firmly -
reworded (exact rule not known); SHOULD 3 regression probes not run - checklist lines, decision 2
marked as procedure. NOTEs: the B omission stated here; a short race window before the keeper's
call (not observed, cannot be closed earlier); CHANGELOG written; probe UAC windows filter fixed.

## Owed to a person (the lines added to the release checklist)

`manual-checks-owed-before-the-next-release`, two lines: the regression probes 262 / 408 / 424 /
430 on the fixed build with no instance running; F3 on a machine with a slow DNS server (ideally
the reporter's). Also: answer and close GitHub issue #38 after the release (draft in
`specs/450-prohlizec-souboru-pomaly/reply.md`); close the related item
`the-rendering-engine-keeper-leaves-smartscreen-reputation` (fixed here; a run does not change
another item - logged there).

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- severity 2: the 081 probe counted the Windows 11 `UAC ... Input Indicator` windows as viewers
  (smoke and hostile/01 failed on both builds) - fixed, 24/24.
- severity 1: probe tooling of this feature (net-log per engine session, `reg import` stderr under
  PowerShell 5.1, a left-behind instance on a start-up message box) - fixed in the probe.

## New Inbox items (slug - title)

None.
