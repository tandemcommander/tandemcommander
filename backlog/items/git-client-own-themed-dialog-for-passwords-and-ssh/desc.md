---
title: Git Client: own themed dialog for passwords and SSH passphrases
type: feature
status: rejected
severity: 5
area: git-client
source: leftover:449
who: agent
created: 2026-12-04
updated: 2026-12-04
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: neni treba
---

# Git Client: own themed dialog for passwords and SSH passphrases

## Problem

Git Client asks Git's credential helper (Git Credential Manager) for HTTPS credentials; an SSH key with a passphrase or an unknown host key cannot be answered (GIT_TERMINAL_PROMPT=0, no console), so the operation fails (review I2-I4 #15, PLAUSIBLE).

## Evidence

(to be written)

## Expected

A themed askpass dialog (GIT_ASKPASS / SSH_ASKPASS with SSH_ASKPASS_REQUIRE) that asks in the Git window; nothing stored by the plug-in. Clarify 449 Q048 (specs/449-git-client-plugin/spec.md).

## Log

- 2026-12-04 — created (source leftover:449)
- 2026-12-04 — moved to Rejected: neni treba
