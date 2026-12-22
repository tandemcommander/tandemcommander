# Closing report - 528-plugin-long-paths

Backlog item: plug-in-interface-for-long-paths - Plug-in file systems and archives work with paths longer than 259 bytes
Outcome: closed

## What changed

- Plug-in interface **113** (`contracts/plugin-api-113.md`): a plug-in declares how long a path it works with and gets methods that name the size
  of every buffer. Everything is appended; a plug-in built earlier behaves as in 112.
- The program keeps paths of archives and of plug-in file systems whole: 32,767 UTF-16 units, as Windows counts. Longer is refused.
- ZIP, 7-Zip, TAR, CAB, disc images, SFTP, FTP, Registry Editor, Portables and Undelete declare the new limit.
- Walking deep registry keys shows no error box; the directory line and the histories hold the whole path or leave it out; the item found by
  Find in the Registry Editor is focused by its whole name.

### CHANGELOG entry (no `[Unreleased]` section exists - for the maintainer to add)

- **Folders deeper than 259 bytes in archives, on SFTP and FTP servers and in the Registry Editor could not be used** (feature 528):
  they were left out of the panel, refused, or showed an error box at every step, sooner with names in Czech, Chinese and other scripts. They
  now open, copy, delete and rename like any other, up to 32,767 characters as in Windows (Registry Editor 512). The Registry Editor no longer
  deletes or renames another key than the selected one when the name does not fit, and 7-Zip keeps the old archive until the new one is
  in place. Plug-ins built for older versions work as before (plug-in interface 113). Limits: CAB keeps 255 bytes (its format), an SFTP
  request about 32,000 bytes of paths.

## Measurements

Before (ea4a42b4f) and after, Debug x64; every table and command in `fix-log.md`, the output in `probe/result_before.txt` and
`probe/result_after.txt`.

- Error boxes while walking deep registry keys (probe 494 `-Only DEEP`): 3, 5, 5, 5, 5, 2 -> 0.
- Archives with folders 300 to 5,000 characters deep (`arc528`): a message at every opening, 1 of 4 files copied -> all listed, copied, added, deleted.
- SFTP and FTP folders 600, 3,000 and 200 Chinese letters deep (`srv528`): the address was refused -> opened, walked, copied both ways, renamed, deleted.
- The 112 `regedt.spl` and `zip.spl` in the new program (`old528`): load and answer as before.

## Checks

- Encoding guard 0 findings; `build.cmd` succeeded; `saltests` 663,162 checks, 0 failed; code-page calls, plug-in services and path buffers 0
  findings. The switched-off plug-ins and samples that build here were compiled only.
- Probes of the feature on the final build: `arc528` 144, `focus528` 19, `srv528` 54 (0 listening sockets), `hostile528` 54, `old528` 9,
  494 DEEP 2 rows PASS; 0 FAIL, 0 NOT DRIVEN.
- Regressions: every probe of the Registry Editor (287, 294, 297, 390, 406, 486, 124, 129, 189, 190, 191, 257; 292, 296, 391 on the build before
  round 2), of archives (252, 273, 290, 306, 309, 320, 321, 325, 110, 113, 153, 383, 396, 399, 479, 481, 260, 505, 356, 378, 332, 337, 099) and of
  servers (279, 477, 385, 233). The rows that fail are explained in `fix-log.md`, *Regressions*; none is a defect of this feature.
- Opening a ZIP of 100,000 files, median of 5: 1,568 ms, the 112 program 1,630 ms.

## Reviews

- The contract: one agent and `codex` before the code (7 MUST, all taken over).
- Round 1, two agents: 1 MUST (a longer copy target for an old plug-in), fixed.
- Round 2, two fresh agents: no MUST; 13 broken variants of the pure rules, every one caught by `saltests`.
- Round 3, one fresh agent, the changes after round 2: no MUST.

## Owed to a person

One line of `manual-checks-owed-before-the-next-release`: real SFTP and FTP servers, a phone in Portables, Undelete, dragging and the
clipboard from a deep folder of an archive. And the CHANGELOG entry above.

## Findings fixed on the way

`fix-log.md`, *Findings fixed on the way* and *Review*. The heaviest: Registry Editor's Delete and Quick Rename worked on another key than
the focused one when a name did not fit; 7-Zip removed the archive before its replacement had the name; an archive 4,000 folders deep ended
the program.

## New Inbox items

- `sftp-link-length-of-the-reply-is-not-checked` - SFTP: a hostile server makes the program read past a reply when it resolves a link
- `missing-deep-server-path-asks-once-per-folder` - SFTP, FTP: a missing path thousands of folders deep is shortened by one request a folder
