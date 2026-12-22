# Closing report - 533-security-policy

Backlog item: security-policy-and-private-vulnerability-reporting - Publish SECURITY.md with a support policy and private vulnerability reporting
Outcome: closed

## What changed

- `SECURITY.md`: supported versions as decided, the private report form and a way without details while the form is missing,
  what happens after a report, where advisories are published.
- `README.md`: a section *Security* and the root file list.
- `backlog/RELEASE.md`: *Security fixes and advisories* - a report, a fix of the latest and of the previous MINOR.
- `tools/release/release.py`: the next build number follows the highest build of any release.
- `architecture/13-enterprise-readiness.md`: §8 and §9 item 2 say what is done.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **There was no security policy and no private way to report a vulnerability** (feature 533): `SECURITY.md` now says which versions
  get security fixes (the latest MINOR version, and for serious defects the previous one for 30 days), how to report a vulnerability
  privately on GitHub, and where advisories are published. No response times are guaranteed.

## Measurements (before / after)

- Before: no `SECURITY.md`, no word about security in `README.md`, private reporting `{"enabled":false}`. After: the policy is one click
  from the front page; the setting is still off, it is the maintainer's step.
- Build number of 0.7.0 after a tagged 0.5.1 with build 201: before 201 (used twice), after 202.

## Checks

Encoding guard `TOTAL: 0 finding(s)`; `BL check` `TOTAL: 0`; `build.cmd` Debug succeeded; `test_release.py` 53 tests OK. `saltests` and
probes: not run, no product code changed. All links of the policy checked.

## Reviews

1. 1 MUST (the policy promised that every fix is a PATCH version), 3 SHOULD, 5 NOTE: fixed but for two recorded notes.
2. No MUST, 2 SHOULD, 3 NOTE, wording: fixed but for one recorded note.

## Owed to a person

One line added to `manual-checks-owed-before-the-next-release`: switch private vulnerability reporting on and open the form with another
account, soon after the push; optionally `security.txt` on the website. When it is on, `PRIVACY.md` can get its second contact line
(`github-repo-housekeeping-091-083`).

For the maintainer to read: these parts of the public text are the run's wording, not a decision - no guaranteed response times, no bug
bounty, the examples of a serious defect.

## Findings fixed on the way

- `release.py` (severity 3): after a fix of the previous MINOR the next release would have got the same build number.

## New Inbox items

None.
