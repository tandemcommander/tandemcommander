# Tandem Commander 0.8.0

**Released 29 December 2026 · build 202 · Windows 11 or newer, 64-bit · feature release**

## New

- **Files on a phone can be opened, with previews** (#42). *F3* shows a file in the viewer, *Enter* or a double-click opens a read-only copy in its Windows program, and Space and Backspace go to the next and the previous picture. The *Thumbnails* view shows the previews the phone has ready.
- **One modern font, Segoe UI, that follows the text size of Windows.** Dialogs, messages and plug-in windows were in the old Tahoma and stayed small. The whole program now follows *Settings > Accessibility > Text size* up to 150 %, also when you change it while the program runs.
- **Files unpacked from a downloaded archive keep the Mark of the Web.** Windows and Office treat them as downloaded files again: Protected View, blocked macros and the SmartScreen check work. This holds for all archive types, external archivers and files opened inside an archive. Disks with FAT or exFAT cannot hold the mark.
- **SFTP connects to hardened servers that allow only encrypt-then-MAC algorithms** (#46). When a server and the program still have nothing in common, the message says what is missing.
- **The Configuration window can be made wider**, and it remembers its size.
- **A list of the third-party parts with every release** (`tandemcommander-0.8.0-sbom.cdx.json`, CycloneDX), with versions and licences.

## Changed

- **Commands of external archivers no longer use short DOS names**, which failed on disks without them. A command of yours that uses such a variable is changed to the long name in quotation marks at the first start. Check it once if it goes through PowerShell, `bash -c`, a batch file or a similar tool; `CHANGELOG.md` lists the cases. User menu, viewer and editor commands keep working as they are.
- **7z and RAR archives are read by 7-Zip 26.06**, with the security fixes made since 26.03.
- **The column *DOS Name (8.3)* is called *Short Name (8.3)*.**
- **Alt+1 says when the Tree view is not supported**, for example in an archive, on FTP or on a phone; until now nothing seemed to happen.
- **A smaller program icon** in *About* and on the splash screen.

## Fixed

**Data loss**

- **Undelete no longer damages a file after *Retry*.** When writing failed, for example on a full disk, *Retry* overwrote the beginning of the restored file with zeros and said nothing.
- **A document you save while a cancelled unpack is cleaned up is never deleted.** In doubt a file or folder stays.

**Freezes and crashes**

- **A server that stops answering no longer blocks the program for minutes.** Unpacking to a network folder with an external archiver, copying there and reading a panel can be cancelled. Archives that a plug-in unpacks (ZIP, 7z and others), packing to a server and deleting there still wait as before.
- **A folder with many photos on a phone no longer freezes the program** (#42). A small window counts the items, and one click on its *Close* or *Cancel* stops the reading.
- **A damaged or crafted `.tar.gz` no longer closes the program**; it is refused as corrupted.
- **Refreshing `HKEY_CURRENT_USER` in the Registry Editor** no longer takes a few seconds.

**Security**

- **A foreign library lying beside the program is no longer loaded with it**, for example a `version.dll` in the folder where you unpacked the portable edition. Plug-ins of other authors must keep their libraries in their own folder.
- **Stronger protection of every program file**: the shadow stack of newer processors and the compiler's protection against Spectre.

**Archives**

- **Packing with *Support long names* switched off** is no longer refused in nearly every folder.
- **Unpacking to a server with an external archiver** no longer stops now and then with "Access is denied" while moving a folder.

**Look**

- **Dark theme**: small wait and progress windows have a dark title bar, the Configuration window no longer flashes when a page is first shown, and two icons on *Confirmations* lost their black background.
- **Copy, Move and other windows in translated versions** no longer have a gap between the path and its button.

**Other**

- **An SFTP transfer ends at once with the reason** when the server refuses to renew the encryption keys.
- **Two folders on a phone that differ only by an accented letter** are told apart when you type a path.

---

Install over the previous version — settings are preserved · Free software under the GNU GPL v2 or later · <https://tandemcommander.org> · full detail in `CHANGELOG.md`
