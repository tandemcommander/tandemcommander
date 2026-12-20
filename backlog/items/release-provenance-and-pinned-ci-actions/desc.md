---
title: Release provenance: pinned CI actions, published hashes, build attestations
type: tech-debt
status: rejected
severity: 3
area: enterprise
source: manual
who: both
created: 2026-12-13
updated: 2026-12-20
verified: -
effort: M
feature: -
related: [pr-comment-guard-passes-prs-whose-changes-it-never-checked, release-signing-passes-files-whose-signature-lacks-timestamp]
depends-on: []
reason: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
---

# Release provenance: pinned CI actions, published hashes, build attestations

## Problem

Releases are built and signed on the maintainer's workstation without attestations, SHA-256 hashes are not published in the release steps, and one CI action is pinned to `@master`.

## Evidence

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

## Expected

CI actions pinned by commit SHA; SHA-256 of every release asset published in the release notes; optionally `/Brepro` and a recorded toolchain; later a CI-built release with GitHub build attestations (needs cloud signing - the person's part).

## Notes

2026-12-20: the fork comparison also reports missing published hashes and build attestations.

## Log

- 2026-12-13 — created (source manual)
- 2026-12-13 — extended from analysis:2026_12_13 (SEC-22, TC-SEC-026)
- 2026-12-13 — relations from analysis:2026_12_13
- 2026-12-13 — moved to Next
- 2026-12-15 — related item winget-publishing-runs-an-unverified-wingetcreate-with-token done in feature 496
- 2026-12-20 — extended after the check of the fork comparison, 2026-12-20
- 2026-12-20 — moved to Rejected: merged into ci-builds-only-debug-and-runs-none-of-the-build-checks to save runs - one run does the work of both; maintainer 2026-12-20
