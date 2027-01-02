---
title: SFTP: small leftovers of the second review of 578 (message after Cancel, names with other case rules, one probe row)
type: bug
status: new
severity: 2
area: sftp
source: review:578
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# SFTP: small leftovers of the second review of 578 (message after Cancel, names with other case rules, one probe row)

## Problem

Small things remain around the question about an existing file, none met in ordinary use:

1. The connection is lost while the question stands, and the user answers *Cancel*: the transfer ends, but the message "The connection to the server was lost" still comes, although the user has just stopped it.
2. A server that compares names by the full rules of Unicode (e.g. an ext4 folder with `casefold`) takes `straße.txt` and `strasse.txt` for one file. The program does not know it: a move to such a server answered with *All* leaves one of the two files. Before 578 a question stood in front of it.
3. No row of the probe has a read-only file of the server as the first existing one.

## Evidence

Review round 2 of feature 578, at 99a66fedc:

1. `COperationCtx::MayOverwrite` in `src/plugins/sftp/operats.cpp`, case `IDCANCEL`: `Cancelled` of the operation is not set there, so `ReportSessionLost` shows its box. Measured with keep-alive 2 s and a server ended under the open question.
2. `CRemoteWritten` and `SftpNameKeyAlloc` (`src/plugins/sftp/sftputils.cpp`): the key covers the case and the composed form, not full case folding. By reading, not measured.
3. `specs/578-sftp-yes-to-all-no-sleep/probe/sftp578_probe.ps1`: only the harness covers that order (`CSftpOverwriteAnswers`); a row of the reviewer passed.

## Expected

No message about the connection after the user has stopped the transfer. Two names that are one file for such a server are noticed before the second replaces the first, or the limit is written down with its reason. A row with a read-only file first.

## Log

- 2027-01-02 — created (source review:578)
