# Closing report - 473-user-namespace-mutexes
Backlog item: global-mutex-squatting-hangs-start-on-shared-hosts - On a shared host another user can hang the program at start via a global mutex
Outcome: closed

## What changed

- The configuration lock, the first-instance mark and the legacy-configuration session mark are no
  longer `Global\TandemCommander<Name>_<SID>` mutexes with an Everyone descriptor. They live in a
  private namespace bounded by the user's SID (boundary `TandemCommanderUser`, alias
  `TandemCommander`, descriptor `D:P(A;;GA;;;<user SID>)(A;;GA;;;SY)`), which only a token holding the
  SID can create (`src/salamdr6.cpp` `SalUserNamespaceOpen` / `SalUserCreateMutex` /
  `SalUserOpenMutex`; contract `contracts/user-namespace.md`). Without the namespace: `Local\` names with
  the same descriptor, and the first-instance mark fails closed (the copy is "not first").
- The lock's wait is bounded: after 20 s a box (Retry / Cancel) without an owner, on top of the splash
  screen; an unattended close still waits. Pure rules in `src/common/salcfglock.h`, checks in
  `src/saltests/cfglock473_tests.inc`.
- After *Cancel* the session is read-only (review 3 / 4): no save of the configuration or a plug-in's,
  no deletion of old configurations, plug-in keys or the critical-shutdown backup, the settings import
  refuses; a notice (`IDS_CFGREADONLY`) says so once. A "Save In Progress" mark seen without the lock
  is the holder's running save, never damage (review 2).
- New / changed strings `IDS_CFGLOCK_TIMEOUT` (13761), `IDS_CFGREADONLY` (13762), translated into the 8
  enabled languages.

## Measurements (before / after, commands)

Probe `specs/473-user-namespace-mutexes/probe/mutexsquat_probe.ps1` on the hidden desktop
(`tools\run_on_hidden_desktop.ps1`; registry backed up, restored and identical in every run):

- before (HEAD cae5f3ca, `probe/result_before.txt`): NSFOREIGN PASS (another user's SID refused with
  error 5), LOADSAVE FAIL (no main window in 40 s), FIRST FAIL (no TEMP question), LEGACY FAIL (saved
  to `0.1`), TIMEOUT FAIL, CTL FAIL (no namespace yet); the controls FIRSTCTL and LEGACYCTL PASS.
- review 2's SAVING before its fix: the damaged-configuration box (`probe/result_saving_before.txt`);
  review 3's SAVEDROP before its fix: user menu 1 / 1 / 0 (`probe/result_savedrop_before.txt`).
- after (`probe/result_after_review4.txt`): PASS 13, FAIL 0, NOT DRIVEN 0.

## Checks (encoding guard, build, saltests, probes - with numbers)

- `python tools/check_encoding.py --strict`: TOTAL 0 finding(s).
- `.\build.cmd`: BUILD SUCCEEDED; `.\build.cmd full` (after the translation refreshes): BUILD SUCCEEDED.
- saltests: 658,000 checks, 0 failed.
- `tools/check_portable_regsites.py`: OK (52 classified sites).
- Translations: two refreshes (13761 new; then 13761 changed + 13762 new), 0 validation failures, no
  pins, `translate.slt --verify` 306 files byte-exact.
- Probe: 13 / 13 PASS.

## Reviews (findings and what was done)

- Review 1: no MUST; S1 (threads of one process unserialized after Cancel) fixed with a process-local
  critical section; S2 and N1-N4 recorded.
- Review 2: no MUST; S1 (the holder's save mark renamed / offered for removal after Cancel) fixed,
  probe row SAVING; N1-N5 recorded.
- Review 3: M1 (a half-read configuration saved back after Cancel) fixed - the read-only session,
  probe rows SAVEDROP / SAVEDROPCTL; S1, N1 fixed; N2 checked.
- Review 4: no MUST; S1, S2, N1, N2 fixed (more gates of the read-only session); N3-N5 accepted.
- Review 5: no MUST; only severity 1-3 findings - S1, N1, N3 to the Inbox, N2 accepted, N4 done
  (the CHANGELOG entry below names the limit), N5 noted.
Details: `fix-log.md`, section *Review*.

## Owed to a person (the lines added to the release checklist)

Added to `manual-checks-owed-before-the-next-release` (*Steps*):
- two sessions of one user on an RDS host share the namespace (no TEMP question in the second, no box);
- an elevated and a normal copy of the same user run together (no box, settings kept);
- a second user holding the old global lock name cannot affect the start.

Also: add the CHANGELOG entry below to the next release's section (the tree has no `## [Unreleased]`
section).

### CHANGELOG entry (for the next release's section)

- **On a shared host (RDS) another user could keep Tandem Commander from starting** (feature 473).
  The settings lock and two start-up marks were named objects any user of the computer could create
  first; the start then waited for ever. They now live in a namespace of your own account that no other
  user can create. When another copy of your own account holds the settings lock for more than 20 s, a
  box asks whether to wait again; continuing without waiting makes that copy read-only for the session
  (it says so, and saves no settings) so that it never overwrites the other copy's settings. Limits:
  Tandem Commander 0.6.0 and older running at the same time do not share the lock with this version.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

- Review findings of severity 5 or less listed above (reviews 1-4), each with a probe row or saltests
  checks where a run can reach it.

## New Inbox items (slug - title)

- read-only-session-after-the-lock-box-probe-rows-and-two - Read-only session after the lock box: probe rows and two small polish steps
