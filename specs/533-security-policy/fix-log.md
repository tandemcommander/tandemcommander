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

## Checks

- `tools/release/test_release.py`: 53 tests OK (52 before).
- `python tools/check_encoding.py --strict`: `TOTAL: 0 finding(s)`. `BL check`: `TOTAL: 0`.
- `saltests` and GUI probes: not applicable, no product code changed. UI strings: none.

## Owed to a person (NOT DRIVEN)

Switching private reporting on and opening the form with another account; optionally `security.txt` on the website.
