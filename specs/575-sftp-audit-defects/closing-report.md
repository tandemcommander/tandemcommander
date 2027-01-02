# Closing report - 575-sftp-audit-defects

Backlog item: sftp-defects-found-by-the-audit-of-libssh-openssl-and-window - SFTP: defects found by the audit of libssh, OpenSSL and the transfer window
Outcome: closed

## What changed

All 28 points are settled: 27 repaired, one (the end of Windows during a transfer, point 25) shown to be no defect. The table of every point, before and after, is in `fix-log.md`. For the user:

- *Resume* continues only what really is the beginning of the file on the server, and says what its three answers do; the default is *Cancel*.
- A move never removes the only copy: two files or folders that land on one, a file changed meanwhile, a folder replaced by a link, additional data streams. A refused replacement keeps the old file.
- Copied and moved files keep their date in both directions. *View* shows the present content. *Cancel* in an error ends the transfer. A missing target folder is offered, a relative target is refused.
- A hostile server cannot reach other folders by a name with a slash, fill memory or disk, keep the program waiting with crumbs, or hide the type of a file with invisible characters.
- The library: every hash, signature and encryption is checked for its result, private parts are wiped, crashes at refused memory are gone, an expired password is told as such (patches 12-20 of libssh; the OpenSSL tree is
  unchanged).
- The setting *Keep-alive stop after* is gone; it never did anything.

Point 21 was the whole item `sftp-small-leftovers-of-the-transfer-window`: its five points are done here.

Limits: dates of folders are not kept; a file that changes while it is being read is not noticed; where no temporary file can be made, a failed download leaves the old file incomplete and says so; OpenSSL 3.5.10 keeps a lock
after one refused allocation of 24 bytes.

## Measurements (before / after, commands)

- `probe/sftp575_probe.ps1` (own server in memory): the program of 574 fails 22 of the first 26 rows; the new one passes all 35.
- The test client of 574 against today's hostile suite fails the new rows (list in `fix-log.md`, *Negative control of the library*).
- Speed against the program of 574, the eight cases: within 3 % (Debug, both programs in turn). One case was 12 % slower until `MAX_BUF_SIZE` came back (`fix-log.md`, *The speed*).

## Checks (encoding guard, build, saltests, probes - with numbers)

- `check_encoding.py --strict`: `TOTAL: 0 finding(s)`; `build.cmd full` and `build.cmd portable`: succeeded; `translator.vcxproj` Release Win32 from scratch: built
- `saltests`: 801,893 checks, 0 failed; unit harness of the plug-in 307 of 307
- `sftp575_probe.ps1`: 35 rows; `sftp574_probe.ps1`: 20 rows; `sftp573_probe.ps1`: 40 rows; 0 failed
- Hostile suite: 817 of 817, 2 x 277 of 277, 8,318 of 8,318 with failing memory
- `matrix572.py` 50 of 50, `openssh573.py` 18 of 18, `openssh564.py --mb 20` 101 of 101; `import_libssh.py --check` 0 differences; `test_sbom` OK, `sbom check` 0
- Translations: 11 languages, 0 gaps, `test_translate_fit.py` 48 OK, `slt --verify` byte-exact

## Reviews (findings and what was done)

Both consultants on the plan and on the finished diff (19 findings on the diff, each with its answer). Three independent reviews: the first 2 MUST, 2 SHOULD and 3 NOTE, all repaired; the second no MUST, 2 SHOULD and 3 NOTE,
all repaired; the third, of the last repairs, no MUST, no SHOULD and 3 NOTE of severity 1-2, nothing changed.

## Owed to a person (the lines added to the release checklist)

One line: Alt+Insert on `..` in an SFTP panel (real clipboard), and the dates of a copied file with a real server.

For the maintainer to close or triage (this run changes no other item):

- `sftp-small-leftovers-of-the-transfer-window`: done here in all five points.
- Settled by the change of the library, each with rows of the hostile suite: `sftp-closing-a-file-in-the-middle-of-a-send-loses-session` (`stop-slow-upload-keeps-*`, `stop-upload-not-read`),
  `sftp-open-handles-of-lost-connection-leak` (the memory rows count every block), `sftp-short-reply-waits-for-timeout` (`*-short`), `sftp-an-open-that-fails-after-an-ok-reply-hides-the-real` (`open-answered-ok*`,
  `opendir-answered-ok*`).

`PRIVACY.md` stays true and is not changed. An upload now also sends the date of the last change of the file, to the user's own server only.

## Findings fixed on the way (severity 5 or less, stop-rules rule 11)

Those of the consultants and the reviews (`fix-log.md`); the older one among them: a folder on the server whose name is no UTF-8 could not be downloaded. The row RESUME of the probe of 574 used a local part with other
content; it takes the real beginning now.

## New Inbox items (slug - title)

None.
