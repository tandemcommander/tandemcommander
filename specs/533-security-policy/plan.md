# Implementation Plan: Security policy and private vulnerability reporting

**Branch**: `533-security-policy` | **Date**: 2026-12-22 | **Spec**: [spec.md](spec.md)

## Summary

A `SECURITY.md` in the repository root with the support policy, the private report form, what happens after a report
and where advisories appear; a link from `README.md`; the maintainer's side in `backlog/RELEASE.md`. Maintainer
decisions followed: the item is done whole, never split; supported are the latest MINOR version and, for serious
security defects, the previous MINOR for 30 days after the newer one is released, with no long-term line.

## Technical Context

**Language/Version**: Markdown only; no code of the product changes
**Primary Dependencies**: GitHub's private vulnerability reporting (a repository setting, off today)
**Testing**: a check of links and dates by hand and command (`quickstart.md`); the encoding guard; `BL check`
**Constraints**: every statement true while the setting is off and after it is on; no number that the next release makes wrong; `PRIVACY.md` unchanged (contract C7 of feature 083)

## Constitution Check

| Principle | Result |
|---|---|
| I Build reproducibility | PASS - no build input changes |
| II Backward compatibility | PASS - no product change |
| III Incremental modernization | PASS - documents only |
| IV Windows commitment | PASS |
| V Plug-in architecture | PASS |
| VI UI consistency | n/a |

Re-checked after the design: PASS.

## Structure

- `SECURITY.md` - new
- `README.md` - the *Security* section, the root file list
- `backlog/RELEASE.md` - *Security fixes and advisories*
- `architecture/13-enterprise-readiness.md` - §8 and §9 item 2: what is done

No data model and no contract: nothing stored, no interface.

## Complexity Tracking

None.
