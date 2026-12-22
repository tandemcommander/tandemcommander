# Implementation Plan: The server checks every change, and releases can be verified

**Branch**: `535-ci-release-checks` | **Date**: 2026-12-23 | **Spec**: [spec.md](spec.md)

## Summary

`pr-msbuild.yml` runs on pushes to `main`, pull requests and by hand and calls `build.cmd` - Debug with `saltests`, and `full release` - so the guards run without a second list of them. A new guard refuses unpinned actions. `release.py body` makes the GitHub release text with the hashes. The renewal gets dates in `backlog/RELEASE.md`, the publisher rule goes to `architecture/13-enterprise-readiness.md`.

Maintainer decisions followed: one feature, not split; the technical part and the renewal steps here, the account and certificate steps as lines of the release checklist.

## Technical Context

GitHub Actions (`windows-2022`: VS 2022, as `build.cmd` requires), Python 3 standard library, batch. No product code changes besides one comment.

## Constitution Check

- Build reproducibility: actions pinned; no new dependency of the build. PASS
- Backward compatibility, plug-in architecture, UI consistency: not touched. PASS
- Windows commitment: x64 as shipped; the Win32 leg, which does not compile, goes. PASS

## Project Structure

- `.github/workflows/*.yml`, `.github/dependabot.yml`
- `tools/check_workflow_pins.py`, `tools/test_check_workflow_pins.py`, `build.cmd`
- `tools/release/release.py` (`body`), `tools/release/test_release.py`
- `src/common/salupdinstall.h` (comment), `.gitignore`, removal of `True` and `probe.obj`
- `backlog/RELEASE.md`, `architecture/03`, `12`, `13`, `README.md`, `.claude/skills/tandem-release/reference.md`

## Decisions (research)

- **`build.cmd` instead of MSBuild plus a list of guards**: a list in the workflow would drift. Alternative rejected: repairing the 78 warnings and Win32 - neither ships nor is it asked.
- **`setup-msbuild` and `msvc-dev-cmd` dropped**: `build.cmd` finds Visual Studio itself; two outside actions fewer. The problem matcher stays, pinned.
- **Python by `actions/setup-python`**: the version of the runner image is not under our control.
- **Hashes by a command, not by `stamp`**: they exist only after `build.cmd dist`.
- No data model; the command line is described by `release.py --help`.

## Validation

See *Checks* in [fix-log.md](fix-log.md): fresh depth-1 clone, the workflow's own commands, three negative controls, hashes of 0.6.1 against GitHub.
