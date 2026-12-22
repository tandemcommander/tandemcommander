# Closing report - 534-managed-update-defaults

Backlog item: enterprise-decide-update-defaults-and-support-window - Managed installs: notify-only updates, no MSI self-update, no silent downgrade
Outcome: closed

## What changed

- An all-users installation used by a standard user, and every installation on a multi-session host, is only told about a new version:
  no download, no installer start, no download link; the level setting is disabled. Per-user installations and administrators: as before.
- The installer refuses to replace a newer version of the same kind (exit code 1, nothing changed, no window when silent).
- The rules for an MSI installation (never updates itself) and for a policy (overrides the default) are written where that work will find
  them: `contracts/managed-updates.md`, `architecture/13-enterprise-readiness.md`, the comment of `UpdiDecideNotifyOnly`, the items' logs.
- README (*Managed computers*), `PRIVACY.md`, two pages of the manual; 8 languages.

### Not reached

The policy override works only as the one decision place and the rule: the program reads no policy yet
(`policy-update-check-and-install`). An MSI installation does not exist yet either.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Managed computers were offered updates their users cannot install** (feature 534): an installation for all users now only tells
  a user who is not an administrator about a new version; so does every installation on a Remote Desktop Session Host or Windows
  Enterprise multi-session. Nothing is downloaded there and the window links the release notes. Other installations update as before.
- **An older installer replaced a newer version without a word** (feature 534): it now refuses, also in a silent run (exit code 1).
  To go back to an older version, uninstall first. Installers up to 0.6.1 do not have this check.

### For the release

`PRIVACY.md` ends with what earlier versions do. When its validity line moves on from 0.6.1, that list needs: in 0.6.1 an installation for
all users also downloads the installer for a user who is not an administrator, and on a computer several users work on at once.

## Measurements (before / after)

- A silent 0.9.0 over an installed 0.10.0: before exit code 0 and 0.9.0 installed; after exit code 1 and 0.10.0 untouched.
- `notify534_probe.ps1`, groups N and B: on `main` 10 FAIL (measured by the reviewer); after 25 PASS in all groups.

## Checks

Encoding guard `TOTAL: 0 finding(s)`; `build.cmd full` Debug succeeded; `saltests` 776,608 checks, 0 failed; `.slt` round trip byte-exact;
`downgrade534_probe.ps1` 0 FAIL; `notify534_probe.ps1` 25 PASS; 442's probe 7 PASS; 422's probe 61 PASS. A Release build was not made.

## Reviews

1. No MUST, no SHOULD, 5 NOTE: fixed or recorded (`fix-log.md`).

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: the refusal of an all-users installer, a real standard user, a real
session host.

`updates-notify-only-for-non-admin-and-multi-session` asked for the same behaviour and is covered by this feature; the maintainer can
close it (its log says so).

## Findings fixed on the way

None in the product. The switched-off languages held a removed text under the reused string id: pinned.

## New Inbox items

None.
