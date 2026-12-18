# Tandem Commander 0.6.1

**Released 18 December 2026 · build 200 · Windows 11 or newer, 64-bit · bug-fix release**

## Fixed

**Data loss**

- **Unpacking stays inside the folder you chose.** A crafted ZIP, CAB, `.gz`, tar or cpio archive could write a file two folders above the target (for example into a Startup folder) or into a hidden stream of another file. Names inside archives are now made safe Windows names inside the target (`..` parts dropped, `a:b` becomes `a_b`, `CON` becomes `_CON`); archives with ordinary names unpack exactly as before.
- **Undelete restores only into the target folder.** A crafted or damaged NTFS, FAT or exFAT volume could name a deleted file, folder or stream so that viewing or restoring it wrote outside the chosen folder. Such an item or stream is refused with Skip / Skip all / Cancel and nothing of it is written; everything else is restored. Such an item cannot yet be recovered under another name.
- **Viewing a file on a hostile SFTP server can no longer write a file anywhere on your computer.** The viewed copy always stays in the program's temporary folder under a cleaned name, and the temporary-file store refuses a name with a path from any plug-in.
- **A disc image is kept when an unpack missed part of it.** With *Delete archive after unpacking*, a crafted or damaged ISO 9660, DMG, ISZ or Nero image was deleted although a folder or a block of it had not been extracted; the unpack now fails and keeps the image. The same holds with *Show Session As Directory* off, when an earlier session's HFS+, UDF, APFS or Xbox part is not listed.
- **Mac disc images extract with their data**: hard-linked files are no longer extracted empty, and HFS+ files of a mixed-mode or multi-session image are read from the track they were listed from instead of another session's data.
- **A Nero image of a disc with index points no longer loses its second session.**
- **The Registry Editor's Export keeps the old file until the new one is complete.** Exporting over an existing `.reg` file deleted it first, and a failed export left no file at all; key names with quotation marks now export correctly, and the whole registry can be exported without administrator rights.

**Privacy and security**

- **Crafted files no longer crash, hang or corrupt the program**: old ZIP methods (Shrink, Implode), `.bz2` and `.tar.bz2` (bzip2 1.0.8), DMG, ISZ and Nero images, RPM packages and cpio archives, dBase `.dbf` files in the Database Viewer, photos with crafted Exif data in PictView (libexif 0.6.26) and damaged disks in Undelete. Such a file is reported as damaged or refused; well-formed files open as before.
- **SFTP accepts only the host key you approved.** After *Trust and Store* or *Connect Once*, the login connection could present another key unnoticed; any other key now brings the "HOST KEY HAS CHANGED" warning back before anything is sent. A hostile server can also no longer make the plug-in free memory twice.
- **Other users and programs can no longer keep Tandem Commander from starting or break a running copy.** The settings lock, the start-up marks, the list of running copies and the Explorer copy hook's memory now belong to your own account and session. Copies of 0.6.0 and older running at the same time do not share them with this version.
- **The Git Client asks before trusting a repository whose hook is named in capitals** (`Post-Checkout`, `PRE-COMMIT.EXE`), which Git for Windows runs as a hook, and lists a repository's choice of a graphical merge or diff tool.
- **The Registry Editor obeys the administrator's "Prevent access to registry editing tools" policy**: with it set, the plug-in refuses to open, search, export or edit the registry.

**Git Client**

- **Push with tags also pushes tags made without a message.** The option now reads *Also push this branch's tags the remote does not have*; a tag the remote has for another commit is never overwritten - the push says which tag failed and pushes the rest.
- **Git LFS downloads and uploads show their progress** (percentage, counts, amount and rate) instead of "Contacting the remote...", and *Checkout LFS Files* now puts the files' content into the working tree instead of leaving pointer files.
- **A tab no longer shows an empty History** after its first read ended in the background, and closing a background tab no longer resets the active tab's history filter and commit message.
- **The progress window no longer flickers**, its bar only moves forward, a quick operation no longer flashes the window, and a huge one-line diff no longer takes hundreds of MB of memory.

**Dark theme**

- **Dark looks the same across the program**: one checkbox glyph, readable frames of fields, lists, group boxes and buttons, dark spins, date pickers and menu bars in every viewer, and the plug-ins in the same colours. A disabled password field no longer shows its text.
- **Disabled menu items are readable**, PictView has no light bars, edges or background, and the plug-ins' settings windows are dark with a dark tab strip.
- **Opening File Comparator's Colors settings in Dark no longer crashes the program.**

**Other**

- **The first start no longer stops at a language window** when Windows uses a language Tandem Commander does not ship: the program starts in another variant of the same language when one is installed (German for German (Austria)), otherwise in English, and the language can be changed in the configuration as before.
- **A panel filter longer than 259 bytes can be switched off, kept or changed**, survives a restart and is shown whole in the directory line.
- **The Code Viewer and Markdown Viewer stay open when a WebView2 helper process ends** (the GPU process after a driver reset, a crashed page); the engine restarts it or the page is reloaded.
- **Enter below a very deep Registry Editor key no longer overwrites the plug-in's memory.**
- **Nero audio track titles** are listed with safe names and the right accented letters.

---

Install over the previous version — settings are preserved · Free software under the GNU GPL v2 or later · <https://tandemcommander.org> · full detail in `CHANGELOG.md`
