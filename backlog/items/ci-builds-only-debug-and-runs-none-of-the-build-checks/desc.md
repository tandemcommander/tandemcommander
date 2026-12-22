---
title: Build and release: CI on every push, pinned actions, provenance, certificate renewal
type: improvement
status: in-progress
severity: 4
area: build-release
source: analysis:2026_12_13
who: both
created: 2026-12-13
updated: 2026-12-23
verified: 2026-12-23 7b645bec7
effort: L
feature: 535
related: [ci-msvc-dev-cmd-action-has-no-node-24-release, code-signing-certificate-renewal-plan, pr-comment-guard-passes-prs-whose-changes-it-never-checked, release-provenance-and-pinned-ci-actions, release-signing-passes-files-whose-signature-lacks-timestamp, two-stray-files-are-tracked-in-the-repository-root]
depends-on: []
reason: -
---

# Build and release: CI on every push, pinned actions, provenance, certificate renewal

## Problem

`pr-msbuild.yml` builds Debug Win32 / x64 only; Release x64 (what ships) and the Python guards of
`build.cmd` (`check_encoding.py` and the others) never run on a pull request.

Merged from `release-provenance-and-pinned-ci-actions` (Release provenance: pinned CI actions, published hashes, build attestations):

Releases are built and signed on the maintainer's workstation without attestations, SHA-256 hashes are not published in the release steps, and one CI action is pinned to `@master`.

Merged from `code-signing-certificate-renewal-plan` (Plan the signing-certificate renewal so installed copies keep updating):

The update check accepts only pinned signer thumbprints. If the renewed certificate (the current one expires 2027-08-03) signs a release before a release carrying its thumbprint is installed, every installed copy refuses the new installer. The comment next to the thumbprint also has day and month swapped.

Merged from `two-stray-files-are-tracked-in-the-repository-root` (Two stray files are tracked in the repository root):

The files `True` and `probe.obj` in the repository root are leftovers of earlier work. They confuse readers of the public repository.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-060 (part 4)

Read at 1c165131: `.github/workflows/pr-msbuild.yml:18`, `:32`.

Merged from `release-provenance-and-pinned-ci-actions` (Release provenance: pinned CI actions, published hashes, build attestations):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §9 item 9.

`.github/workflows/pr-msbuild.yml:51` (`ammaraskar/msvc-problem-matcher@master`); `tools/codesign/codesign.cfg:12`; no `/Brepro`.

