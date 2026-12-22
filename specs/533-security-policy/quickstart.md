# Quickstart - 533-security-policy

1. `git ls-files SECURITY.md` prints the file; `README.md` links it.
2. Every relative link of `SECURITY.md` and every new link of `README.md` names a tracked file; every `github.com` address except the report form answers 200 (the form needs a login).
3. The example: 2026-12-12 + 30 days = 2027-01-11 (`python -c "import datetime as d; print(d.date(2026,12,12)+d.timedelta(30))"`), and 0.6.0's date matches `CHANGELOG.md`.
4. `python tools/release/release.py status 0.5.1` reports `not-higher`, as `backlog/RELEASE.md` says.
5. After the maintainer's step: `gh api repos/tandemcommander/tandemcommander/private-vulnerability-reporting` answers `enabled: true` and the form opens for a signed-in user.
