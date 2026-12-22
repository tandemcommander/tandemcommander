# Fix log - 533-security-policy

Backlog item `security-policy-and-private-vulnerability-reporting`.

## Before (HEAD 866643efc)

- `git ls-files | grep -i security.md`: nothing; README.md had no section about security; `PRIVACY.md` *Contact* names the issue tracker only.
- `gh api repos/tandemcommander/tandemcommander/private-vulnerability-reporting` -> `{"enabled":false}`.
- `release.py status 0.5.1 --offline` -> `refused: not-higher`; no document described a fix of the previous MINOR.

## Decisions

- The item's third decision is carried word for word in the spec and followed. The second one (ten attempts) is about the
  procedure of a run, not about what is built.
- `SECURITY.md` is true before and after the setting is switched on: it names a way without details for the time when the form is missing.
- No response times, no e-mail address, no measure of "serious": nobody decided them. `PRIVACY.md` is unchanged (contract C7 of feature 083: only once the setting is on).

## After

- `SECURITY.md`; `README.md` section *Security*; `backlog/RELEASE.md` *Security fixes and advisories*; `architecture/13` §8 and §9.
- Links: the 3 relative targets exist; `releases`, `issues`, `security/advisories` answer 200; the report form redirects to the
  login page (302), so an account is needed, as the policy says.
- 2026-12-12 + 30 days = 2027-01-11; the date of 0.6.0 is the one in `CHANGELOG.md`.
- The claim about `release.py check` on a branch: in a worktree at `v0.5.0` it expects build 199, which 0.6.0 has.

## Findings fixed on the way

- `release.py` (severity 3): the build was the previous version's plus one. After a fix of the previous MINOR (0.5.1 with build 201)
  the next release from `main` would have got 201 again. Now it is the highest build of any release tag plus one; a tagged version
  keeps its own. New test `test_build_follows_the_highest_released_build`: FAIL before (186), PASS after (187).
  On this repository: 0.7.0 -> 201 and 0.6.1 -> 200 as before, 0.5.1 -> 201 (was 199).

## Review

1. 1 MUST, 3 SHOULD, 5 NOTE (highest severity 5). Fixed: "always a new PATCH version" in `SECURITY.md` was untrue (0.6.0 carried a
   security fix); in `backlog/RELEASE.md` the *Triage* status, the winget workflow that would run an old script from the tag, two
   fixes prepared at the same time, the way back to `main`, the findings that name the build, `git fetch --tags`.
   Left: "the previous MINOR" after a MAJOR step is not decided (the maintainer's, when 1.0.0 comes); the examples of a serious
   defect are the run's own and are named to the maintainer.

2. No MUST, 2 SHOULD, 3 NOTE (highest severity 4), all wording. Fixed: the order of two fixes of one defect (latest MINOR first);
   advisories only for vulnerabilities reported under the policy, the older fixes are in the changelog; the docstring of
   `release.py`; the pointer to the artifact check. Left: the README asks for a private report while the setting is off - the
   policy names the way for that time.

## Checks

- `build.cmd` (Debug): `BUILD SUCCEEDED`.

- `tools/release/test_release.py`: 53 tests OK (52 before).
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`. `BL check`: `TOTAL: 0`.
- `saltests` and GUI probes: not applicable, no product code changed. UI strings: none.

## Owed to a person (NOT DRIVEN)

Switching private reporting on and opening the form with another account; optionally `security.txt` on the website.
