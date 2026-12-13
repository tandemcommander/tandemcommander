---
title: Decide how autonomous agent runs are kept away from the signing key and secrets
type: decision
status: open
severity: 5
area: tooling
source: analysis:2026_12_13
who: person
created: 2026-12-13
updated: 2026-12-13
verified: -
effort: ?
feature: -
related: [deepl-key-in-a-working-tree-every-local-account-may-modify, backlog-app-chat-can-read-secrets-and-auto-apply-them]
depends-on: []
reason: -
---

# Decide how autonomous agent runs are kept away from the signing key and secrets

## Problem

`loop.py` starts claude with `--permission-mode bypassPermissions` for item runs and for the opt-in
auto-triage. The auto-triage reads untriaged GitHub issue text verbatim - including third-party
comments and hidden HTML comments - with no person in between, on the workstation that holds the
code-signing certificate, the gh login and the DeepL key. A prompt injection in an imported issue
could therefore run arbitrary commands as the maintainer.

## Evidence

Analysis: [Antigravity](../../../analysis/2026_12_13/analysis_agy_neon_high_2026_12_13.md) TC-SEC-028

Read at 1c165131: `tools/backlog/loop.py:1028-1029` (`execute`), `:1485-1486` (`triage`);
`tools/backlog/backlog.py:2446-2471` (the import keeps all comments);
`.claude/skills/tandem-backlog/SKILL.md` §2.2 (the `ai backlog` label is the maintainer's opt-in).
Mitigations the analysis missed: runs take only *Next* items, which the maintainer orders; the
import needs the maintainer's label.

## Expected

The maintainer records a choice; implementation items follow from it.

## Question

How should autonomous runs (item runs and auto-triage) be separated from the signing certificate
and the other secrets on the workstation?

## Options

- **A - narrow auto-triage**: no bypass for the triage (allow-listed Read / Grep / Glob and
  `bin/backlog.sh`), item runs unchanged.
- **B - deny rules**: the loop's settings deny secret paths, the certificate store tools and
  `git push`, for both runs and triage.
- **C - separate account or VM**: runs under a Windows account or VM without the certificate and
  keys; signing stays the maintainer's step on the main account.
- **D - accept the risk**, with the label gate and the *Next* ordering documented as the controls.

## Recommendation

A + B now (cheap, no change to how runs work), C when the signing workstation is reorganised.

## Log

- 2026-12-13 — created (source analysis:2026_12_13)
- 2026-12-13 — moved to Decisions for the maintainer
