---
title: SFTP: 'yes to all' for existing files, and no automatic sleep during a transfer
type: improvement
status: in-progress
severity: 5
area: sftp
source: manual
who: agent
created: 2027-01-02
updated: 2027-01-02
verified: 2027-01-02 7885edb1b
effort: M
feature: 578
related: []
depends-on: []
reason: -
---

# SFTP: 'yes to all' for existing files, and no automatic sleep during a transfer

## Problem

Two things are missing in a copy or a move over SFTP.

1. **No "yes to all".** When files of the same name exist, the program asks about each of them: *Yes* = this file, *No* = skip it, *Cancel* = skip the rest. All the rest can be skipped at once, but not overwritten at once. Who copies a folder of 300 files over an older copy of it answers 300 questions.
2. **The computer may fall asleep during a transfer.** Nothing tells Windows that work is going on. With the usual power settings a long transfer that nobody touches is interrupted by the automatic sleep; it goes on only after somebody wakes the computer, and only when the connection to the server has survived (feature 577).

## Evidence

Read at 316746bad:

- `src/plugins/sftp/operats.cpp`: `enum COverwriteMode` has `ovAll`, and `ConfirmOverwrite` (download) and `ConfirmOverwriteRemote` (upload) obey it, but nothing ever sets it: both show a box with `MB_YESNOCANCEL`, and only *Cancel* changes the mode (`ovSkipAll`).
- The same file, the place that calls `ResumePrompt`: a smaller local file that looks like the beginning of the remote one gets a question of its own (*continue* / *overwrite* / *leave*), also once per file.
- `src/plugins/shared/spl_gen.h`: the program already has the question with the buttons *Yes / All / Skip / Skip all / Cancel* (`DialogOverwrite` with both files, `DialogQuestion` with a text of its own, both with `BUTTONS_YESALLSKIPCANCEL`); the archive plug-ins and the copying on disks use it.
- No call of `SetThreadExecutionState`, `PowerCreateRequest` or `PowerSetRequest` in `src/` outside `src/common/dep/`.
- Both directions run through `CSFTPTransfer::Run` (`src/plugins/sftp/transfer.h`), created at two places of `operats.cpp`.

## Expected

**Yes to all**

- The question about an existing file offers: this file, all files, skip this file, skip all, and stop the whole operation. It does so in a download and in an upload, in a copy and in a move, with the look and the words the rest of the program uses.
- After *all* no existing file of the same operation is asked about again, in any of its folders; the question about continuing a partly downloaded file does not come either, such a file is overwritten whole. The next operation asks again.
- *All* answers only this one question. It never covers a read-only file, two source files that land on one target, alternate data streams that would be lost, or any error.
- The default button and *Esc* change no file.
- What the question says today about hard links, ACL and extended attributes of a file on the server is still said.

**No automatic sleep**

- While a transfer over SFTP moves files, the computer does not go to sleep by itself. The screen may turn off and lock as usual.
- The user's own sleep, a closed lid, a restart or a shutdown is not prevented.
- It ends with the transfer, however that ends (done, error, *Cancel*, lost connection, file system closed by force), and while a question waits for an answer: a forgotten question does not keep a notebook awake.
- A failed request to Windows is no error of the transfer.

Both are proved by rows of a probe that fail with the program before the change; the texts fit in all eleven languages; `CHANGELOG.md` names both.

## Decisions

- The question about existing files gets a "yes to all" button. - Answering hundreds of questions one by one makes no sense. (2027-01-02)
- The program prevents the automatic sleep of the computer during an SFTP transfer. - A long transfer left alone has to finish. (2027-01-02)

## Notes

Proposals, not decisions; the run checks them:

- `DialogQuestion` with `BUTTONS_YESALLSKIPCANCEL` keeps the whole present text; `DialogOverwrite` shows size and date of both files, which helps the decision more, but has no room for the sentence about hard links and ACL. *Cancel* changes its meaning from "skip the rest" to "stop", so the sentence in brackets of both texts goes.
- The dialog has to be shown through `CSFTPTransfer::Ask` like every other question.
- For the sleep either `SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED)` on one thread that also takes it back, or a power request with a reason text. `powercfg /requests` shows it only to an administrator; whether `CallNtPowerInformation(SystemExecutionState)` shows it to a probe without those rights was not tried.
- Not part of this item: the ordinary copying on disks, FTP and the archives. They do not prevent the sleep either.

## Log

- 2027-01-02 — created (source manual)
- 2027-01-02 — edited Notes
- 2027-01-02 — edited Decisions
- 2027-01-02 — moved to Next position 1
- 2027-01-02 — verified at 7885edb1b: nothing sets ovAll; no call of SetThreadExecutionState or a power request in src outside dep
- 2027-01-02 — run started, feature 578
