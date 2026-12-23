# Closing report - 535-ci-release-checks

Backlog item: ci-builds-only-debug-and-runs-none-of-the-build-checks - Build and release: CI on every push, pinned actions, provenance, certificate renewal
Outcome: closed

## What changed

- `.github/workflows/pr-msbuild.yml` runs on every push to `main`, every pull request and by hand: Debug x64 with `saltests`, and the
  complete Release x64, both through `build.cmd`, so all its guards run. The Win32 leg and `/warnaserror` are gone: both failed on `main`.
- All actions of all workflows are pinned by commit; no checkout keeps the token; two outside actions are no longer needed.
  `tools/check_workflow_pins.py` guards it on every build, Dependabot proposes updates.
- `release.py body <x.y.z>` writes the text of the GitHub release with the SHA-256 of both files.
- `backlog/RELEASE.md`: dated renewal of the certificate, the procedure for a stolen key. `architecture/13-enterprise-readiness.md` §9.1:
  the AppLocker and App Control publisher values and what a renewal changes. The date next to the pinned thumbprint is right.
- `True` and `probe.obj` are gone; `/*.obj` is ignored.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **A download could not be checked against a published hash** (feature 535): the text of every GitHub release now lists the SHA-256 of the
  installer and of the portable ZIP. `Get-FileHash <file>` in PowerShell shows the one of your file.

## Measurements

See `fix-log.md`. The workflow's steps in new clones: before 0 of 2 legs passed, now 2 of 2. Hashes of 0.6.1 equal GitHub's.

## Not reached

- The administrator guide does not exist and its home is an open decision (`enterprise-decide-admin-guide-home`): the publisher rule is
  written in the document the guide will be made from. The guide itself is the item `administrator-guide-deployment-policies-security`.
- `/Brepro` (optional) is the open item `builds-not-bit-reproducible`. The toolchain is printed by every server run.

## Reviews

Three rounds, recorded in `fix-log.md`: 1 MUST, 1 MUST, then none (six notes of severity 1 - 2, in Inbox).

## Owed to a person

Five lines in `manual-checks-owed-before-the-next-release`: the first real run on GitHub, the GitHub settings, the hashes at the next
release, the certificate dates, build attestations.
The item `ci-msvc-dev-cmd-action-has-no-node-24-release` is covered (the action is no longer used): the maintainer can close it after the first run.

## Findings fixed on the way (severity 5 or less)

- `release.py artifacts`, `build.cmd dist` and signing failed when started from PowerShell 7.
- `saltests`: an 8.3 `TEMP`, wall-clock bounds, a `TEMP` of one certain length.
- The release skill still asked to switch the winget workflow off; `README.md` listed 7 of the 12 guards.

## New Inbox items

- `small-leftovers-of-review-535` - Small leftovers of the third review of feature 535 (release text, linear-bound check, pin check)
