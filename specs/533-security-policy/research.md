# Research - 533-security-policy

Sources: GitHub Docs (privately reporting a vulnerability; configuring private vulnerability reporting; publishing a
repository security advisory; managing vulnerability reports; REST releases), read 2026-12-22.

## R1 The private form

- **Decision**: link `https://github.com/tandemcommander/tandemcommander/security/advisories/new` and name the button *Report a vulnerability*.
- **Rationale**: this is the form; a report stays private, the reporter is added to the advisory as a collaborator and is credited.
- **Alternatives**: an e-mail address - none was decided, and publishing a personal one is the maintainer's choice.

## R2 The setting is off

- **Decision**: name a fallback: a public issue that only asks for a private contact.
- **Rationale**: measured `{"enabled":false}`; `main` is pushed before the maintainer acts.
- **Alternatives**: hold the file back until the setting is on - the item asks for the file and gives the setting to a person.

## R3 A fix for the previous MINOR

- **Decision**: describe the steps in `backlog/RELEASE.md`; do not change `release.py`.
- **Rationale**: `release.py` refuses such a version (`not-higher`) on purpose, and the branch carries the tool as it was at its tag, so a change on `main` would not reach it for the versions released so far. GitHub makes a newly published release the latest one by default, and the program's update check reads `releases/latest`: the older version must be published with that switched off.
- **Alternatives**: teach the tool a second line of releases - a feature of its own for a rare case.
