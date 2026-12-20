---
title: SFTP: logging in with a one-time code (second factor) does not work
type: feature
status: open
severity: 5
area: sftp
source: manual
who: both
created: 2026-12-20
updated: 2026-12-20
verified: -
effort: M
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: logging in with a one-time code (second factor) does not work

## Problem

When a server asks additional questions at login, such as a one-time code, the plug-in answers each of
them with the saved password. Logging in with a second factor therefore always fails, and the password is
sent as the answer to a question that did not ask for it.

## Evidence

By reading at f48b4167: `src/plugins/sftp/session.cpp`, the keyboard-interactive callback around line 85: it
ignores `prompts`, `name` and `instruction` and answers all prompts with `g_kbdPassword`. The copies
of the password it allocates are freed by the library without being wiped (reported by an outside review,
not checked).

## Expected

A single hidden prompt for the password is answered with the saved one, as today. Every other prompt is
shown to the user with the server's text, hidden when the server says so. Cancelling ends the login.
Nothing the user types there is saved, and copies of secrets are wiped.

## Approach

The callback runs on the connection thread; the question must be asked in the window's thread. Reconnects
and transfers in the background need the same route. The server's text is foreign: show it as plain text
with a limited length.

## Notes

The person's part: a check against a real server with a second factor. Check whether `PRIVACY.md` needs a change.

Found on 2026-12-20 while checking a comparison of the Open Salamander forks made outside the repository; the maintainer asked for these items the same day.

## Log

- 2026-12-20 — created (source manual)
- 2026-12-20 — moved to Next