Analysis: [Codex](../../../analysis/2026_12_13/analysis_codex_sol_6_2_high_2026_12_13.md) SEC-22; [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-026 (part 4)

Verified at 1c165131 (2026-12-13): all 10 `uses:` lines are unpinned, not only `@master` -
`actions/checkout@v7` (3x), `actions/upload-artifact@v7` (2x), `actions/github-script@v9` (2x, one
in a `pull_request_target` job with `issues` / `pull-requests: write`), `microsoft/setup-msbuild@v3`,
`ilammy/msvc-dev-cmd@v1`, `ammaraskar/msvc-problem-matcher@master` (`pr-msbuild.yml:51`). Also add
`persist-credentials: false` to `pr-msbuild.yml:38` and `winget-publish.yml:49`, and a Dependabot
(github-actions) configuration to keep the SHAs current. Third-party actions run only in
`pr-msbuild` (read-only token, no secrets). A compromised earlier action could put a fake
wingetcreate on `GITHUB_PATH` (see the winget item).

Merged from `code-signing-certificate-renewal-plan` (Plan the signing-certificate renewal so installed copies keep updating):

Analysis of 2026-12-13 at f182e26b, by reading (not measured unless stated): `architecture/13-enterprise-readiness.md` §8, §9 item 5.

`src/common/salupdinstall.h:200-202` (thumbprints; comment at :201 says 2027-03-08); `backlog/RELEASE.md:164` (expiry 2027-08-03).

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-045 (updater part)

Verified at 1c165131 (2026-12-13): the updater pins signers by SHA-1 thumbprint
(`src/updinstall.cpp:545`, list `src/common/salupdinstall.h:200-202`) and checks no revocation
(`:527-531`, `WTD_REVOKE_NONE` - deliberate in 420, no network:
`specs/420-auto-update-install/contracts/download-and-verification.md` D4, `research.md:33`).
For the plan:
- Document in the renewal and compromise procedure that a stolen key is disowned only by a release
  that drops its pin - revocation never reaches installed copies.
- Decide whether to check revocation online with a soft fail (then `PRIVACY.md` lists the CRL /
  OCSP traffic in the same change) or never (documented).
- Optionally pin by SHA-256 when the list next changes (`check_update_pin.py`, `codesign.cfg`);
  a SHA-1 second preimage on a CA-issued certificate is not a practical attack - scanner hygiene.
Abusing the missing revocation check needs both a stolen key and control of the GitHub release
(the installer's SHA-256 comes from the GitHub API).

Merged from `two-stray-files-are-tracked-in-the-repository-root` (Two stray files are tracked in the repository root):

`git ls-files` at f48b4167. `True` came with `ae17da1a`, `probe.obj` with `d855eec6`.

## Expected

A Release x64 leg and the guards, or a recorded decision that pull-request CI stays a smoke test.

Merged from `release-provenance-and-pinned-ci-actions` (Release provenance: pinned CI actions, published hashes, build attestations):

CI actions pinned by commit SHA; SHA-256 of every release asset published in the release notes; optionally `/Brepro` and a recorded toolchain; later a CI-built release with GitHub build attestations (needs cloud signing - the person's part).

Merged from `code-signing-certificate-renewal-plan` (Plan the signing-certificate renewal so installed copies keep updating):

`backlog/RELEASE.md` has a dated renewal step (order the certificate, ship its thumbprint in a release at least one cycle before first use); the comment is correct; the admin guide documents the exact AppLocker/WDAC publisher rule and what changes at renewal.

Merged from `two-stray-files-are-tracked-in-the-repository-root` (Two stray files are tracked in the repository root):

Both files are removed after a check that nothing uses them, and `.gitignore` covers stray object files in the root.

## Decisions

- This item is one feature and is never split; its size or the length of a run is never a reason to stop or split (stop-rules row 5, condition c) - the maintainer wants big items finished whole (2026-12-20)
- Stop rules 2 and 3 count ten here, not three: ten honest fix attempts, ten review rounds with MUST findings (and no progress in three in a row) before a stop - success matters more than speed (2026-12-20)
- The run does the technical part (CI on every push to main with a Release x64 leg, the guards of build.cmd and saltests, pinned actions, published hashes) and may write the certificate renewal steps into `backlog/RELEASE.md`; what only the maintainer can do (buying the certificate, GitHub settings, attestations that need his account) becomes lines of the release checklist, never a stop (2026-12-20)

## Notes

No security defect; optional.

2026-12-20: the workflow starts only for pull requests, and work goes straight to `main`, so nothing is checked on the server: GitHub lists 0 runs of `pr-msbuild.yml`. Wanted besides the Release leg: a run on every push to `main`, the guards of `build.cmd` and `saltests` really executed, not only compiled. The ban of `forbid-code-page-windows-file-calls-in-the-core` is then checked as part of the build.

Merged from `release-provenance-and-pinned-ci-actions` (Release provenance: pinned CI actions, published hashes, build attestations):

2026-12-20: the fork comparison also reports missing published hashes and build attestations.

Merged from `code-signing-certificate-renewal-plan` (Plan the signing-certificate renewal so installed copies keep updating):

The person's part is buying and installing the certificate.

2026-12-20: the end date 2027-08-03 was read from the signature of the released 0.6.1 installer; the comment in `salupdinstall.h` is the wrong one.

Merged from `two-stray-files-are-tracked-in-the-repository-root` (Two stray files are tracked in the repository root):

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

2026-12-20: the maintainer merged related items into this one to save runs; every *Expected* above, its own and the merged ones, is part of this item.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Next
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — severity 2 -> 4: the workflow has never run, so no check runs on the server at all
- 2026-12-20 — Problem of release-provenance-and-pinned-ci-actions merged in
- 2026-12-20 — Evidence of release-provenance-and-pinned-ci-actions merged in
- 2026-12-20 — Expected of release-provenance-and-pinned-ci-actions merged in
- 2026-12-20 — Notes of release-provenance-and-pinned-ci-actions merged in
- 2026-12-20 — Problem of code-signing-certificate-renewal-plan merged in
- 2026-12-20 — Evidence of code-signing-certificate-renewal-plan merged in
- 2026-12-20 — Expected of code-signing-certificate-renewal-plan merged in
- 2026-12-20 — Notes of code-signing-certificate-renewal-plan merged in
- 2026-12-20 — Problem of two-stray-files-are-tracked-in-the-repository-root merged in
- 2026-12-20 — Evidence of two-stray-files-are-tracked-in-the-repository-root merged in
- 2026-12-20 — Expected of two-stray-files-are-tracked-in-the-repository-root merged in
- 2026-12-20 — Notes of two-stray-files-are-tracked-in-the-repository-root merged in
- 2026-12-20 — merged with release-provenance-and-pinned-ci-actions, code-signing-certificate-renewal-plan, two-stray-files-are-tracked-in-the-repository-root to save runs (maintainer 2026-12-20)
- 2026-12-20 — merge note
- 2026-12-20 — maintainer decisions 2026-12-20: never split, ten attempts, item answers
- 2026-12-23 — verified at 7b645bec7: clean clones: the msbuild command of the workflow fails for Win32 and x64, no push trigger, 10 unpinned uses, two stray files, wrong date comment
- 2026-12-23 — run started, feature 535
