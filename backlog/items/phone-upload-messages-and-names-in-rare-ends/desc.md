---
title: Copy to a phone: messages and names in three rare ends
type: bug
status: new
severity: 2
area: other-plugins
source: review:562
who: agent
created: 2026-12-28
updated: 2026-12-28
verified: -
effort: S
feature: -
related: []
depends-on: []
reason: -
---

# Copy to a phone: messages and names in three rare ends

## Problem

Three small leftovers of feature 562, found by its last review by reading; no file is lost in any of them. (1) When a phone makes a file or a folder but does not say its id, the list of names of the running operation does not know it: a second source whose name differs only in case (from a case-sensitive folder) is then sent under the same name without a question. (2) A move of a new file to the phone, cancelled during the check after the transfer, says nothing: the file is on the phone and the original is still on the disk. The same when the original cannot be deleted after Cancel. (3) Two texts say more than is known: a new file whose last request never returned is told as 'cannot be written ... it is not known whether this was done', and a replacement whose size the phone does not report as 'not transferred whole'.

## Evidence

Review 4 of feature 562 (`specs/562-phone-view-thumbnails/fix-log.md`, *Round 4*), read in `src/plugins/portables/wpdops.cpp`, function `UploadFile` (the branches after `Commit`, `IDS_ERRMOVEKEPT`, `IDS_ERRMOVESOURCE`, `IDS_ERRINCOMPLETE`) and `UploadDir`, and `src/plugins/portables/wpdsession.cpp`, `CWpdLink::Commit` and `CWpdLink::CreateFolder` (`WPD_E_MAYBEDONE`). Not measured.

## Expected

A name that may exist on the phone is not used again in the same operation; a cancelled move says that the original stays; the two texts say only what is known. Each with a row of `specs/562-phone-view-thumbnails/probe/rows562.ps1`.

## Log

- 2026-12-28 — created (source review:562)
