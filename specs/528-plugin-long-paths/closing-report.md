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
