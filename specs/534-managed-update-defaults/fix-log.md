# Fix log - 534 update defaults of managed installations, no downgrade

Backlog item `enterprise-decide-update-defaults-and-support-window`, option A of the decision of 2026-12-21.
Branch `534-managed-update-defaults` from `main` at 9ea4856fd. The support-window half was done by 533.

## Before (9ea4856fd)

- `UpdInstall_IsEligible` looked only at the kind of the installation: a standard user of an all-users
  installation, and everybody on a session host, got the download and *Install Now*.
- `probe/downgrade534_probe.ps1` with main's `setup/tandemcommander.iss` (`probe/downgrade_before.txt`): a silent
  0.9.0 replaced an installed 0.10.0 and ended with exit code 0.

## What was built

- `src/common/salupdinstall.h`: `SalUpdMultiSessionHost`, `SalUpdNotifyOnlyDefault`,
  `SalUpdStartupArmNotifyOnly` - pure, checked in `saltests`.
- `src/updinstall.*`: one decision place `UpdiDecideNotifyOnly`; `UpdInstall_IsNotifyOnly`. `UpdInstall_IsEligible`
  (the gate of every download, plan and installer start) is FALSE for a notify-only installation. A plan made
  before is not run at the start; it is removed once its version is reached.
  Debug seam `TC_UPDATE_PROBE_HOST` = `<administrator><multi-session>`, for example `00`.
- `src/upddlg.cpp`: no Download, no Download & Install, default *Remind Me Later*, the level disabled, a hint
  that the administrator installs new versions. `src/logo.cpp`: the About box links the release notes.
- `setup/tandemcommander.iss`: `InitializeSetup` refuses to replace a newer version of the same install mode;
  exit code 1, nothing changed, no window when silent, both versions in the log.
- README, PRIVACY.md, two help pages, `architecture/13-enterprise-readiness.md`.

## Decisions of the run

- Administrator = the Administrators group anywhere in the token, also deny-only (an administrator under UAC is
  one). A failed query counts as "not an administrator" - notify only.
- The refusal compares with the installation of the same mode only: a per-user copy is not a downgrade of an
  all-users one. An entry whose program file is gone, or whose version is not numeric, does not refuse.
- **Policy** ("an administrator's policy overrides the default"): no policy layer exists. This feature gives the one
  place where it applies and the written rule (`contracts/managed-updates.md`); reading a policy is the existing
  item `policy-update-check-and-install`. The same holds for the MSI rule (`msi-inno-coexistence-and-updater`).
- `updates-notify-only-for-non-admin-and-multi-session` asks for the same behaviour; its log says so, its status is
  the maintainer's.

## Translations

One new text, `IDS_UPDATE_HINT_NOTIFYONLY` (14100, a slot 420 recorded as free). DeepL's quota is used up (HTTP 456), so
the project's merge ran with a client that never uses the network (`probe/merge_without_deepl.py`, as in 531) and
the text came from hand-written pins in `translations/ui-overrides.json`: 1 row per shipped language, nothing else moved.
The switched-off ru / uk / zh-CN files still hold the removed crash reporter's text under 14100; they got pins too, or
that text would return in the notification when such a language is switched on.
The installer's own message is in `[CustomMessages]` for the eight languages.

## Probe corrections

- downgrade D6 first failed because the window finder took a system window ("UAC Input Indicator"); it is skipped now.
- notify B1 / B0 first failed because the About link is the program's own control and gives no text from outside;
  the rows now judge the address it opens, and the text was looked at in a capture.

## Checks

- `build.cmd full` (Debug): exit 0, 198 language modules. `saltests`: 776,608 checks, 0 failed.
- `tools/check_encoding.py --strict`: TOTAL 0. `translate.slt --verify`: 306 files byte-exact.
- `probe/notify534_probe.ps1` (hidden desktop, `notify_after.txt`): 25 PASS, 0 FAIL; the registry restored identical.
  Captures of the notification and the About box (light theme) looked at: nothing cut, no gap; not committed.
- `probe/downgrade534_probe.ps1` with the new installer script (`downgrade_after.txt`): 0 FAIL, D1-D8 in 8 languages.
- Regression: 442's probe 7 PASS (`level442_after.txt`), 422's probe 61 PASS (`install422_after.txt`), the same
  counts as before this feature.
- NOT DRIVEN, owed to a person: the refusal of an all-users installer (needs elevation), a real standard user, a
  real session host. The probes set those facts through the Debug seam.

## Review

1. Refute-first review of afcfa72aa (2026-12-23): **no MUST, no SHOULD**, 5 NOTE. It built `main` and ran the feature's probe on it:
   10 FAIL (with only the administrator control passing), so the probe detects the defect; `build.cmd portable` succeeded too.
   - README table row said "Any" for a session host, an unpacked copy still links the browser download: worded exactly now.
   - `TC_UPDATE_PROBE_HOST` added to the seam list of `architecture/12-project-reference.md`.
   - Person checks and the changelog text: recorded at closing.
   - `-Captures` can give an incomplete picture (PrintWindow; the unchanged form on `main` does it too): captures are for looking at,
     no row judges them.
