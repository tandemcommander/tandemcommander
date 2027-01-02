# Changelog

All notable changes to Tandem Commander are recorded here, newest first.

Tandem Commander is derived from Open Salamander, which was open-sourced under
GPLv2 in 2023; this file starts at the first Tandem Commander release and does
not restate Open Salamander's own history. Versions follow Semantic
Versioning `MAJOR.MINOR.PATCH` (the rule: `backlog/RELEASE.md`, *Version
numbering*): a release with new features raises MINOR, a fixes-only release
raises PATCH. Each release also carries an internal build number shared by the
application and every plugin. Versions up to 0.1.10 raised only the third number.

## [Unreleased]

- **Copying on disks: the computer does not fall asleep by itself while an operation works** (feature 579). With the usual power settings a long copy that nobody touched was interrupted by the automatic sleep, and a copy to a
  network drive could end with an error. Copying, moving, deleting, and changing attributes or the coding of files now keep the computer awake, as an SFTP transfer does.
  - The screen still turns off, and your own sleep, a closed lid or a shutdown is not prevented.
  - It ends with the operation, and while it is paused, waits for other operations, or a question waits for your answer.
  - A notebook on battery can fall asleep all the same: newer ones (*Modern Standby*) end such a request some minutes after the screen has gone off. Packing, unpacking and FTP do not keep the computer awake.
- **SFTP: one answer for all existing files** (feature 578). Copying or moving over older files asked about every single one. The question now offers *Yes*, *All*, *Skip*, *Skip All* and *Cancel*, in both
  directions, and shows the size and date of both files, like the one of ordinary copying.
  - *All* holds for the rest of the operation, in all its folders; a partly downloaded file is then overwritten whole. The next copy asks again. *Skip* is the default button.
  - *All* does not answer anything else: a file on the server that its owner made read-only is asked about once more, and two files that would land on one, lost data streams and errors are told as before.
  - *Cancel* now stops the transfer, as in the other messages. It used to skip the remaining existing files; that is *Skip All* now.
- **SFTP: the computer does not fall asleep by itself during a transfer** (feature 578). The screen still turns off, and your own sleep, a closed lid or a shutdown is not prevented. It ends with the transfer, and
  while a question waits for your answer. A notebook on battery can fall asleep all the same: newer ones (*Modern Standby*) end such a request some minutes after the screen has gone off.
- **SFTP: a move to a server that does not tell two forms of an accented letter apart no longer loses a file** (feature 578): when two files differ only in that, the second one stays and a message says so.
- **SFTP: a transfer goes on after the computer has slept** (feature 577), when the connection to the server has survived the sleep. Until now it ended with "did not answer in time" as soon as the
  computer woke up, because the time of the sleep counted as silence of the server. A connection that is really gone still ends after the *Operation timeout*.
  - When another program puts its own file in the place of a downloaded one at the last moment, that file no longer replaces your older one, and a move no longer removes the file on the server.
    A message tells it. Some network drives do not tell one file from another; there only the size is compared, as before.
- **SFTP: a slow but working connection is not given up, and a few rare ways to lose a file are closed** (feature 576):
  - With a short *Operation timeout*, an upload right after a quick download, or one long answer of the server, could end with "did not answer in time" although the data were moving all the time.
    What the server has taken counts at once now, and so does the part of an answer that has come. A server that sends or takes practically nothing is still given up.
  - *Delete* and the changes of permissions and owner look at a folder once more after they have read it, so a link that takes its place at that moment is not followed.
  - A move to the server compares the local file itself before it removes it, not only its size and date.
  - *Resume* compares the end of your local part with the very file it then reads from, so it cannot join two files when the one on the server is exchanged at that moment.
  - If a partial download cannot be safely recognised as the program's own file, it stays, and a message says where.
  - Still possible: on a server somebody else changes at the same moment, a folder *above* the one you work with can be exchanged for a link; SFTP offers no protection against it.
- **SFTP: many defects that could damage or lose a file, or stop the program, are repaired** (feature 575), found by an audit of the whole plugin and its libraries:
  - *Resume* is offered only when your local file really is the beginning of the file on the server. It joined two different versions of a file before. The question says what *Yes*, *No* and *Cancel*
    do, and the default is *Cancel*.
  - A move never removes the only copy any more: when two files or folders would land on one (a link on the server, names that differ only in upper and lower case), when the file was changed
    meanwhile, or when it has additional data streams the server cannot keep (you are asked then).
  - The old file stays when its replacement fails: on a server that refuses to replace it, behind a symbolic link, and in folders with a very long path.
  - *Delete* and the changes of permissions and owner no longer follow a link that has taken the place of a folder since the panel was read.
  - Copied and moved files keep their date, in both directions. The dates of folders are not kept.
  - *View* (F3) shows the present content of a file, not that of the first view.
  - *Cancel* in an error message ends the whole transfer. Until now eight files that could not be read meant eight messages.
  - A target folder that does not exist is offered to be created, and a relative name is refused instead of meaning some folder of the program.
  - A password that has expired on the server is reported as such. A server that sends a listing or a file without an end no longer fills the memory or the disk.
  - A damaged or dishonest server can no longer reach files outside the chosen folder by names with a slash, and names cannot pretend another type by invisible characters.
  - The setting *Keep-alive stop after* is gone from the configuration: it never did anything.
- **Copying and moving over SFTP shows how far it is** (feature 574): one window from the first file to the last, in both directions, with the name of the file, a bar and the percent of the file and
  of the whole, the speed, the time left, and "File 3 of 20". Until now only a small window with the file name appeared, again for every file, and nothing said how long it would take.
  - The numbers are what has really arrived, or what the server has confirmed. A resumed file starts where it was left, and the time you need to answer a question is not counted as speed.
  - *Cancel*, Esc and the close button stop the transfer within about a second, also when the server has stopped answering. The window can be moved meanwhile.
  - A transfer that is done within half a second shows no window. Before the first file the folders are read, so that the whole is known.
  - Deleting, changing attributes and viewing a file keep their small window.
- **SFTP protects what you transfer against being recorded now and decrypted later by a quantum computer** (feature 573): with a server that offers it (OpenSSH 9.9 and newer), the plugin agrees on
  the post-quantum key exchange ML-KEM (`mlkem768x25519-sha256`), combined with the Curve25519 exchange used until now. Nothing has to be set; the *SFTP Logs* window shows what was agreed. It protects
  the content of the connection. The login itself and the check of the server's identity use the same signatures as before. With servers that do not offer it nothing changes.
  - *Cancel* works at once: the program is free again within about a second while connecting, listing and transferring, also when the server has stopped answering. The panel stays in its folder.
  - A server that stops answering costs one time-out (*Operation timeout* in the plugin's configuration), not several in a row.
  - A cancelled upload does not open the *Copy* dialog again.
  - When a server ends a file before its full size, the download is reported as incomplete and your older local copy stays. It was replaced without a word.
  - Uploads to distant servers are several times faster (with 60 ms there and back 23 MB/s instead of 4 MB/s).
  - The plugin is built on the library libssh instead of libssh2. Servers you already trust are not asked about again.
- **SFTP connects to servers that allow only modern algorithms, and takes Ed25519 keys** (feature 572): a server with an Ed25519 host key only, or one that allows only the Curve25519 key exchange or
  the AES-GCM ciphers, was refused, and an Ed25519 key could not be used for login. All of that works now. Key files in the PKCS#8 form (`BEGIN PRIVATE KEY`, `BEGIN ENCRYPTED PRIVATE KEY`) and ECDSA
  keys in the older PEM form work too, with and without a passphrase. Servers you already trust are not asked about again. The plugin contains the OpenSSL library for it; no new file is installed.
  - An RSA key never signs with the insecure SHA-1 any more. Current servers are not affected. A very old server that accepts nothing else refuses the key, and the message says so: use an Ed25519 or
    ECDSA key there, or have the server updated.
  - Still not supported: PuTTY `.ppk` files (export them in PuTTYgen as an OpenSSH key), keys on a security key (`sk-...`), and DSA keys.
- **The installer and the portable edition are under the GNU GPL version 3 or later** (feature 571): until now it was version 2 or later. Nothing changes for using the program: it stays free, at
  home and at work, and you need not accept or do anything. Who passes the program on, or distributes a changed version of it, follows version 3 from now on. The reason is that parts under the
  Apache License 2.0 (some grammars of the Code Viewer now, a newer encryption library for SFTP later) go together with version 3, not with version 2. *About*, `LICENSE.txt` and the notices in the
  `doc` folder say so. The source files of the project stay under version 2 or later, and versions up to 0.8.0 keep the licence they were published under.

## [0.8.0] — 2026-12-29

**Build 202.** Feature release. Undelete no longer damages a file after Retry,
and files unpacked from a downloaded archive keep the mark that makes Windows
and Office treat them with care. A server that stops answering no longer
blocks the program for minutes; you can cancel, except where a plug-in such as
ZIP or 7z unpacks. Files on a phone open and show previews, and a large folder
there no longer freezes the program. SFTP connects to servers that allow only
encrypt-then-MAC algorithms. The whole program uses the font Segoe UI and
follows the text size of Windows up to 150 %. A foreign library lying beside
the program is no longer loaded with it. Commands of external archivers that
use short DOS names are converted to long ones; check yours once.

- **A smaller program icon in *About Tandem Commander* and on the splash screen**: it took a third of the window. It is about a third of its former size in *About* now and
  half of it on the splash screen, and both windows are lower by the empty space it needed.
- **One modern font, Segoe UI, in the whole program** (feature 570): dialogs, the Configuration window, messages and texts drawn by plugins were in Tahoma, a font of Windows XP. Now they are in
  Segoe UI like the rest of Windows, in all languages, also in the self-extracting archives of ZIP and 7-Zip. The dialogs are a little larger. Fixed-width fonts and fonts you have chosen stay.
- **The program follows the text size of Windows** (feature 570): *Settings > Accessibility > Text size* changed only menus and panels, dialogs stayed small. It changes the whole program now, up
  to 150 %; a larger setting counts as 150 %, also in menus and panels. A dialog that would not fit the screen gets a smaller text. A change shows at once in the main window and in a dialog when
  it is opened next; the drive bar no longer jumps behind the toolbar then. Title bars, the small menus and windows that Windows draws itself follow Windows without this limit. Older third-party plugins keep their own font.
- **The Configuration window can be made wider** (feature 569): until now only its height could be changed. Lists, fields and frames take the new width, buttons stay at the right side, and
  the size is remembered. The smallest size is the same as before.
- **Two icons on the page *Confirmations* had a black background in the Dark theme** (feature 569): they stand on the background of the list now.
- **The column *DOS Name (8.3)* is called *Short Name (8.3)*** (feature 567): the word DOS says little today. The column, its place in the settings and what it shows are the same;
  the name is changed in all languages, also in the list of variables for the information line.
- **The Configuration window flashed in the Dark theme** (feature 566): when a page was shown for the first time, the whole window was painted again. Only the page changes now. The same
  is true for the settings of plugins with several pages, such as *FTP* or *File Comparator*.
- **Alt+1 said nothing where the Tree view is not supported** (feature 565): in an archive, on FTP, a phone or in another plugin's panel the panel stayed in the *Detailed* view without a word.
  When you choose *Tree* there (the key, the *Left* / *Right* menu, the *Views* button), a message says that it is available for folders on a disk. When a panel that shows a tree goes to such
  a place, the information line says that the *Detailed* view is shown, until you move to another item. The tree comes back on a disk, as before.
- **A refresh of `HKEY_CURRENT_USER` in the *Registry* plugin was repeated hundreds of times** (feature 565): one refresh of the panel kept the program busy for a few seconds; the other root
  keys were affected too. It is read once now.
- **SFTP could not connect to a server that allows only encrypt-then-MAC algorithms** (feature 564, GitHub issue #46): hardened servers often offer only
  `hmac-sha2-256-etm@openssh.com`, `hmac-sha2-512-etm@openssh.com` and `umac-128-etm@openssh.com`, and the connection ended with *Unable to exchange encryption keys*. The first two are
  supported now. A server that worked before uses the same algorithms as before. When a server and the program have nothing in common, the message says what is missing: the key exchange method, the
  host key type, the cipher or the message authentication code (MAC). Still not supported are `umac` MACs, AES-GCM, and Ed25519 / Curve25519.
- **An SFTP transfer waited for its time-out when the server refused to renew the encryption keys** (feature 564): it ends at once with the reason.
- **The close button of the small "please wait" window did not always stop the work** (feature 563): a click on it could be lost - the window went away, came back, and
  a folder of a phone was read to its end. One click is enough now, wherever the program shows this window with a close button; while a folder of a phone is read the window goes away at once.
- **Next and previous picture for files on a phone** (feature 563): in a viewer opened by *F3* in the panel of a phone, Space and Backspace (also first, last and the selected
  files) go through the files of the folder. Each file is copied from the phone when you ask for it, with a window that can cancel it; then the viewer keeps the picture it shows. It works
  in the built-in viewer, PictView, Code Viewer and Database Viewer. Limits: the commands are not greyed at the first and the last file, and when the panel shows another folder
  the viewer stays with its file, as on a disk.
- **A folder with many photos on a phone froze the program** (feature 562): in the panel of *Portable Devices* the program asked the phone about every file one by one and did nothing else
  meanwhile - 3,000 files of a slow device took minutes, and a phone that stopped answering held the program for good. The whole folder is now asked for at once where the device can do it, the window
  keeps answering and, after a moment, a small window shows how many items were read and has a *Cancel* button. After *Cancel* the panel
  stays in the folder where it was; when the phone is locked or unplugged, a message says so and the panel shows the nearest folder that can still be read. A part of a folder is never shown as the whole.
- **Files on a phone can be opened** (feature 562): *F3* shows a file in the viewer set for its type; *Enter* and a double-click open it in the program Windows has for it. Both work with a
  temporary copy, opened by *Enter* as read-only: changes are never written back to the phone.
- **Previews of the pictures on a phone** (feature 562): the *Thumbnails* view shows them. The program takes only the small previews the device has ready, it never reads a whole picture
  to make one; a file without a preview keeps the icon of its type. The panel can be used while they are read, and leaving the folder ends it.
- **Two folders on a phone that differ only by an accented letter** (feature 562), such as `Ê` and `Ú`, could be taken for the same one when a path was typed: the panel stayed where it was. They are told apart now.
- **For authors of plugins** (feature 562): interface 114 lets the file system of a plugin give the panel its own thumbnails (`CanHaveThumbnail`, `LoadThumbnail`).
- **Commands of external programs no longer offer short DOS names** (feature 561): the variables with short (8.3) names were unreliable - Windows does not make such
  names on every disk, and there a file with a space in its name made the started program fail. *External archivers* (Options > Configuration > Archivers): the four variables
  `ArchiveDOSFullName`, `ArchiveDOSFileName`, `ListDOSFullName` and `TargetDOSPath` are gone; a command of yours that uses one is changed at the first start to the variable
  with the long name, in quotation marks (`$(ArchiveDOSFullName)` -> `"$(ArchiveFullName)"`); the rest stays, only quotation marks beside the variable are placed so that the program gets the
  same arguments as before. It now works also on a disk without short names. Look at your command once if it goes through something
  that reads quotation marks by rules of its own: `powershell -Command`, `bash -c`, a second `cmd /c "..."` inside the command, `for /f` (add `usebackq`), a batch file with its own marks around `%1`; `hh.exe -decompile` takes
  no marks at all, delete them there, and `extrac32` takes no `\` behind the target in marks. *User menu, viewers,
  editors, Make File List*, and the editor of Batch Rename and Registry Editor: the DOS variables are no longer in the menus, your commands with them stay as they are and keep working.
- **Packing with *Support long names* switched off was refused in nearly every folder** (feature 561): for an external packer with this option off the
  program counted the folder twice and allowed 80 characters for a file and 128 for the command, the limits of DOS programs. These limits are gone, the list of files gives
  names relative to the folder again. For an unpacker the option decided only about that limit, so it changes nothing any more.
- **A foreign library lying beside the program could be started with it** (feature 560): Windows looks for some of its own libraries in the folder of the
  program first, so a file such as `version.dll` left there - for example by a download, when the portable edition is unpacked into a folder with other
  files - ran inside Tandem Commander. Libraries of Windows are now taken from the Windows folder only, plugins and their helpers by their full path; the folder
  of the program, the folder shown in the panel and PATH are not searched any more. For plugins of other authors: a library the plugin needs is found in
  the plugin's own folder; one it asks for by its name alone is no longer found in the folder of the program, in the current folder or in PATH. The old OpenSSL libraries you
  may have added for FTPS stay in `utils`; a runtime library they need belongs there too, or into Windows.
- **Stronger protection of every program file** (feature 560): all shipped programs and libraries now use the shadow stack of newer processors (CET) and
  the compiler's protection against Spectre (one function of the ZIP decoder does without it, for its speed), and the helper of the File Comparator and `utils\sqlite.dll` got the protections they lacked. Damaged SVG icons can no
  longer write past two small buffers. The build refuses a file whose header lacks a protection, and a project that switches one off.
- **A damaged `.tar.gz` could close the program** (feature 560): a compressed file (`.tar.gz`, `.tgz`, `.gz`) made for the purpose, or damaged in one place, ended Tandem Commander
  at once when it was opened. It is now refused with the message that the archive is corrupted, as other programs do.
- **The list of third-party parts is part of every release** (feature 560): `tandemcommander-<version>-sbom.cdx.json` (CycloneDX) names every part, its version, licence and
  our changes. A weekly check compares them with the public databases of known vulnerabilities.
- **The program hung when a server stopped answering** (feature 559): unpacking to a network folder, copying there or reading a panel again
  (in the Tree view too) could block the whole window for minutes. The window now answers, says which path it waits for and has a *Cancel* button; after *Cancel* the program can be used
  within a few seconds, and can be closed. What was begun is cleaned up when the server is back: the temporary folder goes (a file the unpacker was just writing can stay), no file is lost. When the
  server answers in time, the operation goes on as if nothing had happened. Limits: the window of a copy that already runs stays until the server or
  Windows ends the call, but the main window can be used meanwhile; while a panel reads a folder, the main window
  waits as before, but Esc or the *Close* button of the window "Reading directory" always ends it; archives unpacked by a plug-in (ZIP, 7z, ...), packing to a server and deleting there
  wait as before.
- **Undelete damaged a file after *Retry*** (feature 559): when writing the restored file failed (a full disk, for example) and you pressed *Retry*, the
  beginning of the file was overwritten with zeros and nothing was said. The file is now continued where it stopped; when that is not possible, the
  error is shown again. *Restore Encrypted Files* no longer leaves an incomplete file behind after an error.
- **A document saved while a cancelled unpack was cleaned up is never deleted** (feature 559): after *Cancel* the program removes only the files the
  unpacker made and nobody has changed since, and of the new folders only those it made itself and that are empty. In doubt a file or folder stays.
- **Files unpacked from a downloaded archive passed as files of this computer** (feature 554): Windows marks a file that
  came from the Internet (the *Mark of the Web*), but files unpacked from such an archive lost the mark, so Office opened
  them without Protected View and with macros allowed, and SmartScreen did not check programs. Every file unpacked from a
  marked archive - ZIP, 7z, RAR, TAR and compressed TAR, GZ, CAB, ISO, and archives handled by an external program - now
  gets the same mark, addresses included; so does a file you view, open or edit inside an archive, and what you unpack from
  an archive inside an archive. Content, attributes and times stay as they were. The Windows setting *Do not preserve zone
  information in file attachments* is honoured. An unpacker you added in the settings whose command does not name
  `$(TargetPath)` runs as in 0.7.0, straight in the target folder, and what it wrote gets the mark when it ends; as in
  0.7.0, the program does not ask before such an unpacker replaces your files - add `$(TargetPath)` to its command to be asked
  (features 554 and 555). While the files of an external unpacker get the mark, the window answers, says what is going on and has a
  *Cancel* button, also when a server stops answering; when files stay without the mark, one message says so, with their number and the reason, or, after
  *Cancel*, with the number of those marked so far. The window answers at once after *Cancel* also while the unpacker still ends and its temporary folder
  on a server is removed (features 557 and 558). Limits: only files in the target folder and its sub-folders get the mark - what an added unpacker
  writes to another place (beside the archive, to a folder its command names, through a link in the target folder) does not; a disk that cannot
  hold marks (FAT, exFAT) gets none; FTP and SFTP downloads and Git checkouts are not marked, nor is a self-extracting program you create from a
  marked ZIP; a file of another user that refuses the mark is passed over; a file another program saves into the target folder while an added unpacker
  runs gets the mark too (the wait window says so); unpacking takes less than 1 ms longer per file, 2 to 5 ms on a network folder.
- **"Moving directory ... Access is denied" while unpacking to a server** (feature 558): with an external unpacker a folder was now and then refused
  because Windows still kept it open for a few hundredths of a second, and the program waited for *Retry*. It tries again by itself now, for half a second.
- **Current 7-Zip engine** (feature 553): 7z and RAR archives were read by 7-Zip 26.03 (2026-09-03), and its author
  has released security fixes three times since. The program now carries 7-Zip 26.06, whose reading of RAR archives
  with text compression is safer when the archive cannot be read to the end. Everything works as before, and archives
  made by either version open in the other.
- **Light title bars in the Dark theme** (feature 552): the small wait window ("Reading directory tree, press ESC to cancel..."), shown before a copy
  and by many other operations, had a light title bar over its dark content. It is dark now, from the first moment. So are the progress window of a
  scan in PictView, the frame of the window shown while an external archiver runs, and the main window after a start that imports settings with the
  Dark theme. Windows open while you switch the theme follow it, settings windows with tabs included. Limits: the content of an open Git Client form
  and the *Colors* page of the File Comparator options keep the old colours until they are opened again.
- **A gap between the path and its button in translated windows** (a defect of 0.7.0, feature 549): where a window
  got wider for a translated text, the button moved to the right side but the field before it kept its width - in
  *Copy* and *Move* (F5, F6) the button that chooses a folder stood far from the path in every language except English
  and Chinese. The field now takes the whole room, in all windows and languages where this happened: also in *Edit New File*,
  *Plugins Manager*, *Find*, *Choose Files to Compare* and in windows of the FTP Client, Registry Editor, Renamer,
  File Comparator, PictView, UnCAB, Undelete and ZIP.

## [0.7.0] — 2026-12-25

**Build 201.** Feature release. Deleting to the Recycle Bin no longer destroys
files with very long paths without asking, and with a name ending with a dot
or a space the program no longer deletes, copies or opens another file.
Simplified Chinese, Russian and Ukrainian are back, and the program stays
sharp on monitors with different scaling. Folders deeper than 259 characters
work in archives, on SFTP and FTP servers and in the Registry Editor. The
viewer shows UTF-16 text. SFTP accepts one-time codes, and a hostile server
can no longer crash the program. Saved FTP and SFTP passwords are encrypted by
Windows, except in the portable edition; 0.6.1 and older cannot read them
afterwards. Files > Email uses the default mail app, also the new Outlook.
Windows that some plug-ins open on their own may still be blurry on a second
monitor.

- **The language list named the languages in the language of Windows** (feature 551): on a Czech Windows the
  window *Select Language* showed "Němčina (Německo)" also in an English program. Every language is now written
  in itself - "Čeština (Česko)", "Deutsch (Deutschland)", "Русский (Россия)", "中文(中国)" - in the list, on the
  *Language* page of the configuration and in the list for a plug-in that lacks the program's language.
  *Refresh* with more language files no longer brings a horizontal scroll bar.
- **The Dark theme is calmer to read** (feature 550): in the panels names are a softer white and the other
  columns, the column header and the information line step back, so the eye finds the names first; the frame of
  the cursor and the red of selected items are softer, and icons are shown with a little less colour. The
  corners of buttons no longer shine, and the windows of the FTP client shown while it connects and reads a
  folder are dark, too, as are a few tooltips and windows of File Comparator, PictView, Disk Map and ZIP. The
  Default theme, High Contrast, your own colours and highlighting stay as they were.
- **All `.ico` files showed the same icon** (feature 550): when icon files are opened by a Store app, such as
  Photos of Windows 11, every one of them showed the icon of the first. Each shows its own now.
- **Simplified Chinese, Russian and Ukrainian are back** (feature 549): the program, its 21 plug-ins and the
  installer are complete in these languages, 11 besides English in all. Numbers take the right form of a word in
  Russian and Ukrainian, Chinese menus have their access keys in the usual form.
- **Texts are no longer cut in translated windows** (feature 549): in Czech, German, French, Dutch, Hungarian,
  Romanian, Slovak and Spanish 94 to 296 texts of dialogs, among them the values of drop-down lists, did not fit
  their place. All windows were measured and laid out again. Romanian has its diacritics. Every text of the
  eleven languages was read against the English and about 7,700 were corrected, among them questions and hints
  that said the opposite.
- **Help buttons that led nowhere are gone** (feature 548): many dialogs of the program and its plug-ins had a
  Help button, the viewers had Help commands and F1 was meant to open the manual - but no manual is shipped and
  all of it ended in *Unable to find help file*. These buttons, commands and links are no longer shown and F1
  opens nothing. *About*, the check for a new version and the hints of the dialogs stay. A plug-in of another
  author that installs its own help file can still open it.
- **Change Directory offered an option that did nothing** (feature 547): on a disk and in an archive the dialog
  (Shift+F7) showed the check box *Send path directly to plugin* greyed out. Now it is shown only in a panel
  with a plug-in's file system (Registry Editor, FTP, ...), where it works as before; elsewhere the dialog is
  smaller. Also, when a plug-in gives up its path and the panel falls back to a disk, a tick made before no
  longer makes the program refuse a disk path.
- **Letters missing in the program's texts when Windows uses another code page than the program's language**
  (feature 546): with Czech texts on a Windows set to Western European (code page 1252) the program showed
  `Zmenit atributy` or `?` instead of the right letters - in messages, menus, dialog titles, lists and in the
  plug-ins. Now every text of the program and of the plug-ins it ships with keeps all its letters on any
  Windows, also when it is joined with a file name. Under the usual code page, names with letters of other
  languages in an archive's panel title, in the overwrite question and in an FTP download are shown right as
  well. Limit: a plug-in made for an older version still gets its texts in the code page, as before.
- **PictView, the Git Client and other plug-ins: another file deleted, copied or opened when a name ends with a
  dot or a space** (feature 545): with `dir.\photo.png` beside `dir\photo.png`, PictView's *Delete* and *Copy
  To* took the other picture, and *Discard* in the Git Client deleted `twin` instead of `twin.`. Now they act on
  exactly the chosen file; it cannot go to the Recycle Bin, so the program asks before it deletes it. A Git
  command that would read, overwrite or remove the other file is refused with a message, because Git cannot be
  given such a name. The same is corrected in Renamer (commands), Disk Map (opening), Registry Editor (export),
  Checksum, File Comparator, SFTP, ZIP and Undelete. *Stash* with *Include untracked files* now also takes the
  files out of the working tree; before, they stayed and a later *Pop* failed. Limit: Git commands stay refused
  in such a repository until the file beside is renamed or Git stops tracking the name.
- **Files → Email could end the program, and with the new Outlook as the default mail app it did not create a
  message** (feature 544). With several selected files the program wrote behind its memory; a long file name was
  enough to end it. The command also ignored the default mail app: it called whichever program was registered
  for the old Windows mail interface, typically classic Outlook with its "create a profile" window. Now the
  message opens in the mail app you chose in Windows (Settings > Apps > Default apps, link type MAILTO) with all
  files attached, also those with accented or other national letters in their names. When no mail app is chosen,
  the app cannot take files (a web browser), a file cannot be read or the app reports an error, the program
  tells you what happened and what to do. An app without the old interface, such as the new Outlook, gets the
  files in a temporary message file, which the program deletes after an hour; the files can then have at most
  150 MB together. Nothing is sent until you send the message in the mail app.
- **Files whose name ends with a dot or a space: the wrong file in Windows actions, no copy and no delete**
  (feature 542): Properties or the context menu of `twin.` worked with the file `twin` beside it, dragging it
  did nothing, moving it to an SFTP server sent and deleted `twin`, and copying, moving or permanently deleting
  it ended with an error. Now dragging, copying, moving, uploading and deleting work with exactly the selected
  file, and a command that Windows or another program would run on another file (Properties, opening, e-mail,
  external archivers, Command Shell) is refused with a message. Items the Recycle Bin cannot take are really
  deleted after you agree to delete them permanently, and a folder with such names inside is offered the same
  way. Limit: Explorer and other programs may not accept such a file when it is dropped or pasted.
- **SFTP: with a keepalive interval shorter than the operation time-out, slow operations failed and dead ones
  never ended** (feature 541): an operation the server answered later than the keepalive interval ended with a
  time-out, and an upload to a server that had stopped reading could wait without end and use a whole processor
  core. Now only the operation time-out ends an operation, and it always does. A transfer that is slow but moves
  data goes on. Limit: a server that keeps sending data in very small pieces is not timed out.
- **Closing a window while its menu was open crashed the program** (feature 540): with a menu of Database
  Viewer, PictView, Batch Rename or Find open, closing the window from outside (the program's exit, the taskbar,
  Task Manager) ended in a crash report or left a hanging part of the program behind, and the main window
  ignored the request. Now the menu closes first and the window after it. Limit: a dialog or message box of a
  viewer that is open at that moment is not covered.
- **Moving a folder over a folder of the same name lost the data streams of the folder itself** (feature 539):
  some programs keep data in alternate streams of a folder. When such a folder was moved or copied to a place
  where a folder of that name existed, the streams were left out without a word and a move then deleted them
  with the source. They now get into the existing folder. If it has a stream of the same name with other data,
  the usual overwrite question comes; *Skip* keeps both, each on its side. On a disk that cannot hold streams
  (FAT32) the "streams will be lost" question comes, and *Skip* or *Cancel* leaves the source as it was.
- **A hostile or broken SFTP server could crash the program or make it read foreign memory** (feature 538):
  packets, link targets, file handles and keys with false lengths are now refused. The fixes libssh2 made since
  its last release are included. Transfers over a connection whose keys are renewed no longer leak memory, can
  change the cipher, and no longer stop when the server sends a keepalive or a message at an unlucky moment. A
  lost end of a file listing or a closed channel is reported at once instead of after the time-out. Remaining
  limit: cancelling an upload in the middle of a request can still end the connection.
- **PictView could hang or end the program on unusual pictures** (feature 537): a file claiming an extremely
  wide picture no longer hangs the viewer, and turning a very flat picture with different horizontal and
  vertical resolutions no longer ends the program. The memory for a picture is computed exactly and refused when
  it does not fit; Image Information shows the true size of pictures over 2 GB. Pictures over 2 GB in memory
  still cannot be shown.
- **The program was blurry on a monitor with another display scaling** (feature 536): moving Tandem Commander to
  a monitor with another scaling, changing the scaling in Settings or reconnecting a Remote Desktop session from
  another computer made Windows stretch the whole window. The main window, dialogs, Find and the internal viewer
  now redraw themselves sharp for the new scaling. Windows some plug-ins open on their own (File Comparator,
  PictView and others) keep the right size but may still be blurry there.
- **A download could not be checked against a published hash** (feature 535): the text of every GitHub release
  now lists the SHA-256 of the installer and of the portable ZIP. `Get-FileHash <file>` in PowerShell shows the
  one of your file.
- **Managed computers were offered updates their users cannot install** (feature 534): an installation for all
  users now only tells a user who is not an administrator about a new version; so does every installation on a
  Remote Desktop Session Host or Windows Enterprise multi-session. Nothing is downloaded there and the window
  links the release notes. Other installations update as before.
- **An older installer replaced a newer version without a word** (feature 534): it now refuses, also in a silent
  run (exit code 1). To go back to an older version, uninstall first. Installers up to 0.6.1 do not have this
  check.
- **There was no security policy and no private way to report a vulnerability** (feature 533): `SECURITY.md` now
  says which versions get security fixes (the latest MINOR version, and for serious defects the previous one for
  30 days), how to report a vulnerability privately on GitHub, and where advisories are published. No response
  times are guaranteed.
- **Bundled libraries were years old** (feature 532): zlib is now 1.4 (was 1.2.11), SQLite 3.55.0 (was 3.28.0),
  and the SFTP plug-in identifies libssh2 as the release 1.11.1 instead of a development version, so security
  scanners recognise it. No known fault of the old versions was reachable in the program. libssh2's fixes made
  after 1.11.1 are included as well (feature 538).
- **SFTP servers that ask for a one-time code refused the login, and saved passwords were weakly protected**
  (feature 531): the SFTP plug-in answered every question of the server with the saved password. It now shows
  you each question that is not the password prompt, such as a one-time code, and saves nothing you type there;
  a key or a password followed by a second step works too. Saved FTP, FTP proxy and SFTP passwords are now
  encrypted by Windows for your account, and with a Master Password by AES-256 with a much stronger key
  derivation. Passwords saved before still work and are converted when the configuration is next saved. Limits:
  once converted, saved passwords cannot be read by 0.6.1 or older; without a Master Password they cannot be
  read under another Windows account or on another computer; the portable edition without a Master Password
  still only scrambles them.
- **The internal viewer showed UTF-16 text as garbage, and Find Files and the Database Viewer missed text in
  other languages** (feature 530): the viewer now shows UTF-16 files (little and big endian) as text, by itself
  or by *Convert*, and finds, selects, copies and wraps whole letters in them and in UTF-8 files. Find Files
  finds a text in UTF-8, UTF-16 and code page files and ignores letter case in all languages, not only in
  English. The Database Viewer finds any letters in Unicode tables. A search by a regular expression in a file
  over 40 MB with a very long line no longer runs for ever. Limits: a letter written with a separate accent is
  not found as the single letter in the viewer and Find Files; a regular expression is not compared with UTF-16
  text inside a binary file.
- **FTP transfers into or out of a local folder deeper than 259 characters failed, and Batch Rename refused long
  names** (feature 529): downloads and uploads stopped with "too long path" or were left in the queue, sooner
  with names in Czech, Chinese and other scripts; Batch Rename showed "Expanded string is too large", could not
  read deep subfolders and did not open in a deep folder. Both now work up to Windows' own limits - 255
  characters for a name, about 32,700 for a path - and never shorten a name; Batch Rename walks folders of any
  depth and reads a long manual-mode line as one line. Limits: View (F3) of an FTP file with a very long name is
  still refused by the program's disk cache.
- **Folders deeper than 259 bytes in archives, on SFTP and FTP servers and in the Registry Editor could not be
  used** (feature 528): they were left out of the panel, refused, or showed an error box at every step, sooner
  with names in Czech, Chinese and other scripts. They now open, copy, delete and rename like any other, up to
  32,767 characters as in Windows (Registry Editor 512). The Registry Editor no longer deletes or renames
  another key than the selected one when the name does not fit, and 7-Zip keeps the old archive until the new
  one is in place. Plug-ins built for older versions work as before (plug-in interface 113). Limits: CAB keeps
  255 bytes (its format), an SFTP request about 32,000 bytes of paths.
- **Plug-ins showed `?` or broken letters in sizes, times, counts and error texts, and could be given another
  folder than the one picked** (feature 527): the program handed these texts to plug-ins in the system code
  page. The plug-ins now get them whole, in any language. Registry Editor exports into folders with long names
  in any script. Plug-ins built for older versions work as before (plug-in interface 112).
- **Names with letters outside the system code page were garbled in the last few places** (feature 526): the
  question about alternate streams showed `??` for their names and left some out; a command typed in the command
  line failed when the COMSPEC shell is in a folder with such letters; a custom external packer got a wrong name
  in its file list. The names are whole now, and a name an old packer cannot be given is refused with a message.
  A shell forbidden by the "Don't run specified Windows applications" policy could still be started from the
  command line when its path has a space; it no longer can. Limit: a packer with *Need list of files in ANSI
  charset* checked now really gets that code page - one that in fact reads UTF-8 (7-Zip without `-scsWIN`) needs
  `$(ListUnicodeFullName)` or its own switch.
- **Long folders lost the automatic refresh, and Convert and Make File List refused them** (feature 525): a
  panel in a folder over 780 characters did not show new files until Ctrl+R; *Convert* and *Make File List*
  failed in folders Windows opens; the folder last visited on a drive was forgotten when its path had more than
  259 bytes (87 Chinese letters). All of them take a path of any length now. *Make File List* with *Append* no
  longer deletes your file when the list cannot be written (a full disk). Limit: the tree view refuses a folder
  780 bytes or more below its root.
- **Folders whose path has more than 259 bytes - about 87 Chinese or Japanese letters - were "too long" in many
  places although Windows takes them** (feature 524): Compare Directories, `-L/-R/-A/-c` on the command line
  (also handed to a running copy), hot paths, 7-Zip and other external archivers, Pack and Unpack with an
  external archiver (Pack also with the ZIP plug-in), the User Menu, Archive Update > Copy Selected To, the "If
  the path is inaccessible, go to" folder, the folder picker and in-place list edits now count a path as Windows
  does and take what Windows takes at that place. A path that still does not fit is refused, never cut. Limits:
  the target folder of an archive that a plug-in unpacks and the folder picker in some plug-in dialogs still
  take 259 bytes; RAR is held to 259 characters.
- **Copying a name ending with a dot or a space, or a device name, to the clipboard copied nothing or the wrong
  item** (feature 523): Ctrl+C / Ctrl+X of `name.` or `name ` put nothing on the clipboard, and with `twin.`
  beside `twin` the other item - a paste then copied or moved `twin`. Such an item now goes on the clipboard in
  its exact form, so a receiver gets exactly that item or refuses it.
- **Archives made on older systems showed question marks instead of accented letters with "Beta: Use Unicode
  UTF-8"** (feature 523): names in ZIP archives without the UTF-8 flag, TAR archives, cabinets and ISO 9660
  images are now read in the legacy code page of the system's language, as on a system without that setting.
- **The viewer's title of a very long path showed its beginning** (feature 523): it now shows `...` and the end
  of the path, so the file's name is visible.
- **Names with an unpaired surrogate in ISO and TAR images, Renamer's preview and DB Viewer's field length
  showed or stored the wrong text** (feature 522). UnISO now keeps such a name exactly in HFS+ (it became
  U+FFFD) and in Joliet / ISO 9660 / UDF / XDVDFS names and TAR entries (they were re-read in the code page and
  garbled); Renamer's preview shows the name as it is; DB Viewer's *Columns* dialog shows a length of 1000 or
  more with the real thousands separator (it showed `1Â 024` in locales whose separator is a no-break space). A
  long HFS+ volume name is no longer refused: it becomes the part's label when it fits, otherwise the volume is
  a folder as before.
- **Some places named another file or failed for names with accented or Chinese letters, or long paths**
  (feature 520): the drive bar and the Disconnect / Connect dialogs with network drives named outside the system
  code page, Drive Information and free space of such folders, icons of overlay handlers installed under such a
  folder, and `file://` addresses with %-escaped letters (as a browser copies them) or longer than 260
  characters. They now work with the exact name. Limits: older plug-ins that hand code-page text to the
  program's services keep the old behaviour.
- **Names outside the system code page broke five operations** (feature 519). With a Czech, Chinese or other
  name outside the system code page, or a long path:
  - moving a file or folder within one drive with *Copy security* on stopped with "Error Reading or Writing
    Owner or Permissions" - it now moves and keeps owner, group and permissions;
  - *Calculate Occupied Space* said "Unable to get compressed file size" for compressed files on drives without
    short (8.3) names - the size on disk is now counted;
  - *Drive Information* in a mount folder named outside ASCII showed no mount point and no GUID path - both are
    shown now;
  - a network share named outside the code page could not be listed, connected or signed in to when Windows
    first refused it - Windows' sign-in dialog now gets the share's real name;
  - a crash report written by a copy installed in such a folder showed `?` in the program's path and command
    line - both are written exactly.

  Limits: the volume checks still work on paths of at most 259 bytes of UTF-8 (a longer one is not resolved
  through mount points).
- **Deleting to the Recycle Bin could destroy files permanently without a word** (feature 518). This happened
  when a folder held a path too long for the Recycle Bin. Once one item was destroyed, the short items after it
  in the same delete went too (panel, masks mode and the Find window). Now:
  - nothing the Recycle Bin cannot take is destroyed without a question. Such items are set aside and named in
    one question: "delete permanently?", default No;
  - a report lists what was not deleted, and why;
  - the delete goes as deep as File Explorer's;
  - path lengths are counted as Windows counts them, so names in Cyrillic, Greek or Chinese are no longer
    refused as "too long" while still within Windows' limit;
  - when Windows' "Display delete confirmation dialog" is on, the program asks its own "move to the Recycle
    Bin?" question.

  Limits: the system's own progress and "file in use" windows still appear.
- **Translated menus showed the same caption on every top menu** (feature 517) - in all eight translations the
  internal viewer, File Comparator, Disk Map, the FTP log and rules menus and the ZIP self-extractor menu named
  every menu after the last one (Czech viewer: seven times "Nápověda"). Each menu has its own caption again.
  Limit: a few restored captions share an Alt letter with a control of the ZIP self-extractor dialog or File
  Comparator's shortcuts; that menu is then reached with F10.
- **Dropping files with long or non-Latin names could crash the program or pick another file** (feature 516): a
  file dragged onto the user menu bar with a long name could overwrite memory, a name with letters outside the
  system code page became question marks, the command line refused or shortened long paths and the viewer opened
  a shortened name. Now the user menu bar, the command line, the viewer and the directory line take the whole
  path - up to Windows' own limit - and the user menu keeps, runs and reloads such a button; a path that does
  not fit the command line is refused with a message instead of being cut, and pasted files whose names cannot
  be read exactly are refused instead of guessed. An older version removes a user menu item whose name or
  command is longer than 259 bytes when it saves its settings.
- **The program crashed when it was closed while the internal viewer asked about a very long line**
  (feature 515): with the question "This file contains line with more than 10000 characters ... hexadecimal mode?" open -
  first seen after F3 on a 32,000-character path - closing the program, or closing the viewer from the taskbar,
  corrupted the program's memory; it ended with an error and the next start said the configuration was
  corrupted. The same happened with the viewer's context menu open. Now the viewer closes only after its
  question, dialog or menu has ended: the question is answered No (the file stays in text mode), a dialog is
  cancelled, a menu closes without a command. A box that only informs (OK alone) waits for you when you close
  the viewer, and is closed for you when the program exits.
- **Disk Map corrupted the program's memory on a folder with millions of files** (feature 514): from about 5.5
  million files the map wrote past an internal table, and the program crashed or stopped responding. The number
  of files is now limited only by the computer's memory. When the memory runs out, Disk Map ends the scan or the
  drawing and says "Not enough memory to show the map..." in its window; Ctrl+R tries again. Maps of ordinary
  folders look exactly as before.

## [0.6.1] — 2026-12-18

**Build 200.** Bug-fix release, mostly for security. A crafted archive, disc
image or deleted file can no longer write files outside the folder you unpack
or restore to, and an unpack that missed part of a disc image keeps the image
instead of deleting it. Crafted ZIP, bzip2, DMG, ISZ, Nero, RPM and dBase
files and photos no longer crash, hang or corrupt the program. A hostile SFTP
server can no longer swap the host key you approved or corrupt memory. Another
user or program can no longer keep Tandem Commander from starting or break a
running copy; a copy of 0.6.0 or older running at the same time is not seen.
The Dark theme is consistent across the program and no longer crashes File
Comparator's settings. The Git Client pushes tags made without a message,
shows Git LFS progress and checks out LFS files. The Registry Editor obeys the
administrator's policy.

- **Opening File Comparator's Colors settings in the Dark theme crashed the program** (feature 513):
  clicking the *Colors* tab of File Comparator's configuration in Dark ended the program with a crash
  report. The page now opens and works in Dark as in Default. In Default nothing changes, except that the
  page repaints a little faster.
- **The Dark theme was inconsistent across the program** (feature 512): checkboxes showed the accent blue
  or a black strip, fields, lists and group boxes had white or almost invisible frames, Code View and MD
  View drew black submenu arrows, and the internal viewer, File Comparator and Disk Map kept white menu
  bars. Dark now follows one palette with one rule per control kind: one dark checkbox glyph (also in lists
  and trees), grey field / list / group-box / push-button lines that brighten on focus, dark spins and date
  pickers, dark menu bars and readable submenu arrows in every viewer, and DB Viewer, Disk Map, Registry
  Editor, Undelete and Renamer in the same colours. A disabled password field no longer shows its text.
  Default is unchanged. Limits: menus Windows owns (system menus, the popups' outer frame in Code View, MD
  View and Git Client) and the text selection inside fields keep the system look.
- **Dark theme: disabled menu items were almost unreadable, and PictView had light bars and a light grey
  background** (feature 511):
  - disabled items in the menus of the program, the panels' context menus and the plug-ins' menus are
    drawn in a clearly readable grey;
  - PictView's window in Dark has no light line under the menu bar and no light edge around the image, the
    area around a picture is near black and the Histogram window is dark;
  - the plug-ins' settings windows (PictView, FTP Client, File Comparator) are dark with a dark tab strip,
    and the hot key field in PictView's Screen Capture dialog shows its keys.

  Menus drawn by Windows itself stay light; the Default theme is unchanged.
- **The Git Client said "Contacting the remote..." during a whole Git LFS download, and Checkout LFS Files
  did nothing** (feature 510): while *Fetch LFS Content* or *Pull LFS Content* downloaded, and while a push
  uploaded LFS files, the progress window, its strip and the taskbar showed only the connecting text with an
  activity bar, although *Details* showed Git LFS's progress. They now show "Downloading Git LFS files" /
  "Uploading Git LFS files" (and the new "Checking out Git LFS files") with the percentage on the bar and
  the counts, amount and rate. *Checkout LFS Files* and the second step of *Pull LFS Content* left the LFS
  files as small pointer files - they now put the files' content into the working tree. Still open: the
  text shown before the first progress line arrives.
- **With "Show Session As Directory" off, unpacking a multi-session disc image could delete it with an
  earlier session's files** (feature 509): when the ISO plug-in lists only the last session (a non-default
  option), an earlier session's HFS+, UDF, APFS or Xbox part is not shown - and Unpack with "Delete archive
  after unpacking" deleted the image with those files in it. Such an image is now kept and the unpack
  reports that not everything was extracted; so is one whose earlier ISO 9660 session cannot be reached
  through the last session. Still open: an earlier ISO 9660 session that the last session's ISO 9660
  folder tree does not include is still taken as included.
- **A Git Client tab could show an empty History until it was reopened** (feature 508): a tab whose first
  read ended while another tab was active - typically a tab restored at the start that the panel's
  repository replaced a moment later, or a tab the user left while it was loading - listed no commits ("0
  commits") until F5. It now loads its history when the user returns to it. The same tab switch no longer
  leaves the previous tab's file count over the changed-files list or its text in the history filter
  fields, and closing a tab in the background no longer resets the active tab (it lost its history filter
  and the commit message being typed). Still open: a history load that fails while its tab is in the
  background is not shown or retried when the user returns (F5 does).
- **The Git Client's Push with tags silently left out a tag created without a message** (feature 507):
  with *Push the branch's annotated tags* checked, a tag made in the New Tag dialog with an empty message
  (a lightweight tag) stayed on your computer while the push said it worked. The option now reads *Also
  push this branch's tags the remote does not have* and pushes every tag in the branch's history that the
  remote lacks, with or without a message; the progress window names the tags it pushed. A tag the remote
  already has for another commit is never overwritten: the push fails and says which tag, the other tags
  and the branch still go. Because of that, a tag you moved locally now makes such a push fail until you
  rename it or delete the remote one, and a tag deleted on the remote but still on your computer is pushed
  back. A branch with thousands of tags is refused with the number (push the tags you need with *Push
  Tag*). The quick-sync push (no dialog) still pushes no tags.
- **Undelete could restore a crafted deleted file or folder outside the target folder** (feature 506): a
  deleted item whose name, as stored on a damaged or crafted NTFS, FAT or exFAT volume, was not a valid
  Windows name (for example `..\..\x` or `x:y`) was written two folders up, into the target's parent or as
  a hidden stream of another file. Such an item is now refused with one message (Skip / Skip all /
  Cancel) and nothing of it is written; every other item is restored as before. Cancel inside a folder
  now ends the whole restore. Still open: such an item cannot be recovered under another name.
- **The ISO plug-in extracted HFS+ files of a multi-track disc image from the wrong track** (feature 505):
  in a mixed-mode CD or a multi-session image (NRG, CloneCD) an HFS+ file was not extracted, or written with
  another session's data, and "Delete archive after unpacking" then deleted the image. Every file is now read
  by the track it was listed from; a file whose track cannot be told is refused and the image kept. A later
  session's HFS+ part is now listed under its "Session NN" folder. Still open: with "Show Session As
  Directory" off, an earlier session's HFS+ part is not listed.
- **Opening the diff of a huge one-line change took several hundred MB of memory in the Git Client** (feature 504).
  - **Before:** opening the diff of a very large change written on few lines (a minified or generated file, a data dump of tens of MB on one line) made the program take about 260 MB more memory for a moment while the Git Client recorded the command in its log; a larger output, or a failed Git command with a huge output, could take several times that.
  - **Now:** the command log and the error message read only the start of a command's output (about 2 MB); the diff shows its too-large notice taking about 63 MB for a moment, as it did before. Limits: a line of more than about 1 MB is left out of the command log; a failed merge or pull with more than about 10,000 conflicts shows hidden (`***`) lines in its message - the progress window still shows them.
- **The Git Client's progress window flickered and the window flashed during an operation** (feature 503).
  - **Before:** while a Pull or Push ran, the progress window's texts and bar flickered, the bar jumped back
    between Git's phases and the texts changed too fast to read; a quick Pull flashed the window and a grey
    veil for half a second, greyed the toolbar before the veil appeared and moved the lists up and down; with
    automatic refresh on, a "Press F5" banner flashed when you came back to the window.
  - **Now:** the window draws without flicker, the bar only moves forward within an activity, phase texts
    stay readable; a quick operation shows its window about a second, ending "finished", the veil fades in
    and out, the strip at the bottom lies over the list without moving it; with automatic refresh the view
    simply updates when you return. Limits: with Git LFS or a rebase the bar starts again once for the next
    activity.
- **A Nero disc image of a disc with index points lost its second session** (feature 502).
  - **Before:** opening or unpacking a disc-at-once `.nrg` image whose first session has index points inside a
    track (classical recordings, test discs, a data track with index marks) showed "Error reading directory
    structure ... Incomplete content of ISO image." - the second session's files were not extracted, and with
    many index points none at all; the image was kept.
  - **Now:** each track is read once, from its index 1 point, so every session is listed and extracted. Images
    without index points open as before. Limits: a damaged index table in an unusual order is still read
    without a warning; tested with crafted images only.
- **Opening a damaged Nero image (`.nrg`) could take gigabytes of memory or freeze the program** (feature
  501). An NRG track table (ETNF) claiming a huge size was allocated whole - 1 GiB claimed in a 47 KB
  file took 1.1 GB, a claim near 4 GiB took 4.2 GB - and a damaged table inside the image built a track
  for every 20 bytes until the window stopped answering. Now such a table is read only when it lies within
  the image and holds no more tracks than a disc can; the image opens or is refused at once with normal
  memory use. When a damaged track table is skipped, "Delete archive after unpacking" keeps the image.
  Well-formed images list as before.
- **Hard-linked files of a Mac disc image were extracted empty** (feature 500).
  - **Before:** a file a Mac stored as a hard link in the HFS+ part of a disc image was listed and extracted as an empty file under each of its names, and its data appeared as an unexplained `iNode<number>` file at the root of `HFS (...)`; with "Delete archive after unpacking" the image was then deleted.
  - **Now:** each name of the file shows its real size and extracts with its data, and the `iNode` files are not listed. A hard link whose data is not in the image is left out and the unpack keeps the image. Limits: hard-linked folders (made only by Time Machine) are not followed - they are left out, the unpack keeps the image, and their contents are under `.HFS+ Private Directory Data_`.
- **An NRG disc image's audio track titles were listed with characters a file name cannot hold, or with wrong letters** (feature 499).
  - **Before:** an audio track of a Nero image (`.nrg`) was listed under its CD-Text title exactly as stored: a title `..\..\X` or `a:b|c` appeared as `01 ..\..\X` / `02 a:b|c` in the panel and in the Copy and Unpack questions, and an accented title (CD-Text's Latin-1) appeared with the letters of the system code page (`naïve` as `naďve` on a Czech system).
  - **Now:** the title is read as Latin-1 (bytes 0x80-0x9F as Windows-1252, so `Don’t` keeps its apostrophe; a title already in UTF-8 is kept) and made safe as every other name of the ISO plug-in: `01 .._.._X`, `02 a_b_c`, `02 naïve_`. Limits: a title written in another code page (e.g. Czech 1250) shows Latin-1 letters; the character set a disc declares (Japanese MS-JIS) is not read; audio tracks still cannot be extracted.
- **A panel filter longer than 259 bytes could not be switched off, kept or changed, and was lost at the next start** (feature 498).
  - **Before:** with a tab's filter longer than 259 bytes (a tab can hold 1000), Change Filter refused every OK with "The path specified is too long." - also with "Do not use filter" - and its field took no more typing; after a restart with such a filter active, the program showed "Error Loading Configuration: More data is available" and the panel came up without the filter. The directory line showed only the first 259 bytes of the filter.
  - **Now:** Change Filter accepts a filter up to 1000 bytes (the panel's capacity) and switches it off, keeps it or stores an edit whole; the filter is restored whole after a restart and shown whole in the directory line. Limits: a filter over 1000 bytes is refused (with letters outside ASCII the limit counts bytes, so fewer letters fit); the message still speaks of a path.
- **A WebView2 helper process that ended - the GPU process after a driver reset, a utility or
  network process - or a crashed page renderer closed the Code Viewer or Markdown Viewer with "the
  web engine is not available"** (feature 497). The viewers now stay open: an ended helper process
  is restarted by the engine, and a crashed or hung page is reloaded (at most twice in a row; a page
  that keeps crashing still reports as before). Only an exit of the engine itself still closes the
  viewer. The pre-started engine that makes the next viewer open at once survives these too.
- **Another program of your session could break, end or freeze Tandem Commander, or crash every new start** (feature 495).
  - **Before:** the shared list of running copies (used by Tasks, "only one instance" and Break) and the memory of the Explorer copy hook could be opened and written by any program of the Windows session, even one at a lower integrity level or started under another account. A wrong item count or a too small shared block crashed the next start or the Tasks dialog, a held lock kept a new copy from opening its window, and a forged paste request froze the main window.
  - **Now:** these objects belong to your account at one integrity level: only you and the system can open them, a lower level can neither read nor write them, and one made by someone else is not used (the copy then runs alone). Counts and sizes are checked before use, and waits on the copy hook end after 5 seconds. The copy hook's objects are made only when the Explorer extension is registered.
  - **Limits:** copies of 0.6.0 and older and this version do not see each other while both run; a copy started as administrator and a normal copy are separate (each its own "only one instance" and Tasks list), and Explorer's copy hook reaches only a normal copy.
- **Enter below a very deep Registry Editor key could crash the program** (feature 494).
  - **Before:** in the Registry Editor, pressing Enter on a subkey while the panel showed a key whose
    full path was longer than 259 characters overwrote the plug-in's memory - the program could crash
    or misbehave later.
  - **Now:** the Registry Editor remembers the scroll position of every level for any key path the
    panel can show, and never writes past its memory. Below such a deep key a few "too long path name"
    messages are still shown on each step (a separate, known limit).
- **A whole Unpack of a crafted or damaged disc image with "Delete archive after unpacking" deleted
  the image although one of its folders was never extracted** (feature 492). When two folders of an
  ISO 9660 image name one directory, or a folder names its own parent folder, the ISO plug-in shows the
  second one empty; the unpack now fails and the image is kept, as for UDF and Xbox images since
  feature 400. The unpack still says nothing about why the image was kept.
- **Undelete no longer writes a deleted file's stream outside the chosen folder** (feature 491) - a
  crafted disk image could name an NTFS stream of a deleted file `\..\..\x`, and viewing (F3) or
  restoring the file wrote that stream's data two folders above the temporary folder or the target
  folder. Now a stream whose name holds `\`, `/` or `:` is reported with Skip / Skip all / Cancel and
  never written; the file's own data and its other streams are restored. Limit: a crafted name of the
  deleted file itself is still to be fixed (backlog).
- **Unpacking a crafted or truncated old ZIP crashed the program or wrote its memory into the file** (feature 490).
  - **Before:** when the data of an Implode member (PKZIP 1.x, method 6) ended before its declared size, the ZIP plug-in read the program's memory behind its input buffer until it had produced that size: Unpack and Copy ended the program with a crash, and until then other memory of the program went into the extracted file. A damaged Implode tree description made the member disappear without a message.
  - **Now:** the plug-in stops at the end of the member's data and shows the usual *Error in compressed data* box (Skip / Skip all / Cancel); the partial file is deleted and the other members are extracted. Valid imploded members extract byte for byte as before. Limits: tested with streams of a test encoder confirmed by 7-Zip; a real PKZIP archive is a release check.
- **Undelete no longer crashes or hangs on a damaged or crafted disk image** (feature 489) - the
  NTFS, FAT and exFAT parsers trusted the boot sector, MFT records, attributes, data runs,
  compressed units, FAT chains and exFAT directory entries; 12 of 32 crafted images crashed or
  ended the program and 7 hung it. Now a boot sector outside its rules is refused with the
  existing "Unrecognized volume type" message, a damaged first MFT record with "first record is
  damaged", any other damaged record or entry is skipped and the rest is listed and restored;
  looping chains end, and a listing reads at most eight times the image's clusters of
  directories. Limits: on FAT, and in very deep exFAT trees of renamed folders, a deleted folder
  reached along many renamed paths can be listed empty at one of them (the file stays in
  `{All Deleted Files}`).
- **Viewing (F3) a crafted `.rpm` package could crash or hang the program or show bytes of its memory,
  and opening a crafted `.cpio` or `.rpm` archive could crash it** (feature 488).
  - **Before:** the RPM viewer trusted the sizes and offsets of the package header: a damaged header
    crashed the program, made it stop responding, or put unrelated program memory into the view; a cpio
    member stored with an empty name crashed the program when the archive was opened.
  - **Now:** a header larger than the package or than rpm itself allows is reported as damaged
    ("Corrupted file header record."), an entry whose data lies outside its header is shown as damaged,
    and an archive member with an empty name is refused. The package summary is shown as text. A `.Z`
    file declaring fewer than 9 bits per code is refused.
  - **Limits:** the viewer of a very large well-formed header still writes a large temporary listing.
- **An SFTP host key you approved was not the only key the connection accepted** (feature 487).
  - **Before:** after you checked an unknown or changed server key and chose *Trust and Store* or *Connect Once*, the plug-in opened a new connection to log in and accepted whatever key that connection presented. An attacker between you and the server could show the real key first and then its own, and receive your password or key login.
  - **Now:** only exactly the key you approved (for that server and port) is accepted during the rest of the connect. Any other key brings the warning "HOST KEY HAS CHANGED" back, with the key you approved shown as the previous one, and nothing is sent until you decide. Limits: after *Connect Once* the warning calls the approved key "Stored fingerprint" although it was not stored.
- **The Registry Editor's Export deleted an existing file before the new export succeeded** (feature 486).
  - **Before:** exporting a registry key into a `.reg` file that already existed and answering *Yes*
    deleted the file first; when the export then failed (the key was deleted meanwhile, the folder
    did not allow creating files, a key name with a quotation mark, or the whole registry for an
    administrator - "Unable to start regedit.exe"), no file was left at all.
  - **Now:** the export is written into a temporary file in the same folder (`tcr`, four characters,
    `.tmp`) and replaces the existing file only when it is complete; a failed export leaves the file
    as it was and says so. Key names with quotation marks export correctly, a path typed with `/`
    works, and the whole registry can be exported without administrator rights (keys you cannot read
    are left out).
- **A crafted photo could crash the program from PictView's Exif window**
  (feature 485). PictView read Exif data with a 2010 copy of libexif (0.6.20) that lacked every
  security fix since 2012: an Exif block with too many values, an unterminated Windows title or a
  Nikon lens record with zero denominators overflowed a buffer or divided by zero inside the
  program. PictView now uses libexif 0.6.26 (2026). Highlighted Exif entries stay highlighted.
  A few entries read differently: Gamma in the main image's block is no longer listed, Canon
  entries stored with an invalid format are skipped, and some titles and values follow the new
  library (F-Number, Exif version 2.32).
- **Opening a crafted ISZ image ended the program** (feature 484).
  - **Before:** an `.isz` file (or any file starting with `IsZ!`) whose header claimed a sector size of 0, a
    pointer table larger than 4 GiB, or a chunk-pointer width of 0 or more than 4 ended Tandem Commander with an
    error report or read memory outside the image's tables when it was opened in the ISO plug-in; other
    impossible headers opened and failed later with series of error boxes.
  - **Now:** such a header is refused when the image is opened with "This file does not appear to be a
    compressed ISZ image or is incomplete. It does not contain a valid ISZ header."; the image is kept, also
    by "Delete archive after unpacking". Large ISZ images with many chunks unpack faster. Limit: a header whose
    sector count does not end in its last chunk is refused, also when an older version opened it.
- **A repository whose hook was named in capitals opened in the Git Client without the trust question** (feature 483).
  - **Before:** a repository copied with its .git folder (an archive, a copy, a share) whose hooks folder held
    `Post-Checkout` or `PRE-COMMIT.EXE` opened trusted without asking, although Git for Windows runs such a
    file as the hook - it ran at the next Switch, Commit or Pull, and Open Safely was never offered.
  - **Now:** hook names are recognized in any letter case and the trust question lists the hook under its
    name on disk; sample files (`.sample` in any case) are never findings. The repository's choice of a
    graphical merge or diff tool (`merge.guitool`, `diff.guitool`, `mergetool.guiDefault`) is listed too.
    A repository you already trusted that holds such a hook or setting asks once more.
- **A crafted .dbf file showed program memory or hung the Database Viewer** (feature 482).
  - **Before:** F3 on a .dbf whose header declares fields longer than its records (or a record size of 0,
    or a header too short for itself) showed bytes of other program memory in the grid, could crash the
    program, or left the viewer hanging.
  - **Now:** such a file is not opened as a database table; the viewer shows it as it shows every file
    that is not a DBF (as text). Well-formed dBase, FoxPro and Visual dBase files open as before. The
    viewer no longer opens the memo file (.dbt / .fpt) beside a table - memo fields were always shown as
    "memo". Limit: a dBase II table with no fields and a record size of 0 is now shown as text.
- **Unpacking a crafted ZIP archive could write files outside the chosen folder** (feature 481). A member
  named like `../../file` was extracted that many folders above the target - Alt+F9 as well as copying out
  of the archive panel - so a downloaded archive could create or overwrite a file elsewhere (for example
  in a Startup folder). Member names are now made safe as the 7-Zip and ISO plug-ins already do: `..` and
  `.` steps are dropped, and names Windows cannot handle get an underscore (`CON` -> `_CON`, `name.` ->
  `name_`); the panel shows these names and unpacking creates them, always inside the chosen folder.
  Archives with ordinary names unpack exactly as before.
- **A crafted old ZIP archive could crash or hang Tandem Commander** (feature 480). Members compressed
  with the PKZIP 1.x *Shrink* method were decoded without bounds checks: a crafted member could write
  outside the decoder's memory, crash the program or make unpacking run for ever. Such a member is now
  refused with the usual *Error in compressed data* message (Skip continues with the other files);
  valid Shrink archives extract as before. A Shrink stream whose dictionary fills up without being
  cleared is refused although 7-Zip accepts it; PKZIP does not write such streams.
- **Unpacking a .cab file could write files outside the chosen folder** (feature 479).
  - **Before:** the UnCAB plug-in used the names stored in a cabinet as they were; a file named `..\..\Startup\run.bat` was written two folders above the target, without a question (Unpack and Copy alike). Names with `:` were written into a hidden NTFS stream of another file, and names ending in a dot or named `CON` created files other programs cannot open. A cabinet could name its next volume by a path.
  - **Now:** every name inside a cabinet is made a safe Windows name inside the target (`..` parts are dropped, `a:b` becomes `a_b`, `t.txt.` becomes `t.txt_`, `CON` becomes `_CON`). A cabinet naming its next volume or disk with a path is refused with a message. Limits: two names that become the same meet the usual overwrite question; a multi-volume set whose disk label contains a colon is refused too (a question for the maintainer).
- **Unpacking a .gz file could write its data outside the chosen folder** (feature 478).
  - **Before:** the TAR plug-in named the unpacked data of a .gz file by the "original name" stored in the file, chosen by whoever made it; a name such as `..\..\Startup\run.bat` was written two folders above the target, without a question (Unpack and Copy alike). Tar and cpio members with `:` in their name were written into a hidden NTFS stream of another file, and names ending in a dot or named `CON` created files other programs cannot open.
  - **Now:** only the last part of a stored name is used, made a safe Windows name; a stored name with no usable last part takes the archive's own name. Every folder and file name inside tar and cpio archives is made safe the same way (`a:b` becomes `a_b`, `t.txt.` becomes `t.txt_`, `CON` becomes `_CON`). Limits: two names that become the same meet the usual overwrite question; a stored name too long for Windows is still refused.
- **Viewing a file on a hostile SFTP server could write a file anywhere on your computer** (feature 477).
  - **Before:** a server could list a file whose name holds backslashes and `..` (for example `x\..\..\Startup\run.bat` - a legal name on a Linux server). Pressing F3 on it wrote the server's content where that name pointed outside the program's temporary folder - for example into the Startup folder - overwriting a file already there, and that file was deleted later when the program cleaned its temporary files.
  - **Now:** the viewed copy always stays in the program's temporary folder under a cleaned name (`x_.._.._Startup_run.bat`), as downloads already did. In addition the temporary-file store refuses any name with a path from any plug-in ("Unable to put file to temporary directory."). Limit: Undelete's restore of a named NTFS stream from a crafted disk is a separate open item.
- **A hostile SFTP server could corrupt the program's memory when a folder was listed or a file opened** (feature 476).
  - **Before:** a server that answered the open with an "OK" status and then failed the reply that should follow made the SFTP plug-in free the same memory twice (CVE-2026-66032 in the bundled libssh2 1.11.1) - heap corruption chosen by the server, after a login it accepts.
  - **Now:** the reply is freed once and the open fails with an error. The bundled libssh2 carries the upstream fix as a local patch. Limits: the library is still 1.11.1 with this and the earlier local patches; in that case the error is reported as a protocol error rather than the real cause.
- **A crafted DMG disk image could crash the program or corrupt its memory** (feature 475).
  - **Before:** opening or unpacking a specially made `.dmg` image in the ISO plug-in could write past a buffer of the ADC decompressor - the program crashed or went on with corrupted memory; a damaged block was unpacked silently with garbage in the file, and *Delete archive after unpacking* then deleted the image. A broken block table showed an out-of-memory box or dozens of windows.
  - **Now:** every compressed block and the image's block table are checked before anything is copied or allocated. A damaged ADC block shows "Unpacking an ADC-compressed block failed. The disk image seems corrupted.", a broken table one message about the property list; when any block cannot be read, the whole unpack fails and the image is kept, while the readable files are still extracted. Valid images open as before (checked with images made in the format the plug-in reads; real images from macOS are still to be checked).
- **The Registry Editor plug-in ignored the administrator's "Prevent access to registry editing tools" policy** (feature 474).
  - **Before:** with Windows' `DisableRegistryTools` policy set, Windows' own Registry Editor would not open, but the plug-in still browsed, edited, searched and exported the registry.
  - **Now:** with the policy set (for the user or the machine, value 1 or 2) the plug-in refuses to open the registry in a panel, and Find, Export, New Key / Value and every edit only say that registry editing has been disabled by your administrator. Without the policy nothing changes. A policy that arrives while the program runs applies from the next step; a registry list already on screen stays until the panel is refreshed.
- **On a shared host (RDS) another user could keep Tandem Commander from starting** (feature 473).
  The settings lock and two start-up marks were named objects any user of the computer could create
  first; the start then waited for ever. They now live in a namespace of your own account that no other
  user can create. When another copy of your own account holds the settings lock for more than 20 s, a
  box asks whether to wait again; continuing without waiting makes that copy read-only for the session
  (it says so, and saves no settings) so that it never overwrites the other copy's settings. Limits:
  Tandem Commander 0.6.0 and older running at the same time do not share the lock with this version.
- **A first start in a Windows language Tandem Commander does not ship stopped at a language window** (feature 472).
  - **Before:** with a Windows display language that has no Tandem Commander translation (Polish, Italian, Swedish, Japanese, Portuguese, Russian, Ukrainian, ...), the first start showed a "Select Language" window before the main window, and its Exit button closed the program. On mandatory or non-persistent profiles (virtual desktops) this happened at every sign-in.
  - **Now:** the program starts without asking - in the language of Windows when it is installed (or another variant of the same language, e.g. German for German (Austria)), otherwise in English. The language is changed in *Options > Configuration > Languages* as before. An administrator cannot yet preset the language for new profiles; that waits for the planned Group Policy support.
- **A crafted .bz2 or .tar.bz2 file could corrupt the program's memory** (feature 471).
  - **Before:** the program (bzip2 members of ZIP archives, DMG images) used bzip2 1.0.6 and the TAR plug-in (.bz2, .tar.bz2, .tbz, RPM) its own copy 1.0.5; a file with an oversized selector count (CVE-2019-12900) made the decoder write past one of its tables, and the TAR copy also lacked the fix for CVE-2010-0405. Vulnerability scanners reported both versions.
  - **Now:** both use one copy of bzip2 1.0.8: such a file is reported as corrupt, files written by compressors that round the selector count up still open. Limits: none known.

## [0.6.0] — 2026-12-12

**Build 199.** Feature release. A new Master Password with letters the system
code page cannot keep (Cyrillic, Greek or Asian on a Western system) is refused
instead of being stored as question marks anyone could type; an existing one
keeps working, and the program warns once that it is weaker than it looks. A
long folder path in Find's ignore list no longer crashes the program or is
lost at the next start, and long names typed into lists and dialog fields are
refused instead of being stored cut. With Windows' UTF-8 setting on, menus
show whole labels with the right letters (reported on GitHub) and long dialog
texts are read whole. In the Git Client, repository tabs come back in your
order with the last active one, New Tab stays last, and a dragged tab moves
with the mouse.

- **A long folder path in Find's ignore list crashed the program or was lost at the next start** (feature 469).
  - **Before:** choosing *Ignore* in the Find log for a deeply nested folder (or one with a long Asian name - more than 259 bytes) corrupted the program's memory when the ignore list was opened: an error box at the exit and a hang, and the folder was not saved. Such a path already in the settings caused "Error Loading Configuration" at the start, was replaced by an empty entry - which made every later search skip all subfolders - and was saved empty.
  - **Now:** the list shows such a path shortened at a whole letter (display only), it is kept whole in the settings and used whole by the search. Editing it in place (F2, a typed letter, a click) opens an empty edit: Enter or Esc keep the path, a newly typed path replaces it. The same for saved searches in *Find > Options > Manage* with names longer than the list can show. Limits: a shortened row is not marked as shortened; the path cannot be changed partly in place.
- **Long names typed into a list or a dialog field were stored shortened** (feature 468).
  - **Before:** a name renamed in place in a list (User Menu, Find options, file masks, ...) or typed into some dialog fields (the title bar prefix, the Command Shell program and arguments, a network user name or password, the Pack archive name, the Copy/Move name mask) was silently stored shorter when it held many Asian or other multi-byte letters - for example 100 Chinese letters as 86.
  - **Now:** such a text is refused with "The text is too long. Please shorten it." (or "The path specified is too long." for folders) and stays in the field or the edit to be shortened; nothing is stored cut. Cancel still closes the dialog without asking.
- **A Master Password in another script was the same as one of question marks** (feature 467).
  - **Before:** on a Western or Central European system, a Master Password with Cyrillic, Greek or Asian letters (or a letter Windows replaces by a "similar" one, such as `ā`) was stored with question marks or the similar letter in their place: `Пароль1` was accepted, and anyone typing `??????1` could then open, change or remove it and the passwords it protects. Two different Cyrillic passwords of the same length also counted as a matching confirmation.
  - **Now:** a new Master Password is set only when the program can keep every letter of it; otherwise a message says so and asks for other letters. The confirmation must be exactly the same text. A Master Password set by an earlier version keeps working as before when typed the same way; if it has such a letter, the program says once, when you enter it, that it is weaker than it looks and should be replaced. Limits: such an earlier password stays as weak as it was until you choose a new one; with the Windows setting *Beta: Use Unicode UTF-8 for worldwide language support* turned on every letter is kept, so a new password is refused only for its length (or for broken text pasted in).
- **Long texts in dialogs crashed, were cut or lost when Windows uses UTF-8** (feature 465).
  - **Before:** with the Windows setting *Beta: Use Unicode UTF-8 for worldwide language support* turned on, a Master Password of 100 Czech letters closed the program with an error report, and a Japanese or Chinese one was silently shortened. A User Menu item renamed to a name starting with a Chinese letter or an emoji kept its old name. On any system a long info line template or external archiver program was accepted and silently cut (the archiver path lost its `.exe`), and an archiver path with letters outside the system code page was stored as `????`.
  - **Now:** every text the program reads from a dialog is read whole, or refused with a message ("The text is too long. Please shorten it.", "The path specified is too long.", "The Master Password is too long.") while the dialog keeps what you typed. Packer, unpacker and external archiver settings keep any letters. Existing Master Passwords keep working. Limit: a name longer than its field's storage in a few older dialogs is still shortened at a whole letter, not refused.
- **Menus cut or with wrong letters when Windows uses UTF-8** (feature 464, GitHub #40).
  - **Before:** with the Windows setting *Beta: Use Unicode UTF-8 for worldwide language support* turned on, the labels of the panel's context menus were cut ("Otev" instead of "Otevřít", "Otevřít v Termin", "Ctrl+"), and when the setting was on at the start, the main menu, *About* and the plug-ins' *About* boxes showed replacement characters instead of accented letters and ©.
  - **Now:** every context-menu label is shown whole, and the menus and *About* boxes show the right letters with the setting on or off, also after switching it while the program runs, and under other system code pages (tested 1250, 1252 and 932). Limit: after switching the setting off without restarting Windows, some plug-ins' own windows show `?` until Windows restarts.
- **Git Client: a dragged tab moves with the mouse** (feature 463).
  - **Before:** while you dragged a repository tab nothing moved on the screen; the tab only jumped to its new place when you released the mouse.
  - **Now:** the tab strip behaves as the tab strip of the file panels: the dragged tab follows the pointer above the others, its neighbours slide out of the way, and on release (or Esc) the tabs glide into place. With Windows *Animation effects* turned off the tabs move at once, without gliding.
- **Git Client: repository tabs come back in your order, New Tab stays last, and tabs can be dragged** (feature 462).
  - **Before:** the repository tabs did come back after the Git window or the program was closed, but in whatever order their repositories answered, and when the window opened for a folder outside a repository the New Tab page appeared as the first tab, left of them. The tab you worked in last was not remembered, and tabs could not be reordered.
  - **Now:** the tabs come back in the order you left them, the one you worked in last is active again (or the leftmost, when its repository is gone), and New Tab is always the last tab. Drag a repository tab along the strip to move it (Esc cancels the drag), or use Ctrl+Shift+PgUp / Ctrl+Shift+PgDn and *Move Tab Left* / *Move Tab Right* in the tab's menu; New Tab itself cannot be moved.
- **Git Client: headers shown whole, Git terms in every language** (feature 462).
  - **Before:** at 125 % display scaling and more the headers of *File Status* were cut ("Připravené soubory (..." in Czech) although there was room; the translations used everyday words for Git terms (the Czech "háček" for a hook, the German "Zweig" for a branch, ...) and several menus had two items with the same access key.
  - **Now:** text that fits is drawn whole; all eight translations use the Git terms developers of each language use (often the English ones: commit, push, stash, hook), and every menu and dialog of the Git Client has distinct access keys.

## [0.5.0] — 2026-12-10

**Build 198.** Feature release. The new Git Client opens a window for your Git
repositories (Ctrl+Shift+G): stage, commit, branch, merge, pull and push, with
a progress window that cancels only what is safe to stop, an undo for commands
that throw work away, sign-in with a password or token kept protected by
Windows, and a repository from an untrusted place opened without running its
own programs; it needs Git for Windows. A panel can show its
folder as an expandable tree (Alt+1), and Browse for a folder opens the modern
Windows picker. The reports made on GitHub are fixed: files can be copied to
and from a phone, the viewers appear at once on a slow network, the Markdown
Viewer refreshes, the Code Viewer keeps its search term and PictView shows the
clipboard picture again. The installer asks you to accept nothing.

- **Git Client: the progress window of an operation behaves the same way every time, and the repository waits while it runs** (feature 461).
  - **Before:** after a successful pull (or push, fetch, ...) the window sometimes closed by itself after a few seconds and sometimes stayed open - it depended on how long the operation took, on whether the mouse pointer was over the window and on whether you had clicked it; a quick operation showed no window at all and *Run in Background* hid it. While an operation ran you could keep clicking the history, the branches and the files of the same repository.
  - **Now:** every operation that lasts longer than a moment shows its window. A success that asked you nothing and brought no message from the remote or a hook closes it at once, and the status bar says "Pull finished." for a few seconds; a failure, a cancel, a message or a question keeps it open until you close it. *Close the progress window when an operation succeeds* (Options, General; on by default) keeps every result open when you turn it off. Until the window closes the repository is locked: a light veil (dimmed in the dark theme) covers its views and diff windows and its commands are unavailable, while the tab strip, other repositories and the options still work. An operation started during the background fetch no longer reports "busy" - it stops the fetch and starts right after it. A result waiting on another tab is marked on that tab.

- **Git Client: the sidebar remembers, for each repository, which groups you expanded or collapsed** (feature 460).
  - **Before:** every time a repository opened, BRANCHES and REMOTES (and WORKSPACE) were expanded and TAGS and STASHES collapsed, whatever you had set the last time; the folds lasted only while the tab was open.
  - **Now:** the sections, branch folders and remotes come back as you left them - after closing the tab, the window or the program (like the repository's other settings, kept with the recent-repository list, so they follow *Save history*). A repository opened for the first time shows only WORKSPACE and BRANCHES expanded; TAGS, REMOTES and STASHES are collapsed. A click on a header while the branch filter holds text, or on an empty section, no longer changes a fold you cannot see.

- **Git Client: small fixes of its dialogs.**
  - **Before:** in Repository Settings the Sign In button overlapped OK (Czech and other longer labels); an empty field's grey hint (Add remote, the repository address) was drawn again over itself on every repaint and looked smeared; the accent bar under the selected Options tab was shorter than its label; the pull choices did not name the Git operation in several languages, the Remotes list was labelled "remote repositories of this repository", and the question of Remove asked to remove a remote *branch* (cs, sk, de, fr, es, ro).
  - **Now:** a dialog grows to fit its bottom row of buttons; the hint clears its place before it is drawn; the bar is exactly as wide as the label; the pull choices name merge, rebase and fast-forward in every language, and the Remotes texts and the Remove question read correctly.

- **Git Client: no more empty window without a tab** (feature 459).
  - **Before:** after the last repository tab was closed, at the start with nothing to restore, or after the New Tab page was closed, the Git window stayed open empty, without a tab.
  - **Now:** the window shows the New Tab page; closing the page when it is the only tab closes the window; "+", *File > New Tab* and Ctrl+T are off while the page is active ("A New Tab is already open"), and "+" shows the page without the folder line. Tabs still being restored when the window closes right after its start stay saved.

- **Git Client: no empty SSH passwords sent to a server, and no passwords in its log** (feature 458).
  - **Before:** a checkout or reset in a partial or LFS clone, and a background fetch with `core.sshCommand`, could send empty SSH passwords to the server and lock the account; on a FAT or exFAT stick the portable password store could lose passwords after an interrupted write; a secret written in a configured helper, filter, hook or ssh command could appear in the Git Client's log or a failure message when that command failed.
  - **Now:** every refused or cancelled question ends the asking ssh; the portable store is one file per account and computer, and the earlier file is taken over; interrupted writes are recovered on any drive; the Sign In dialog no longer freezes the window; the log, the messages and the progress window hide such commands and every line of output before them.
  - **Limitation:** when a configured command fails, the output of the program before it is hidden too (security first).

- **The Git Client asks for your password or token, says why a sign-in failed and lets you manage passwords** (feature 457).
  - **Before:** a pull, push or fetch that needed a password failed with "terminal prompts disabled" (sometimes "cannot spawn ...no-ssh-prompts.exe"), the progress window flickered, and there was no way to see which credential helper Git used or to enter, replace or remove a password.
  - **Now:** Git's questions (user name, password or token, SSH passphrase, an unknown host key) open in the Git window; a failed sign-in says what the server refused and offers *Sign In...*; *Repository > Sign In...* shows Git's credential helpers and enters, replaces or removes a password; without a helper the Git Client keeps passwords in its own store protected by Windows (DPAPI) for your account, with a *Passwords* page in its Options; the progress window no longer flickers.
  - **Limitation:** a background fetch never asks - it fails and offers *Sign In...*; the portable edition keeps one store per Windows account and computer and cannot read it on another account.

- **The installer and the portable edition carry every licence text and copyright notice their third-party parts require** (feature 456).
  - **Before:** the notice of third-party software (`doc\third_party.txt`) pointed at licence texts that neither package carried (the WebView2 and md4c licences, the per-file list of the Code Viewer's grammars and themes, which lived only in the source code); the Apache 2.0 and Mozilla Public License texts that 27 shipped grammars and themes require were missing, and so were the copyright notices of all 249 of them, also the 13 language modules the grammars embed; the Code Viewer's regular-expression engine (vscode-oniguruma with Oniguruma), the Info-ZIP code of the ZIP plugin, M. B. Allen's diff in the File Comparator and WTL in the Portables plugin were not named; the notice still listed parts that are no longer shipped and was titled for Open Salamander.
  - **Now:** `doc\license\` holds the Apache 2.0, MPL 2.0, Info-ZIP and Microsoft Public License texts and the WebView2, md4c, libssh2 and bzip2 licences; `doc\license\codeview_third_party.txt` holds the copyright notice and licence text of Shiki and the 16 other npm packages bundled into the Code Viewer's script, of its regular-expression engine and Oniguruma, and of every grammar and theme it ships (with the NOTICE files of the Apache-licensed grammars' projects); `doc\license\libssh2_file_notices.txt` holds the notices of the libssh2 files the SFTP plugin contains (Blowfish, bcrypt_pbkdf, ChaCha20-Poly1305, the Windows CNG backend, ...). `doc\third_party.txt` is titled for Tandem Commander and names the third-party parts the audit of this release found in the packages - also the Info-ZIP derived codecs of the ZIP and TAR plugins, the RSA-derived MD5 code, M. B. Allen's diff, WTL and the Visual C++ runtime - marks modified code as modified, and lists the plugins whose code is in the source but not in the packages (Multimedia Viewer, UnCHM, UnRAR) separately.
  - **Limitation:** whether the Portables plugin may keep WTL, which is under the Microsoft Public License, in a GPL program, and under which licence the ZIP plugin's Info-ZIP derived Reduce decoder and deflate code came (their original headers were removed long ago), are left to the maintainer (two decision items); the notice meets the licences' own notice terms.
  - **For maintainers:** `tools/codeview/build_notices.py` regenerates the Code Viewer notices from the pinned packages (`pins.json`, new `notice_npm` with vscode-oniguruma 1.7.0; the bundle's package list comes from esbuild's metafile of a rebuild; texts the upstream NOTICE lacks in `manual-licence-texts.json`); `tools/build_vendored_notices.py` writes the libssh2 file notices; `build.cmd` runs `tools/check_third_party_notices.py`, which fails when a shipped grammar or theme has no notice, when the engine or its bundle changes, when the libssh2 notices are stale, or when the notice names a file the packages do not carry or a licence text in the source tree; tests `tools/test_check_third_party_notices.py`.

- **Git Client: a repository opened safely runs none of its own programs, no command throws away uncommitted work silently, and every action acts on the repository it was asked for** (feature 455).
  - **Before:** an in-depth review of the Git Client by seven independent reviewers found 48 defects. *Open Safely* did not cover a submodule's settings or several program settings Git knows (a `core.fsmonitor` of a submodule, an `ext::` remote, a credential helper by URL), so merely showing the status could start a program of the repository. Discard and Remove could throw away the uncommitted work inside a submodule; Reset Hard deleted untracked files in the way of the target without listing them; *Unstage All* ended a merge in progress; Undo could fail open (an index lock), restore files instead of switching back after a checkout, or was refused for a resolved conflict. A question that came after a pull, push, checkout or reset could act on the tab that happened to be shown. A console merge tool (vimdiff) or a hook that left a process running hung the window; a big diff was read whole; Git ran on the window's thread in more than ten places (a slow disk froze the window); closing the program during a background fetch or an update's unattended close could hang or leave Git running. Error messages lost their `fatal:` line, a first-parent history drew wrong lines, a history with unusual commit messages was split wrongly, a pull of a branch or tag of the same name pulled the wrong ref.
  - **Now:** the trust check lists every submodule (also nested ones and ones it cannot read, which count as a finding), knows the program settings Git has, and *Open Safely* neutralizes them by name and forbids every transport; Discard, Remove, Reset, Abort and the conflict commands leave submodules alone and say so; Reset Hard lists every file it throws away (also untracked ones in the way) and keeps them in its snapshot; *Unstage All* keeps the merge; Undo refuses only what it cannot undo safely and brings a resolved conflict back; a follow-up question shows and acts on its own repository and waits while another question is open; a repository opened meanwhile never takes over the tab; console merge tools are refused with a message; Git calls run off the window's thread; diffs are read up to 32 MB; closing and updating end every Git process the plug-in started. Every fixed defect has a test that fails on the plug-in before and passes now (saltests and hidden-desktop probes).
  - **After a second review (six more reviewers, same day):** staging, unstaging or discarding single lines next to a file's missing final newline no longer joins two lines; Discard of files in the staged list fails before anything is thrown away when Git refuses a part of it; a tab whose `.git` folder was removed no longer runs commands in the repository above it; *Open Safely* also covers a setting a configuration include brings later (after a Switch, or with a file the checkout brings); an SSH host-key, password or passphrase question no longer leaves Git waiting for ever on a hidden console (it fails at once; an SSH agent, Pageant or a key without a passphrase work as before); Undo goes by the branch checked out now; the branch list and the history keep the selected branch or commit when rows come and go (Enter no longer switched to the neighbouring branch); Abort and Reset Hard work for a directory/file conflict; a stash kept by a pull is always announced; very long diffs are refused instead of filling memory; a draft commit message is written safely and kept at any size.
  - **Limitation:** closing the program waits up to 3 s for a running background fetch; Undo of a discarded conflicted file brings the file back but not the conflict, and Undo of Reset Hard during a merge does not restore the merge in progress (both in the backlog). The privacy statement now also says that a command which writes files into the working folder (switch, checkout, reset, discard, merge, stash apply) can download from the remote in a Git LFS repository or a partial clone, as the same Git command does.
  - **For maintainers:** pure rules in `src/common/salgitrules.h` (feature 455 block) with saltests in `src/saltests/git455_tests.inc`; probes `specs/455-git-client-audit/probe/probe455_a.ps1` .. `_f.ps1` on `probe455_lib.ps1` (a slow-git wrapper, marker programs, Debug-only shell-delay seam); the seven reviews and the consolidated ids in `specs/455-git-client-audit/research.md`.

- **A new Tree view of the panel (Alt+1): the folder as an expandable tree, like the explorer of a project in a development environment** (feature 454).
  - **Before:** a panel showed one folder at a time; seeing the structure of a project meant going in and out of folders, or the narrow Directory Tree of a plug-in.
  - **Now:** Alt+1 (or the list of views in the *Left* and *Right* menus, the Views button, Alt + mouse wheel) shows the panel's folder as a tree: Right / Left expand and collapse, Enter and a click on the arrow too (an empty folder has no arrow - on a share it loses it once opened), Alt+Shift+Right expands a folder with all its subfolders (up to a limit, Esc stops it), Alt+Shift+Left collapses everything below. Each level is indented by 4 characters, with thin guides - both can be changed on the new *Options > Configuration > Tree View* page, which also sets the limit and masks of items to hide (for example `node_modules;.git;*.obj`). The folder the tree shows is its root: *Set as Tree Root* (Ctrl+PgDn) makes the focused folder the root, Backspace on the top level goes one level up with the old root expanded, and going to a folder below the root (Change Directory, a hot path, Find) opens the tree down to it instead of leaving it. Every command works on the items you see, in their own folder: copy, move, delete, rename, attributes, pack, the context menu, the clipboard and drag and drop; F7 and Shift+F4 create the new item in the focused folder (on a file, in its folder), and the dialog names it. A selection stays in one folder. Quick search finds the items of the expanded folders and keeps the folders above a match. Changes on the disk appear in every expanded folder. Each panel and tab remembers its expanded folders for its last 10 roots, also after a restart (with *Save history* and *Remember expanded folders*). In an archive or on FTP the panel shows the Detailed view and returns to the tree on the disk.
  - **Limitation:** Compare Directories is unavailable while a panel shows a tree; plug-ins see only the items directly under the root; a folder whose names below the root would be longer than about 780 bytes is marked and not expanded (make a folder nearer to it the root). With *Browser-like tab shortcuts* on, Ctrl+PgDn and Ctrl+PgUp switch tabs - use *Set as Tree Root* and Backspace.
  - **Fixed on the way:** the program could close with an error report when a folder changed while the icons of the panel were being read (rare, in every view; more likely with a tree, which refreshes more often); every refresh of a panel left one system handle open (the query for a cloud-files folder) - over a long session thousands of them; Find's *Focus* on a file in a folder that differs from the panel's only in letter case (`d` and `D`, possible in a folder set to tell case apart) focused the file of the panel's folder instead.
  - **For maintainers:** rows are the panel's own `CFileData` with a `Name` relative to the root (no second model): list-box positions are rows, every other index an item (`TreeItemOfRow`); commands take their folder from `TreeItemsFolder` / `TreeCommandFolder` and their names from `TreeNameSkip`, packers and plug-in enumerators get `CTreeCommandProjection`. Pure rules in `src/common/saltreeview.h` with saltests; the core in `src/fileswnt.cpp`; probe `specs/454-panel-tree-view/probe/tree454_probe.ps1`.

- **Browse for a folder opens the modern Windows folder picker; its title is no longer garbled, and the cut "path hints" link is gone** (feature 453).
  - **Before:** *Browse* (the folder button of Change Directory, Copy, Move, Find, the drive menu's Network, the hot-path editor, ...) opened the old tree dialog of Windows: light in the Dark theme, with no address bar or search, and in Czech (and every language with letters outside the code page) its title came out garbled ("ZmÄ›nit adresĂˇĹ™"). A folder that no longer existed opened the dialog somewhere else. The Change Directory dialog had a clickable "path hints" link whose text was cut ("Nápověda k...").
  - **Now:** every *Browse* for a folder - in the program and in the plug-ins (PictView, UnCAB, Undelete, FTP) - shows the standard Windows folder picker, the same as the Open dialogs of other programs: address bar, navigation pane, search, the title right in every language, and the line that says what to pick (Undelete: why the temporary folder must be on another disk). It opens in the folder of the field, or in its nearest existing parent when that folder is gone; a picked folder whose path is too long is refused with a message, never cut. The "path hints" link is removed (the help page of the dialog describes the paths).
  - **Limitation:** the picker belongs to Windows and follows the Windows app theme (*Settings > Personalization > Colors > Choose your app mode*), not the program's own Dark theme: with Windows apps in light mode it stays light. Only file-system folders can be picked (as before).

- **Git Client: "+" opens a New Tab page - open, clone, create or pick a recent repository; no dead-end message and no missing help** (feature 452).
  - **Before:** "+" (and Ctrl+T, *File > New Tab*) went straight to a folder picker - cloning, creating a repository or reopening a recent one was only on the panel of the empty window or in the menus. Ctrl+Shift+G in a folder that is not inside a repository answered with a message box ("... is not inside a Git repository.") with three buttons. A recent repository could not be removed from the list. *Help > Git Client Help* (F1) only ever said "The help file is not installed."
  - **Now:** "+" opens a *New Tab* page - a tab of its own with *Open a repository...*, *Clone a repository...*, *Create a repository...* and the recent repositories; what you choose there takes the page's place, while the menus and keys keep adding a tab. Ctrl+Shift+G (or any route) in a folder that is not inside a repository shows that page with the folder named under the heading: *Create* has the focus and starts in that folder, *Clone* puts the copy inside it and *Open*'s picker starts there. Esc, Ctrl+W and the tab's x close the page; Ctrl+Tab goes over it. A recent repository is removed with *Remove from List* (right click or the Menu key) or Delete; one open in a tab is marked "open in a tab" and stays. The Help menu lists only Git Documentation, Git LFS Documentation and About, and F1 does nothing; a menu whose commands are all unavailable is grayed as a whole.
  - **Fixed on the way:** in a Git window without a repository (for example after a failed clone) the error strip at the bottom could not be closed; a middle or right click on a tab could act on the tab next to it too after the strip was laid out again; the window menu (Alt+Space) showed Close, Move and Size grayed when no repository was open; *Skip hooks* in the commit options could be enabled for an untrusted repository by the menu's state update.
  - **Limitation:** removing a recent repository forgets its saved settings (view, pull mode, protected branches, the accepted trust) without asking, like other recent lists; a repository open in another Git window comes back to the list when that window closes. The page is never restored with the tabs of the last session.
  - **For maintainers:** pure rules of the page (strip mapping, placement by the page's serial, the close target) in `src/common/salgitpage.h` with saltests; the page is a state of the frame (`CGcNewTabPage`), not a tab object; the inventory of every offered item, shortcut and hint is `specs/452-git-client-new-tab-panel/probe/inventory.py`.

- **Git Client: a progress window for long Git operations, with a safe Cancel** (feature 451).
  - **Before:** a fetch, pull, push, clone or commit with slow hooks showed only "Pull..." and a moving bar at the bottom of the Git window: no phase, no counts, no idea how far it was or whether it had stalled. Cancel was offered only for some network operations and could stop a pull in the middle of its merge; Esc in the Git window cancelled too.
  - **Now:** after about 1.5 seconds a small window over the Git window shows what Git is doing (*Contacting origin...*, *Receiving objects*, *Resolving deltas*, ...), the bar with the percentage, the counts and the amount when Git reports them, the elapsed time, the steps of a multi-step operation (*Stash local changes*, *Download changes from origin*, *Fast-forward main to origin/main*, ...) and Git's output on request. *Cancel* stops only what can be stopped safely: a pull downloads in one step that can be cancelled and then merges or rebases in a step that cannot; a commit and its hooks are never interrupted, and the window says why. After a cancel, changes the operation had stashed come back, and the window says what changed. *Run in Background* hides the window; the bar at the bottom and the taskbar button keep showing the progress, and a failure always comes back. The window belongs to its repository tab. A failure or a message from the remote or a hook opens the output by itself. *Options > General > Show a progress window for long operations* turns the window off.
  - **Fixed on the way:** every Git Client icon had red and blue swapped (the blue toolbar icons were orange, the red error icon violet) and a dark grey fringe on its edges that made it look blurred in the light theme; with *Reopen the repository tabs of the last session* on, a reopened tab could take the place of the repository you had just opened; a pull configured with `pull.rebase=true` and `pull.ff=only` was presented as a rebase, but Git only fast-forwards; in several languages the Remotes headings were translated as "remote controls"; *Pull LFS Content* could be cancelled in the middle of writing the files into the working tree - it now downloads in a step that can be cancelled and then puts the files in place in a step that cannot. When a rejected push was explained, the remote was taken from the upstream even where Git pushes elsewhere (`remote.pushDefault`, `branch.<name>.pushRemote` - a fork), and *Force Push* would have gone there; it now follows Git, and where Git pushed to another branch than the window can tell, only Git's own message is shown.
  - **Limitation:** where a pull cannot be split exactly as Git would do it (for example `submodule.recurse`, an interactive rebase setting, a custom fetch refspec into local branches, a merge or rebase already in progress, a branch typed as a refspec, a configuration value Git reads in an unusual form), it runs as one pull that cannot be cancelled, and the window names the setting. No estimate of the remaining time is shown: Git does not report one.
  - **For maintainers:** pure rules in `src/common/salgitprogress.h` (progress parsing, the output buffer, timing, the pull plan) and `src/common/salsvgpixels.h` with saltests checks; the window `src/plugins/gitclient/gcprogress.*`; contracts and the measured pull research in `specs/451-git-operation-progress/`; probe `probe/probe451.ps1` (a slow `ext::` transport).

- **The Code Viewer and the Markdown Viewer show a file at once also on a slow network; no viewed address goes to SmartScreen** (feature 450, GitHub #38).
  - **Before:** with the engine kept ready (the default), every F3 showed an empty viewer window until a name lookup of the viewer's internal address finished or was given up after about 2 seconds - on a network whose DNS server answers slowly, each view waited; and the viewer's address was sent to Microsoft's SmartScreen service, although the privacy statement says SmartScreen checks are off. The hidden engine keeper left SmartScreen on, and the engine applies that to every viewer.
  - **Now:** every web view of the program - the viewers and the keepers - switches SmartScreen off through one shared rule; measured with the lookup slowed to several seconds, the content appears 65-95 ms after F3 (about 0.3 s when the engine starts), and no SmartScreen request is sent.
  - **Limitation:** while an older version (0.4.0 or before) runs at the same time and started the engine first, its keeper still turns SmartScreen on for both until it ends. Time the engine itself needs on a slow machine is not changed.
  - **For maintainers:** `TcWebApplyDataFolderSettings()` in `src/common/webhost/webhost.cpp`; the build checks with `tools/check_webview_settings.py` that every creator of a web view calls it and that the engine's arguments and options have one definition; `architecture/11-webview2-integration.md` corrected (a differing argument set breaks a concurrently running instance's viewers - measured). Probes `specs/450-prohlizec-souboru-pomaly/probe/`.

- **Git Client: a window for your Git repositories** (feature 449).
  - **Before:** Tandem Commander showed files only; work with a Git repository meant a separate program or the command line.
  - **Now:** **Ctrl+Shift+G** (or *Plugins > Git Client*) opens the Git window for the repository of the folder in the active panel. Its layout is the one Git users know: a sidebar with branches, remotes, tags, stashes and submodules; *File Status* with staged and unstaged files and a commit box; *History* with the commit graph, filters and search; repository tabs. You stage, unstage and discard files, hunks and single lines, commit (amend, sign-off, recent messages, a saved draft), switch, create, rename and delete branches and tags, fetch, pull, push (force push only with lease, after a confirmation, never for a protected branch) and clone; merge, rebase, cherry-pick and revert with a conflict view (Use Mine, Use Theirs, the merge tool, Continue, Abort); stash; reset in each mode. Diffs open in their own window (unified or side by side) or in File Comparator. Every operation that throws away work keeps a snapshot first and *Edit > Undo* takes the last operation back, refusing when anything changed since. Git LFS is supported (track, untrack, fetch, pull, checkout, prune). A repository from an untrusted place opens safely: its hooks, filters and other programs it names do not run until you trust it. Light and Dark follow the program, with Fluent icons. The window uses Git for Windows (2.41 or newer) installed on the computer.
  - **Limitation:** no Git built into the program - Git for Windows must be installed; interactive rebase, file history and blame, LFS locks, submodule and worktree management and Git status in the panels are not part of this version.
  - **Changed:** with browser-like tab shortcuts on, *Go to Shortcut* (the target of the focused .lnk file) moves from Ctrl+Shift+G to **Ctrl+Shift+L**, so that Ctrl+Shift+G opens the Git window in every setting.
  - **For maintainers:** the plug-in is `src/plugins/gitclient` (on in `plugins.cfg`); the plug-in interface is version 111 (a plug-in window opens a file in the viewer or the editor, a folder in the Command Shell, two files in File Comparator, and asks for the icon set). Pure rules in `src/common/salgitrules.h` with saltests checks; probes `specs/449-git-client-plugin/probe/`.

- **The window jumped at every start when panel tabs were on** (feature 448).
  - **Before:** the panels appeared first without their tab strips; a moment later the strips appeared and everything in the panels moved down by their height.
  - **Now:** the window appears with the tab strips already in place and nothing moves. The active tab shows the folder the panel opens from the first moment.
  - **Limitation:** when a start-up folder is given on the command line, or the remembered folder no longer exists, the active tab's title changes once to the folder actually opened (its place and size do not change).

- **The installer asks you to accept nothing, and an unattended installation is one command** (feature 447).
  - **Before:** the installer showed the GPL licence with *I accept the agreement*, then a page saying that the program is developed with AI assistance whose *Next* button stayed disabled until you ticked *I understand and accept this disclaimer*, and a *Ready to Install* page before it started. How to install without any question was documented nowhere for users.
  - **Now:** the wizard goes from the folder and the desktop-icon choice straight to the installation - the last page's button reads *Install* in every language. The licence texts are still copied into the installation folder (`LICENSE.txt` and the `doc` folder), and the AI-assisted development is described in the README. `README.md` (*Unattended installation*) gives the command lines: `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER` installs for the current user without administrator rights, the same with `/ALLUSERS` from an elevated prompt installs for all users, and without either switch it updates an existing installation in its own place.
  - **Limitation:** without `/CURRENTUSER` a new installation is still for all users and asks for administrator rights, as before; `/SUPPRESSMSGBOXES` is needed, otherwise the installer asks *for me only or for all users* even in a silent run on a computer without Tandem Commander.
  - **For maintainers:** `setup/license.txt` is gone (the installer installs the repository's `LICENSE`); the winget manifests and the in-app update are unchanged.

- **The internal viewer finds accented words in a file shown in a code page** (feature 446).
  - **Before:** in a text file that is not UTF-8 (for example Windows-1250 or Windows-1252), Find said "Cannot find the string" for every word with a letter outside ASCII - `café`, `žluťoučký` - also when the word was taken from the selection; only hex mode found it.
  - **Now:** Find (plain, Match case off, Whole words, regular expressions) looks for the text in the code page the viewer shows the file in, so a word you see is found. A UTF-8 file the viewer shows as a code page (its first 10,000 bytes are plain ASCII) is still searched as UTF-8; when both forms occur, the nearer one is found first. A text with a letter the code page cannot show (Cyrillic in a Central European file) is never searched as a look-alike; when it is not found, the message says why and suggests UTF-8 in the Convert menu.
  - **Limitation:** the code page is the system's ANSI code page; in a regular expression a range like `[é-ž]` follows the code page's byte order.

- **Environment variables passed to Tandem Commander keep their letters** (feature 445).
  - **Before:** a variable set by the program that started Tandem Commander (a shortcut, a script, another program) lost every letter outside the Windows ANSI code page - a folder name in Chinese became `???`, `à` became `a` - in Tandem Commander and in every program started from it (Command Shell, viewers, editors, user-menu commands, archivers), also after a change of the environment in Windows settings.
  - **Now:** such variables keep their exact name and value. The "Don't run / Run only specified Windows applications" policy lists now also match program names with letters outside ASCII, long names and the tenth and later entries.
  - **Limitation:** a command shell (COMSPEC) in a folder with letters outside the code page still cannot be started from the command line (a separate fix).

- **A plug-in command bound to an F-key never ran, and an F-key or numeric-keypad key could run the command bound to a letter** (feature 444).
  - **Before:** a hot key such as Ctrl+Alt+F6 assigned in Plugins Manager was looked up as Ctrl+Alt+U, Numpad 1 as A, and on some code pages '.' as ','.
  - **Now:** the key is looked up as itself: F-key and keypad bindings run, and no key runs another key's command.
  - **Changed:** a Shift+F6 plug-in binding kept from before 0.3.0 now runs instead of Rename in Place (your own binding wins); remove it in Plugins Manager to get Rename in Place back.

- **Registry Editor: a very long key path could overrun a buffer, and *Open Folder > Active Folder* could hand regedit a garbage key** (feature 443).
  - **Before:** opening a key whose full path is 512 characters or longer (reachable only by a relative path typed below an already very deep key) copied it past the end of the plug-in's buffer; *Open Folder > Active Folder* could send regedit a key read from an uninitialised buffer, and wrote its setting through a key handle it had not checked.
  - **Now:** such a key is refused with "name too long", never cut; *Active Folder* sends regedit the current key only when it was read whole, also for keys longer than 260 characters, and writes nothing when regedit's settings key cannot be opened.
  - **For maintainers:** the build's portable registry-site check (feature 428, `tools/check_portable_regsites.py`) now also reads every plug-in, the shared headers and the core's C files, so a plug-in that writes the user's registry directly fails the build.

- **Configuration offered update levels that a copy not installed by the installer cannot use** (feature 442).
  - **Before:** in a copy of Tandem Commander that was not installed by the installer (an unpacked or copied folder), Configuration > General let you choose *Download it and offer installation* or *Install it automatically*, although such a copy can only tell you about a new version.
  - **Now:** there the list *When a new version is found* is greyed out, as it already is in the new-version window, which also says why the copy cannot update itself.
  - **Limitation:** the installed and the unpacked copy share one configuration; the level is changed from the installed copy.

- **The installed program now carries the licence texts its notices promise** (feature 441).
  - **Before:** the installer installed no licence text: the GPL was only shown on the wizard's licence page, and 7-Zip (used by the 7-Zip plug-in, GNU LGPL 2.1) came without the LGPL text and 7-Zip's own licence that `doc\third_party.txt` says are included. Only the portable ZIP carried them.
  - **Now:** the installation folder holds `LICENSE.txt` (the GPL) and a `doc` folder with the third-party notice and every licence text the portable ZIP carries, among them the LGPL 2.1 and 7-Zip's licence; an update adds them, uninstalling removes them.
  - **Limitation:** the notice still refers to a few licence texts that are only in the source code (WebView2, md4c, the Apache 2.0 text of some Code Viewer grammars).

- **Ctrl+Shift+B (PictView's View Bitmap from Clipboard) opened an empty window** (feature 440, GitHub #37).
  - **Before:** the command opened an empty PictView window, and the viewer's Paste was gone from its Edit menu, context menu and toolbar.
  - **Now:** it shows the picture on the clipboard (a Win+Shift+S or Print Screen screenshot, an image copied in a browser) in PictView again, titled `<Clipboard>`, ready for Save As; inside the viewer, *Edit > Paste*, the toolbar's and the context menu's Paste (back again) and Ctrl+V replace the shown image with it. The clipboard is only read.
  - **Limitation:** the picture is shown opaque; a clipboard holding only another format than a bitmap is not offered; a clipboard another program holds open gives "Could not open file <Clipboard>" and keeps the image.

- **Opening or refreshing a phone folder could hang Tandem Commander** (feature 434).
  - **Before:** when the phone could not describe one item in the folder (a transient device error, a phone that locks its storage), the program stopped responding and had to be ended.
  - **Now:** it shows the error once and goes to the folder above.
  - **Limitation:** a folder with several unreadable levels shows one message per level.

- **Nothing could be done with a phone in the Portable Devices panel** (feature 433, GitHub #36).
  - **Before:** with a phone (or another portable device) open in a panel, files could only be browsed: Copy, Move and Delete did nothing in either direction, and copying from a disk folder to the phone ended with an error box.
  - **Now:** Copy and Move work from the phone to a disk folder and back (files and whole folders, also by typing a `pd:` path or by dragging), and Delete, Create Directory and Rename work on the phone. An existing file is replaced only after the usual question and keeps its content until the new one has arrived whole; the source of a move is removed only when its copy is confirmed; a folder is deleted only when everything in it is gone; a name Windows cannot use is refused with a message, never changed.
  - **Limitation:** no copying between two places on the phone itself, no viewing (F3) or properties of a file on the phone. A USB stick that Windows also shows as a portable device is treated cautiously: a move never replaces or removes an item that may be the same one seen through the drive letter - use the drive letter for that.

- **The Code Viewer forgot its search term and did not take the Find window's text** (feature 432, GitHub #27).
  - **Before:** every Code Viewer window started with an empty search term - a file opened from the results of *Find Files* with *Containing* text needed the term typed again, a term searched in one window was gone in the next, and a term longer than 255 characters was searched cut.
  - **Now:** a Code Viewer window starts with the *Containing* text of *Find Files* when it is opened from the results (with *Case sensitive* and *Whole words*; option *Set Find in the Internal Viewer to search grepped text*), else with the text searched last in the Code Viewer or the internal viewer - also after a restart - so F3 searches at once. Ctrl+F opens the Find dialog with that text selected. A term is never cut.
  - **Limitation:** a term longer than 200 UTF-8 bytes is searched whole but not remembered. The Markdown Viewer keeps its own search per window.
  - **For maintainers:** plug-in interface 110 (`GetViewerFindStateW` / `SetViewerFindStateW`).

- **The bottom toolbar did not show Rename in Place while Shift is held** (feature 431, GitHub #24).
  - **Before:** holding Shift showed an empty F6 button, so Shift+F6 (Rename in Place, new in 0.3.0) could not be found from the bar.
  - **Now:** with Shift held, F6 reads *RenInPlace* (a short label in every language), its tooltip says *Rename in Place*, and a click opens the edit box over the focused name, as Shift+F6 does; it is greyed on `..`, inside archives and where in-place rename is not available. A bottom-toolbar label too long for its button is now shortened at a whole letter (the Spanish *Cargar selección* showed a wrong character).
  - **Limitation:** the F6 column of the bar is slightly wider in every layer (the bar sizes each column to its longest label), so F7-F12 sit a little further right. Shift+F2 stays unused.

- **The Markdown Viewer can read the file again - by F5 or by itself - and keeps the reading place** (feature 430, GitHub #35).
  - **Before:** the viewer showed a file as it was when it was opened; to see what an editor or an AI agent had added, the viewer had to be closed and the file opened again, and every change of the color scheme, the page width, View Source or the other view options showed the document from the top.
  - **Now:** *View > Refresh* (F5) reads the file again. *View > Automatic Refresh* (also in the plug-in's *Configuration*; off by default, one setting for all viewer windows) reloads every open viewer by itself shortly after its file changes on disk - a burst of writes gives one reload, a file being saved is tried again before an error is shown. Every reload and every rebuild of the page keeps the page scrolled where it was; text added at the end does not move the view.
  - **Limitation:** while Automatic Refresh watches a file, the folder's parent cannot be renamed; an editor that saves by renaming a temporary file over the open file can rarely meet the moment of a reload and fail (saving again works); the Code Viewer has no refresh yet.

## [0.4.0] — 2026-11-26

**Build 197.** Feature release. Tandem Commander now also comes as a portable
edition: unpack the ZIP anywhere, run it, and it keeps all its settings in its
own folder, never in the registry; it tells you about a new version but never
installs one, and it has no Explorer integration. The reports made on GitHub
are fixed: the Code Viewer and the Markdown Viewer fill their window after the
display scaling changes, the drive menu's Desktop opens your real Desktop
folder (the old shell view is now called Shell Folders), and in the Dark theme
the toolbars of PictView and File Comparator are readable and no light-grey
parts are left. Panel tabs are square by default; the rounded look is one
setting away.

- **A portable edition: Tandem Commander without installation, with everything in its own folder** (feature 428).
  - **Before:** Tandem Commander had to be installed and kept its settings in the Windows registry of the user; a copy unpacked elsewhere shared them with the installed program.
  - **Now:** every release also offers `tandemcommander-<version>-x64-portable.zip`. Unpack it anywhere you can write - a USB stick, a folder, a network share - and run `tandemcommander.exe`: it keeps nothing of its own in the registry - all settings, plug-in settings, histories and saved passwords are in the folder `settings` next to the program, so it can be carried to another PC by copying the folder. Paths to files inside the folder keep working when the drive letter changes. The title bar says `[portable]`, the icon carries a badge and the About box shows the settings folder with a link that opens it. The check for a new version tells you about a new release and opens its page; the portable edition never downloads or installs anything. Settings are saved so that an interruption never leaves them half-written, and the program also runs from a folder it cannot write to (it says so once and keeps no changes). Copies in different folders, and an installed Tandem Commander, run side by side without seeing each other.
  - **Limitation:** no Explorer integration - dragging or copying files out of an archive or an FTP / SFTP connection to Explorer is not available (copy or unpack them to a disk folder first); no jump list. Saved passwords travel with the folder: protect them with a master password if the folder can get lost (the program says so the first time a password is saved).
  - **For maintainers:** `build.cmd portable` builds the portable edition into `<Config>_x64_portable`, `build.cmd full release portable` also makes the ZIP, and **`build.cmd dist`** builds and signs the complete release - the installer and the portable ZIP - in one command. The plug-in interface is version 109 (`IsPortableEdition`, `GetUserDataFolderW`, `GetInstanceScopeSuffix`).
- **Dark theme: readable toolbar icons in PictView and File Comparator, no light-grey parts left** (feature 427, GitHub #25).
  - **Before:** in the Dark theme the toolbars of PictView and File Comparator kept their old icons with black outlines and dark blue arrows, nearly invisible on the dark strip; PictView's status bar stayed light grey with black icons, and File Comparator's toolbar strip, its list of differences, the strips under the toolbar, the scrollbars and the frames of the views stayed light grey or white.
  - **Now:** the old toolbar icons get the same dark adaptation as the program's own Classic icons - light outlines, lightened dark blues - also for disabled buttons; PictView's status bar is dark with light icons; File Comparator's toolbar strip, list of differences, strips, scrollbars and frames are dark. Everything follows a switch between the Default and the Dark theme while the windows are open.
  - **Limitation:** the toolbar icons are still the old pictures; the black checkbox labels reported on some Windows builds did not appear on Windows 11 and stay open.
- **The drive menu's Desktop opened a strange "fld:" view instead of the Desktop folder** (feature 425, GitHub #31).
  - **Before:** Alt+F1 / Alt+F2 had an item *Desktop* that belonged to the Folders plug-in: it opened the Windows shell namespace, where the items of the desktop are mixed with This PC, Libraries, Network and Control Panel, and the path line showed only `fld:`. A real folder opened there (Documents, a drive) stayed in that view, without the usual file operations.
  - **Now:** the Change Drive menu and the drive bar have a real *Desktop* item right after *Documents* (hot key `'`): it opens your Desktop folder as an ordinary disk folder, also a redirected one (OneDrive, a network share - reconnected as a typed path is); a new check box *Desktop* on Configuration > Change Drive Menu and Drive Bar hides it. The plug-in's item is called *Shell Folders* (hot key `-`), and a real folder opened inside it switches the panel to its disk path; This PC, Control Panel, Network, the Recycle Bin and folder shortcuts stay in the shell view.
  - **Limitation:** inside the shell view the path line still shows only `fld:`.
- **The Code Viewer and the Markdown Viewer showed their page shifted right and down, larger and cut off** (feature 424, GitHub #29).
  - **Before:** when the display scaling changed while Tandem Commander was running (in Settings, by docking or undocking a laptop, or through a remote-desktop session), the page of both viewers (F3 on a text or Markdown file) started far from the window's top-left corner, its text was larger and its right and bottom parts were cut off; on a second monitor with another scaling the viewers were drawn blurred.
  - **Now:** both viewers and the engine that draws their page follow the scaling of the monitor they are on: the page fills the window whatever the scaling was when the program started, a viewer moved to another monitor takes that monitor's size and sharpness, and the status bar and the dark menus follow. The rest of Tandem Commander keeps its behaviour.
  - **Limitation:** while an older version of Tandem Commander is running and has shown one of these viewers, the viewers of this version report that the engine is not available (and the other way round); close the older version first.
- **Panel tabs are square by default; the rounded look is one click away** (feature 423).
  - **Before:** the active tab had rounded top corners and rounded feet where it joined the Directory line, and in the default (light) theme the titles of the other tabs were a pale grey.
  - **Now:** the active tab is a plain rectangle that runs straight into the Directory line, and the highlight under the mouse is a rectangle too. *Configuration → Appearance → Tab style* switches between **Square** and **Rounded** (the previous look); the choice applies at once. In the light theme the titles of the inactive tabs are darker and easier to read.

## [0.3.0] — 2026-11-08

**Build 196.** Feature release. Tandem Commander can update itself: it
downloads the new version from GitHub, checks it and installs it with one
click - or at once, if you choose so - and starts again. Unpack no longer
deletes a disc image or archive whose files it did not all extract, and many
damaged disc images no longer crash or freeze the program. Toolbar, menu,
drive and plug-in icons share one modern style with dark variants, the old
icons one click away; panel tabs get a rounded look, can move to the other
panel and sit at the same height in the Dark theme. WSL distributions appear
in the Change Drive menu, Shift+F6 renames in place, and the reports made on
GitHub about sorting in Find, copying code in the Markdown Viewer, cut-off
mask hints and tab dragging are fixed.

- **Updates are installed right away, never when you close Tandem Commander** (feature 422).
  - **Before:** with *Install it automatically* the update was installed only when you closed the program, and the window about a new version offered *Install When I Close*; after a failed installation the program asked whether to install it when you close.
  - **Now:** with the setting *Install it automatically as soon as it is downloaded*, the update found by the check at start-up is installed at once: Tandem Commander closes, the update is installed with a progress window, and the program starts again. It waits only while something could be lost - a copy or search running, a Find window or a dialog open, text typed in the command line, another copy of the program running - and continues as soon as that has ended. Nothing is ever installed when you close the program; an update not installed while the program ran is installed at its next start. *Help → Check for New Version* and the About box always show the window with *Install Now* and never install on their own. If you cancel an installation or decline the administrator's permission, it is never started on its own again - the update is only offered, so you can always get back into the program.
  - **Limitation:** an installation for all users asks for an administrator's permission also when the automatic installation starts on its own.
- **The window about a new version lets you choose how updates are handled, and installs with one click** (feature 421).
  - **Before:** the choice *When a new version is found* was only on the General page of the configuration, and with *Notify me only* the window offered just *Download*, which opened the installer in your web browser.
  - **Now:** the window shows *When a new version is found* and changes the setting at once. With *Notify me only* it offers **Download & Install**: Tandem Commander downloads the installer itself, shows how much has arrived (*Cancel Download* stops it), checks it - the checksum GitHub published, the project's signature and the version - and installs the update; *Download* still opens it in your web browser. A copy that was not installed by the installer says that it cannot update itself and offers only the browser download.
- **Tandem Commander can update itself** (feature 420).
  - **Before:** the program only said that a newer version exists; the installer had to be downloaded
    in the browser and run by hand.
  - **Now:** Configuration > General > *When a new version is found* (also offered in the window about
    a new version): *Notify me only*, **Download it and offer installation** (the default), or *Install
    it automatically as soon as it is downloaded*. The installer is downloaded in the background from
    the project's GitHub release and checked (its checksum, its signature and the project's signing
    certificate) before it is offered or run. *Install Now* closes the program, installs the update and
    starts it again. An installation for all users asks for administrator rights (UAC). Nothing is
    downloaded on its own on a metered connection.
  - **Limitation:** a copy not installed by the installer (portable, unpacked) is only notified. An
    update whose installer was cancelled or failed is not installed again on its own - it is offered.
- **Dark theme: the panel tabs and the toolbar area now look the same as in the default theme** (feature 418).
  - **Before:** in the Dark theme the toolbar area had no frame and no lines between its rows, was 8 pixels lower,
    and the panel tabs sat higher with no line above them, so they looked lower than in the default theme; the
    toolbar grips were hidden, so the toolbars' contents started further left and the toolbars could not be
    moved.
  - **Now:** the Dark theme has the default theme's layout - the same frame and lines, drawn in dark colours, the
    tabs and everything below them at the same height, the toolbars' contents at the same place. The grips
    are shown in the Dark theme too, drawn dark, so the toolbars can be moved by them there as well.
- **Plug-in icons in the Fluent 2 style too** (feature 417).
  - **Before:** with the new Fluent 2 icons (feature 416) the plug-ins kept their old small bitmaps - blurred at
    larger display scaling, not adapted to the Dark theme, several plug-ins with only a generic plug icon and some
    with the same icon (FTP and SFTP; CodeView and MdView).
  - **Now:** every plug-in that comes with Tandem Commander has its own Fluent 2 icon, with a Dark variant, in the
    Plugins bar, the Plugins menu, View With, the Plugins Manager, the Change Drive menu and drive bars, the
    Disconnect dialog, and the tab and Directory line of a plug-in file system (the Folders file system keeps the
    icon of the folder it shows). Choosing **Classic** gives back exactly the old icons. Plug-ins from other
    authors keep their own icons; one without an icon gets the Fluent 2 default instead of the old plug. The
    setting in **Configuration > Appearance** is now called **Icon style**, since it governs all icons.
  - **Limitation:** the plug-ins' own windows and toolbars (PictView, DB Viewer, File Comparator, ...) keep their
    look.
- **Toolbar, menu and drive icons in one modern style - the old look one click away** (feature 416).
  - **Before:** the toolbar mixed Visual-Studio-style icons with 16-colour bitmaps (the whole Selection
    group, Shared Directories) and Windows icons (system folders, every drive on the drive bar); in the Dark
    theme the blue arrows and accents faded into the dark bar.
  - **Now:** the toolbars, menus, drive bar, Change Drive menu, the `..` symbol of the file list and the
    toolbars of the configuration lists use one icon set, "Fluent 2" (built on Microsoft Fluent UI System
    Icons, MIT licence, shipped with the program), with its own Dark variants. **Configuration > Appearance >
    Toolbar icons** shows a preview of each set; choosing **Classic** and OK switches back at once, without a
    restart, to exactly the icons of 0.2.0. A hand-made Dark icon that cannot be read no longer leaves an empty
    button.
  - **Limitation:** plug-in icons, cloud-service and WSL icons keep their own look; the button frames, the menu
    highlight and the F-key bar are unchanged.
- **A panel tab could not be dragged to the first place** (feature 413).
  - **Before:** a tab dragged to the left end of the tab strip stopped there and landed in the
    second place, in both panels; in the Dark theme the active tab of the inactive panel had
    almost the colour of the strip and the same colour as the path line under it, so the strip
    looked lower.
  - **Now:** a tab dragged to either end of the strip becomes the first or the last tab (of the
    tabs shown when not all fit). In the Dark theme the inactive panel's active tab is a lighter
    grey with a readable title, so it shows as a tab like in the default theme.
  - **Limitation:** the tab and the Dark theme's toolbar area keep their sizes - nothing was lower
    in pixels; the lighter tab no longer has its path line's colour.
- **An FTP panel did not show a change made through another name of its server** (feature 410).
  - **Before:** after an upload, rename or delete through one name of a server (`localhost`), a panel showing the same folder through another name (`127.0.0.1`) with the same user and port kept the old listing until Ctrl+R; a folder visited earlier was shown from the listing cache and a file viewed earlier showed its old copy.
  - **Now:** such a panel is listed again, and the cached listings and viewed files of the changed folder are dropped under every name with the same user and port. A panel whose connection has already closed is not reconnected for it; it lists the folder again at its next refresh.
  - **Limitation:** another user or another port of the same server is not treated as the same server here; a panel at a parent folder of the changed one is not refreshed.
- **The "mask hints" link was cut off in translated dialogs** (feature 409; GitHub #11). In
  Compare Directories and ten more dialogs (Select / Unselect files, Unpack, Convert, Copy/Move
  more options, Change filter, the Recycle Bin, Viewer, Unpackers and Archive associations
  configuration pages) and in the FTP configuration, the link under a mask field lost letters in
  most translations. It now has room to the left in every dialog, its right edge where it was;
  German, French and Spanish use shorter wordings, the Romanian text is corrected ("hints for
  masks"). On the Recycle Bin page the two lines under the mask field are 2 dialog units lower.
  Other clipped labels of the translations remain (tracked per language).
- **Markdown Viewer: no way to copy a code block but selecting it** (feature 408) - every
  code block now has a *Copy* control in its top-right corner (on hover, or Tab); a click or
  Enter puts the block's code on the clipboard exactly as written (tabs and line breaks
  kept, no highlighting), and a small notice at the viewer's bottom right shows what was
  copied. The viewer still runs no script. Limits: not on raw-HTML `<pre>` elements or in
  View Source; a document's own CSS rules such as `li > pre` no longer match code blocks.
  (GitHub #20)
- **Find: a second click on a result column did not reverse the sort order** (feature 407,
  GitHub #23). The Find window's results sorted every request ascending, so clicking the same
  column header again, View > Date or Ctrl+F5 seemed to do nothing, and no column showed how the
  list was sorted. Now the same column again reverses the order and another column starts
  ascending; the sorted column shows the sort arrow (also in the dark theme); directories stay
  before files in both directions, as in the panels; a new search forgets the sort. The Registry
  Editor's Find window sorts the same way. An Intersect or Subtract refused because of an invalid
  regular expression no longer empties the result list.
- **Registry Editor: a Move of an `HKEY_CLASSES_ROOT` key held by both the machine's and the user's classes left the machine's half** (feature 406).
  - **Before:** the Move copied the key and then deleted the source through `HKEY_CLASSES_ROOT`, which removes only the user's part; the machine's part stayed and was still shown, and the Move reported success - also without administrator rights.
  - **Now:** both parts are deleted by their real paths, the machine's first; without administrator rights the Move ends with "Unable to remove the original registry key." naming the machine's key, and nothing of the source is deleted. The machine's part is never deleted while it holds a value hidden by the user's value of the same name, or when it is a registry link - the same box with "The request is not supported."
  - **Limitation:** the refusal does not say why; a change of the user's part by another program between the copy and the delete is not seen.
- **A tab switch that asked a question left the tab strip dragging a tab** (feature 405, GitHub issue #22).
  - **Before:** clicking another panel tab when leaving the current one shows a question (the FTP plugin asking what to do with the connection) or an error box: the button's release went to that window, the strip kept waiting for a tab drag and held the mouse - the insert mark could follow the mouse, the next click was swallowed, and a press and move moved the tab where it was never meant to go.
  - **Now:** after such a switch no drag starts and the strip does not keep the mouse; a tab moves only while the button is held from the press to the release.
  - **Limitation:** a button held down through the question (answered with the keyboard) still drags the tab, as it is held from the press to the release.
- **Panel tabs looked like Windows 95, the X closed a tab on the press, and a tab could not go to the other panel** (feature 404).
  - **Before:** tabs were raised 3D boxes with jagged glyphs and no icons. A press on the X closed the tab at once, a drag showed only a thin insert mark, and the only way to show a tab in the other panel was to open the location again there.
  - **Now:**
    - The strip has the rounded Windows 11 look with an icon per tab: drive, folder, archive or plug-in.
    - A dragged tab follows the mouse while the others slide aside, and Esc puts them back.
    - The X closes the tab only when the button is released over it.
    - The tab menu adds *Move to Other Panel* and *New Tab as Other Panel*.
  - **Limitation:**
    - The strip is 8 px taller (about half a list row less).
    - A tab restored at start-up that is inside an archive shows a folder icon until it is first shown.
    - The classic look is not kept as an option.
- **A damaged disc image could end the program with an "Insufficient memory" box** (feature 403) - an
  ISO 9660 (also Joliet or UDF-hybrid) image one of whose folders claimed a length of 2 GiB or more made
  the ISO plug-in ask for an impossible amount of memory; both Abort and Ignore in the box ended Tandem
  Commander. Now such a folder, one larger than 256 MiB, one running past the end of the image, or
  nested folders whose buffers together would pass 256 MiB, is a folder that cannot be read: one "Error
  reading directory structure" message, the rest of the image is listed and extracted, and Unpack with
  "Delete archive after unpacking" keeps the image. Limit: a folder below the root gets at most 256 MiB
  less the folders above it - far beyond any real disc.
- **A damaged Xbox disc image no longer lists names made of bytes that are not in the image** (feature 402).
  - **Before:** when a folder of an Xbox (XDVDFS) image ended inside the name of its last entry, the ISO
    plug-in read the rest of the name from the program's memory: the file was listed and extracted under
    a garbled name, nothing was reported, and Unpack with "Delete archive after unpacking" deleted the
    image.
  - **Now:** such an entry is treated as a damaged record: the error "Error reading directory structure"
    is shown once, the entries before it and the rest of the image are still listed and extracted, and
    the image is kept.
  - **Limitation:** the rest of that folder after the damaged entry is not listed.
- **A disc image whose two folders name one directory with different lengths lists both** (feature 401).
  - **Before:** in a crafted or damaged ISO 9660 image where two folder records point to the same
    directory with different lengths, the second folder was shown empty without any message, and a
    whole Unpack with "Delete archive after unpacking" deleted the image although the files of the
    longer folder were never extracted.
  - **Now:** each folder lists the files its own record covers and Unpack extracts all of them; a
    crafted folder that points back to itself with another length still opens at once.
  - **Limitation:** an image made of many such records opens slowly; two folders with the same
    start and the same length still list the second one empty.
- **A disc image with a folder that cannot be read lists its later folders** (feature 400).
  - **Before:** when the ISO plug-in could not read one folder of an ISO 9660, UDF or Xbox image
    (its directory past the end of the image, a damaged record), every later folder of that image
    was shown empty - its files could not be viewed or extracted, although they were readable.
  - **Now:** every folder that can be read is listed, before and after the damaged one; the error
    box is shown once per listing (not once per damaged folder), and a whole Unpack with "Delete
    archive after unpacking" still keeps such an image. A crafted image whose folders point back
    to themselves opens at once; an image whose two folders name one directory lists the second
    one empty and is kept by such an Unpack.
  - **Limitation:** the rest of a damaged folder itself is not listed; out of memory still ends
    the listing of later folders.
- **Adding files to or deleting files from a ZIP archive reached through a symbolic link failed
  with "Cannot replace original archive with temporary working file"** (feature 399). The ZIP
  plug-in now updates the archive the link leads to and the link stays a link; the temporary file
  is made next to the real archive. Choosing Overwrite in Pack for a link name still replaces the
  link itself.
- **The viewer's Find showed a selected word with accented letters as garbage and could not find it** (feature 398).
  - **Before:** with text selected in the internal viewer, Find was pre-filled with the selection's raw bytes read in the system code page: in a UTF-8 file `café` appeared as `cafĂ©` and Find answered "Cannot find the string"; a longer selection with such letters, Chinese letters or an emoji was refused with "The path specified is too long." although nothing was typed.
  - **Now:** the Find field shows the selection as the viewer shows it, and a selected word of a UTF-8 file is found. A selection longer than the field holds (200 characters, or 200 bytes in UTF-8) is shortened to its beginning, at a whole letter, before it is shown.
  - **Limitation:** in a file the viewer shows in a code page (not UTF-8), a word with accented letters is shown correctly in the field but still not found by Find (use Hex search); this is recorded for a later fix.
- **Hex search turned letters outside the system code page into question marks** (feature 397).
  With *Hex* ticked, Find's *Containing* field and the viewer's *Find* field changed quoted
  letters the system code page does not have (Chinese, Japanese, Greek on a Czech system, …) into
  `?` at the first key typed, and the search then looked for `?` bytes. The letters now stay as
  typed and are searched as their UTF-8 bytes; the help with spacing hex digits works as before.
  Limitation: a quoted text longer than 200 bytes in UTF-8 (about 67 Chinese letters) is refused
  at OK, as every Find text is since feature 311.
- **A TAR member whose name contains `..` was unpacked into a wrong folder, possibly over another file** (feature 396).
  - **Before:** a TAR, cpio or rpm archive member stored under a name such as `sub/../a.txt`
    (rare - GNU tar does not write such names) was listed and unpacked as `s\a.txt`: the first
    letter of the dropped folder survived as a folder of its own. When the archive also held a
    file `s/a.txt`, Unpack asked to overwrite it and with Yes replaced it with the other file's
    data.
  - **Now:** `..` removes the whole folder before it and never leads above the archive's root -
    `sub/../a.txt` is listed and unpacked as `a.txt`, `../../empty` as `empty`. Names without
    `..` are unchanged.
  - **Limitation:** a name resolved this way can be the same as another member's name (`a.txt`
    and `sub/../a.txt`); Unpack then asks to overwrite, as for two members stored under one name.
    A hard link whose target name contains `..` is still reported, not extracted.
- **Unpack deleted an archive whose file was stored under the name "." without a word** (feature 395).
  - **Before:** a TAR, cpio or rpm archive that stored a file's data only under a name such as `.`,
    `./` or an empty name (crafted archives) was unpacked without that file and without a
    message; with "Delete archive after unpacking" the archive - the only copy of the data - was
    deleted.
  - **Now:** a whole Unpack reports such a file ("The filename, directory name, or volume label
    syntax is incorrect" with the name in quotes), extracts the rest and keeps the archive. A
    `.` folder (as `find . | cpio -o` writes it), an empty file, and a file whose data another
    name of it receives stay silent as before.
  - **Limitation:** two different files of an old-format (odc / binary) cpio that share a
    truncated inode number count as one; the byte-swapped binary cpio format is not recognised
    at all.
- **A cpio or rpm file whose data was stored under the name "." was extracted empty** (feature 394).
  - **Before:** when a newc / crc cpio archive or an rpm stored a hard-linked file's data with a
    name such as `.` or `./`, unpacking wrote the file's other names as empty files and reported
    success - with "Delete archive after unpacking" the archive, the only copy of the data, was
    deleted.
  - **Now:** the other names get the data; when the data comes before them in the archive they
    are reported and the archive is kept; data of such a member that fails its crc checksum is
    refused.
  - **Limitation:** a file stored only under such a name (no other name) is still skipped
    without a message (crafted archives only).
- **A cpio archive or rpm package with a member name that is too long for the panel could not be opened at all** (feature 393).
  - **Before:** a cpio archive or rpm package holding a member whose name no file system takes (for example 300 Chinese characters), whose folders are nested deeper than the panel can show, or with a folder named by more than 255 bytes inside another folder, refused to open with "Internal error: file data structure corrupted." - none of its other files could be reached.
  - **Now:** such a member is left out of the listing and named once by the system's "file name too long" message with its whole path, as a TAR member has been since 0.2.0; every other member lists and extracts. Unpack (Alt+F9) extracts everything a file system takes, also the deep members, and keeps the archive when it was asked for a member it cannot write.
  - **Limitation:** when the too-long name is the one that carries a hard-linked file's data and it comes first, the file's other names are reported instead of extracted (the archive is kept).
- **A refused Change Filter edit no longer changes the panel's filter** (feature 392).
  - **Before:** after "File mask is syntactically incorrect." and Cancel, the panel went on listing by the refused text (for example only `*.txt` files after typing `*.txt|`) until the filter dialog was opened again, and a tab's filter longer than 259 bytes was cut to its first 259 bytes.
  - **Now:** a refused edit leaves the panel's filter exactly as it was - whole, and the panel lists by it.
  - **Limitation:** a filter longer than 259 bytes still cannot be switched off with "Don't use filter" without shortening the text first.
- **Registry Editor: Copy and Find no longer go round in circles through a registry link** (feature 391).
  - **Before:** copying a key whose subkeys held a registry link pointing back at the key itself, at a key above it, or at the key the copy was being written into, copied the same keys over and over - a chain about 28 keys deep was written into the target before an error "Unable to open a registry key. (87)" stopped it. Find listed the same key up to 28 times and ended with the same error.
  - **Now:** each key is copied and found once. Copy shows "Can't copy a key to itself." for the link that leads back (OK skips it and the copy goes on, Cancel stops); Find simply does not go through such a link again. A link pointing anywhere else is followed as before.
  - **Limitation:** the message has no *Skip All*; registry links are made only by special tools, so most users never meet one.
- **Registry Editor: moving a key from HKEY_CLASSES_ROOT into the user's Classes key did nothing** (feature 390).
  - **Before:** moving (F6) a key that HKEY_CLASSES_ROOT shows only from the machine's settings into \HKEY_CURRENT_USER\Software\Classes\ made a copy for the user and then deleted that copy again instead of the original. No message appeared and nothing changed, although the move seemed to succeed.
  - **Now:** after the copy, the original is deleted where it really is (HKEY_LOCAL_MACHINE\Software\Classes). Without administrator rights Windows refuses that, and "Unable to remove the original registry key." says so; the user's copy stays. With administrator rights the key is moved.
  - **Limitation:** a key that exists for both the machine and the user is still removed only from the user's part when moved elsewhere.
- **The User Menu's names to compare and the Change Icon file were cut at 259 bytes** (feature 389).
  - **Before:** a full name to compare whose UTF-8 form was longer than 259 bytes (about 87 or more Chinese, Japanese or Korean letters in a short folder) was cut silently, and the User Menu command was started with another name. In Configuration > User Menu > Change Icon, such a file name was read in a code-page form: the program said it could not find the file, put SHELL32.DLL into the field and stored it as the item's icon; a name of 258 or 259 bytes was stored but lost at the next start ("Error Loading Configuration").
  - **Now:** both dialogs say "The path specified is too long.", stay open and keep the whole text in the field; nothing is started or stored. Change Icon also refuses to list icons for such a name.
  - **Limitation:** the limit stays 259 bytes, for Change Icon including the icon number the item stores (e.g. ",9"); a shorter path is the workaround.
- **The Batch Renamer's "Include subdirectories" renamed files inside junctions and folder links** (feature 388).
  - **Before:** with "Include subdirectories" the Renamer read every folder below the selection, also a junction or a directory symbolic link: the files of the folder the link points to - possibly outside what you selected - were offered and renamed, a link pointing back up listed the same files once per level until a "too long path name" box dropped the listing, and a selected junction listed its target's files.
  - **Now:** a junction, directory symbolic link or volume mount point is never entered; it is listed as an item of its own (its name matched against the mask as a selected folder's) and a rename changes only the link's name. Plain folders, cloud (OneDrive) placeholders and deduplicated folders are read as before.
  - **Limitation:** links below the selected folder are listed and renamed by the rule while plain subfolders are not; whether they should rather be skipped is an open decision.
- **Registry Editor: View (F3) of a text value showed a cut text with a garbage character on
  a UTF-8 or East Asian ANSI code page** (feature 387). A REG_SZ, REG_EXPAND_SZ or REG_MULTI_SZ
  value with a letter outside ASCII is now written to the viewer whole; a text that cannot be
  converted to the code page is shown as stored instead of as stale bytes, and a failed write
  of the viewer's temporary file is reported. On single-byte code pages nothing changes
  (letters the code page lacks still show as `?`).
- **The Documents drive could open another folder when the Documents folder has a long name in letters that need several bytes** (feature 386).
  - **Before:** with a Documents folder whose path needs more than 259 bytes inside the program (for example a folder named with 90 Chinese letters), the Documents button of the drive bar, *Documents* in the Alt+F1 / Alt+F2 menu and Ctrl+; opened the folder whose name is the first part of the real one - another folder, without a message; with a still longer one (about 520 bytes) they opened the Desktop. The "If the path is inaccessible, go to Documents" rescue path also went to the shortened folder.
  - **Now:** the Documents folder is opened whole. The rescue path, which can hold only 259 bytes, no longer goes to another folder: for such a Documents folder it goes to the root of the Windows drive.
  - **Limitation:** a Documents folder whose path is 260 characters or longer still opens the Desktop.
- **FTP: an upload into one server folder could replace a file without asking because another
  folder's listing was used** (feature 385). On a server with case-insensitive paths (Windows,
  NetWare, OS/2, VMS, MVS, z/VM, Tandem, AS/400), folder names with letters outside ASCII were
  compared by a code-page byte table: on code page 1250 the folders `Č` and `Ĝ` counted as one, so
  an upload into `/Ĝ` while an upload into `/Č` was still open could store over an existing file
  without the overwrite question; `Č` and `č` counted as two folders. Folder names are now compared
  the way Windows compares file names; ASCII names behave as before. Not verified on a real VMS or
  AS/400 server.
- **An FTP file on an IBM z/VM server that lists names in the Windows code page was shown, deleted
  and downloaded under another name when both its name and its file type had letters outside
  ASCII** (feature 384).
  - **Before:** `nameč.extč` was shown as `nameÄŤ.extč`. Delete, download and rename asked the
    server for a file it did not have.
  - **Now:** the name is built from the bytes the server listed and read once, so it is shown and
    addressed as the server has it. This also covers a server that lists both UTF-8 and code-page
    names, and the other server types whose listing rules join parts of a line.
  - **Limitation:** checked against a test server that lists in the z/VM form, not a real z/VM
    system.
- **Copying or moving files into an archive folder typed in another case put them into a new folder beside it** (feature 383).
  - **Before:** F5 or F6 from a disk panel with the target typed as `<archive>\DOCS\` while the archive holds the folder `Docs` packed the files into a new folder `DOCS` beside `Docs` (7z and ZIP); deeper paths (`\dOCS\sUB\`) and a new sub-folder (`\DOCS\New\`) did the same.
  - **Now:** the typed folder is spelled as the archive spells it before packing, so the files land in `Docs` (a new sub-folder keeps the name you typed). An exact name always wins, two folders that differ only in case are never guessed, and a different letter that only looks alike to the old comparison (`Č` against `Ĝ`) is never taken for the existing folder.
  - **Limitation:** a case difference of a non-ASCII letter (`Č` typed, `č` in the archive) still makes a second folder; when no panel shows the archive, it is listed once more before packing.
- **A folder of an archive typed in another case opened the archive's root when another folder held names differing only in case** (feature 382).
  - **Before:** opening `archive.tar\DOCS` (command line, Change Directory, a hot path) for the folder `Docs` of a TAR or 7z archive in which some other folder holds two names that differ only in case (`X\a.txt` and `X\A.txt`) showed the archive's root without a message; Select All and Copy (F5) then copied the whole root.
  - **Now:** the folder opens under the archive's own spelling (`archive.tar\Docs`, also deeper paths such as `dOCS\SUB`) when exactly one folder of that name exists ignoring case; an exactly typed name always wins, and a file with the typed name stays focused as before.
  - **Limitation:** when the typed name fits two folders that differ only in case (`Docs` and `DOCS`, typed `docs`), the archive's root is still shown without a message (recorded for a later fix).
- **A cabinet with a name holding an unpaired surrogate could not be opened** (feature 381). A `.cab`
  archive one of whose files was stored with a UTF-8 name containing an unpaired surrogate - a name
  Windows allows - could not be opened or unpacked at all, not even its other files, and nothing
  said why. Such a name is now listed and extracted under exactly that name. A name that is not
  valid UTF-8 at all is still refused, which still fails the cabinet without a message (to be fixed
  separately).
- **Registry Editor: a too long relative path went to another key** (feature 380). In a deep
  registry key, typing a path relative to it (Change Directory or `cd`) whose full path is over
  259 bytes of UTF-8 sent the panel, without a message, to the path cut at 259 bytes - possibly
  another existing key. The Registry Editor now refuses it with "too long path name" and the panel
  stays; the name focused after a rename and the Find window's Focus are never cut either. Limit:
  under a key deeper than 259 bytes relative paths are refused (type the whole path).
- **A damaged UDF disc image could make the ISO plug-in read past its buffer** (feature 378).
  - **Before:** a UDF disc image whose volume descriptor declared more partition maps than it holds (or a
    map of length 0) was opened as if it were valid: the plug-in read past the descriptor it had read and, with
    a map length of 0, could record billions of partition maps; such an image unpacked whatever the bytes past
    the descriptor happened to give and "Delete archive after unpacking" deleted it.
  - **Now:** the partition maps are read only inside the descriptor and its declared map table; a descriptor
    whose maps do not fit is refused with "Error reading directory structure at sector #..." - a UDF-only image
    does not open, an ISO 9660 + UDF image lists its ISO 9660 part, and a whole unpack keeps the image.
  - **Limitation:** checked with images written by Windows' IMAPI2FS; an image whose first volume descriptor
    is damaged is refused even when a later copy would be valid.
- **A UDF 2.50 disc image written by Windows did not open in the ISO plug-in** (feature 377).
  - **Before:** an image of UDF revision 2.50 (the revision of Blu-ray discs) written by Windows' own image writer showed "Cannot read sector #00000000." and "Error reading directory structure ... Incomplete content of ISO image." and listed no file; nothing could be extracted (the image was kept).
  - **Now:** it lists and unpacks like the same files written as UDF 2.01, and Unpack with "Delete archive after unpacking" deletes it once everything is extracted.
  - **Limitation:** tested with images written by Windows only; no real Blu-ray disc image was available.
- **Opening a folder found by quick search briefly showed the whole parent folder** (feature 376).
  - **Before:** when quick search showed only the matching items and you opened a matching folder (Enter, double click, Ctrl+PageDown), the panel first drew every item of the current folder on a plain background and only then the opened folder; with a large or slow folder the unfiltered list stayed visible for a moment.
  - **Now:** the panel goes from the search view straight to the opened folder. Going back up still puts the cursor on the folder you opened.
  - **Limitation:** other ways of leaving a folder while quick search is on (choosing a drive, Back/Forward, Change Directory, a hot path) can still show the unfiltered folder for a moment.
- **Switching back to the program paused it for a moment while another program kept the clipboard open** (feature 375).
  - **Before:** every time you switched back to Tandem Commander while another program held the clipboard open (a clipboard manager, remote-desktop clipboard sharing, a program that hangs), the window stopped responding for about 0.15 s while the program waited to check whether there was something to paste.
  - **Now:** the program checks the clipboard once without waiting and looks again every half second for up to 5 seconds; menus that offer Paste look again when they open. Paste becomes available as soon as the other program releases the clipboard.
  - **Limitation:** while the clipboard stays busy, Paste is not offered (as before); it may take up to half a second after the clipboard is released before the Paste toolbar button becomes enabled.
- **The Change Drive menu and the drive bar had no way to the WSL Linux file systems** (feature 374).
  - **Before:** to open a WSL distribution the user had to type `\\wsl.localhost\<distribution>` in Change Directory.
  - **Now:** on a computer with WSL, Alt+F1 / Alt+F2 list `Linux - <distribution>` for every installed distribution (with the Linux penguin), and the drive bar has a penguin button - a drop-down when there are several distributions; choosing one opens `\\wsl.localhost\<distribution>`. The new check box *Linux Distributions (WSL)* on the *Change Drive Menu and Drive Bar* configuration page hides them. Building the menu does not start WSL.
  - **Limitation:** the settings import from Altap Salamander / Open Salamander does not set the new option (those programs never had it); a distribution installed while the program runs appears on the drive bar after the next Alt+F1.
- **`\\wsl.localhost` offers the WSL distributions** (feature 373).
  - **Before:** typing `\\wsl.localhost`, `\\wsl.localhost\` or `\\wsl$` in Change Directory, or going up (Backspace, `..`) from `\\wsl.localhost\Ubuntu`, showed "(53) The network path was not found" instead of the list of shared folders that other servers offer.
  - **Now:** the list shows the WSL distributions; picking one opens `\\wsl.localhost\<distribution>` (or `\\wsl$\<distribution>`). Other network places that are not Windows file servers but answer the same way through Windows get their list too. A server that does not exist still shows one error, after the same wait as before.
  - **Limitation:** measured with the Windows WebDAV client service stopped; with it running, a server that does not exist may take longer to report - the wait window's Esc / Close still end the wait.
- **Switching back to the program no longer freezes it with a WSL folder in a panel** (feature 372).
  - **Before:** with a WSL folder (`\\wsl.localhost\Ubuntu`) or another network folder without change notification in a panel, every switch back to Tandem Commander stopped it for about half a second with the busy cursor; after the WSL distribution had stopped, the first switch back froze it for about two seconds.
  - **Now:** the window answers at once; the folder is checked in the background and the panel is refreshed as before (new and removed items appear, a folder deleted meanwhile is left).
  - **Limitation:** a short pause (~0.15 s) of every switch back, also with local folders, remains (the check of the clipboard for the paste commands); for a network folder that does not answer, the "press ESC to go to a fixed drive" window no longer appears - the panel keeps its listing until the folder answers.
- **The information about a Nero disc image (.nrg) stopped the program or showed wrong sessions** (feature 370).
  - **Before:** viewing a Nero image (F3) whose session information covers fewer tracks than the image
    holds - or that has none - read past the end of that information: the information showed an
    arbitrary track count, and a test build stopped. A session count of 2^31 or more was shown as -1 and
    hid the later sessions; a session of 0 tracks was shown with the next session's tracks.
  - **Now:** every session the image declares is shown with the tracks it really holds, and the tracks no
    session covers are listed under "Tracks not in any session".
  - **Limits:** a damaged image that declares very many sessions shows each of them, also the empty ones.
- **A damaged session table in a Nero disc image (.nrg) lost a session's files** (feature 369).
  - **Before:** when a Nero image's session information block had an unexpected size (damaged, or written
    by another tool), the rest of its track table was read from the wrong place: unpacking gave only the
    first session's files with the message "Unknown track type.", and the other session's files were not
    extracted.
  - **Now:** such a block is ignored and the rest of the table is read from its proper place. The image is
    listed from what remains, and "Delete archive after unpacking" keeps the image because its listing is
    known to be incomplete. Other blocks whose size does not match their contents no longer shift the
    table either.
  - **Limits:** with the block ignored, fewer sessions are listed, so some files may not be shown (no
    message names them). A block whose size runs past the end of the file still ends the table, and the
    image is then opened as a plain image (kept after unpacking).
- **A file of 4 GiB or more in a disc image was extracted as a small fragment** (feature 368).
  - **Before:** an ISO 9660 image that stores a file in several parts (every file of 4 GiB or more on a DVD or
    Blu-ray image made by xorriso, mkisofs, ImgBurn and others) showed the file once per part, and unpacking or
    copying it left only one part - for example 5,048 bytes of a 4 GiB file - after "Confirm File Overwrite"
    questions; the image was kept.
  - **Now:** such a file is listed once with its whole size and extracted whole, its parts joined in order.
  - **Limits:** when the image's directory lacks the file's last part, the file is left out with the message
    "Error reading directory structure" and "Delete archive after unpacking" keeps the image; the same happens to
    such a file on a raw CD image of Mode 2 sectors.
- **Video files in Form 2 sectors without the disc's Form 2 mark were extracted cut** (feature 367).
  - **Before:** a Video CD-like disc image whose video file was stored in Mode 2 Form 2 sectors but not marked
    as such in its directory record (no CD-XA record, mixed Form 1 + Form 2 attributes, or a Form 1 first
    sector) extracted that file with only 2048 of every 2324 bytes of each sector, without a message, and
    "Delete archive after unpacking" then deleted the image that held the full video.
  - **Now:** each sector of such a file is read as its own header says - 2324 bytes of a Form 2 sector, 2048
    of a Form 1 sector - and the file is listed with that size; the image is deleted only when every stream
    was extracted whole.
  - **Limits:** a sector whose header is damaged is read with 2048 bytes (the image is then kept when
    "Delete archive after unpacking" is on); such files are read in full each time the image is listed.
- **Video CD and SVCD video files extracted from a disc image were cut** (feature 366).
  - **Before:** the video files of a Video CD / SVCD image (`MPEGAV/AVSEQnn.DAT`, `MPEG2/AVSEQnn.MPG`) were
    extracted with only 2048 of every 2324 bytes of each sector - about 12 % of the video lost without a
    message - and "Delete archive after unpacking" then deleted the image that held the full video.
  - **Now:** files the disc marks as Mode 2 Form 2 are listed and extracted with all 2324 bytes of every
    sector: an SVCD's video file equals the MPEG it was made from, a Video CD's holds it whole between the
    disc's empty margins.
  - **Limitation:** a file stored in Form 2 sectors without that mark (a damaged or unusual directory entry)
    is still extracted as before; an `.iso` made of a Video CD holds only 2048 bytes a sector.
- **A Nero (.nrg) or CloneCD (.img) disc image of several sessions was listed without its second session, and a file could be extracted with the wrong content** (feature 365).
  - **Before:** in a Nero image burnt track-at-once, a raw (2352-byte) or Mode 2 data track was read with the wrong sector size, and an image with an ETN2 track table read only its first track entry, from the wrong place on the disc - the second session was not listed, and a file of the first session could be extracted with bytes of the second. A CloneCD image whose track positions count from the start of the disc was read as one session. "Delete archive after unpacking" kept these images, so nothing was deleted.
  - **Now:** the sector size follows the track's mode, every track entry of the table is read with its own mode, start, end and disc position, and a CloneCD image is split into sessions by its table of contents - every session is listed and extracted with the right content. A table that cannot be read consistently keeps the image after a whole unpack. Nero images of the oldest format (v1) and tracks stored with subchannel data are not yet read this way.
- **A UDF disc image with a folder stored in several pieces was listed cut, and Unpack with "Delete archive after unpacking" deleted the image** (feature 364).
  - **Before:** the ISO plug-in read a UDF folder only up to its first piece (extent). On fragmented rewritable or packet-written media the folder's later files were not listed, and a whole Unpack (Alt+F9) with "Delete archive after unpacking" extracted only part of the tree and deleted the image. A folder whose piece was shorter than the folder's declared size was read short the same way.
  - **Now:** every piece of a folder is read in order, so all its files are listed and extracted. A folder that still cannot be read whole (a piece not recorded on the disc, a list of pieces continued elsewhere, more than 32 pieces, pieces shorter than the folder's size) lists what can be read and marks the listing incomplete, so a whole Unpack keeps the image. Folders in one piece are read exactly as before.
- **A damaged UDF disc image could make the ISO plug-in read past its buffer, list made-up `_` entries, and Unpack with "Delete archive after unpacking" deleted the image** (feature 363).
  - **Before:** a file identifier in a UDF folder says how long its "implementation use" field and its name are, and the ISO plug-in believed it. With a damaged length (up to 64 KB) the name was read from memory past the folder data the plug-in holds; it came out empty and the entry was listed as `_` (a folder `_`, an empty file `_`), the listing went on without a mark, and a whole Unpack (Alt+F9) with "Delete archive after unpacking" extracted a wrong tree and deleted the image.
  - **Now:** such an identifier is refused like an identifier with an invalid tag: "Invalid UDF Tag ID." is shown, the rest of that folder is not read, the listing is marked incomplete, and a whole Unpack extracts everything readable and keeps the image. Valid images list and unpack exactly as before.
  - **Limitation:** an identifier longer than UDF allows but still inside the read data is read as before. Not tried with an image damaged by a real medium.
- **A damaged UDF disc image could be deleted by Unpack although a folder of it was not extracted** (feature 362).
  - **Before:** a UDF folder whose entry describes no folder data (no allocation descriptors, or a first extent too
    short to hold even the folder's link to its parent) was listed as an empty folder without any warning; the
    root such a folder showed an empty UDF part. Unpack of the whole image with "Delete archive after unpacking"
    extracted the rest and deleted the image - the folder's files were lost.
  - **Now:** such a folder is treated as unreadable: a sub-folder is still listed empty, but the listing is
    incomplete, so the unpack reports failure and the image is kept; a damaged root shows "Bad root ICB. Cannot
    read directory structure." Intact images, real empty folders and empty volumes list and unpack as before.
  - **Limitation:** a folder stored in more than one piece on the disc, or whose only piece is shorter than its
    recorded size, is still read only partly (recorded for a later fix).
- **ISO plug-in: a damaged UDF disc image no longer makes Tandem Commander stop answering** (feature 361). A UDF
  folder or file entry that declared a reserved allocation-descriptor type made the program hang while the image
  was opened or unpacked, and an entry whose descriptor area reached past its sector was read past the buffer (a
  crash with a bug report). Such an entry is now treated as unreadable: a damaged root folder shows "Bad root
  ICB", a damaged sub-folder is left empty and the listing is marked incomplete, a damaged file is not extracted
  ("cannot be extracted") - and Unpack with "Delete archive after unpacking" keeps the image. An entry whose
  descriptor area is not a whole number of descriptors is refused too.
- **A damaged UDF disc image of a CD-R / DVD-R / BD-R could corrupt memory in the ISO plug-in** (feature 360).
  - **Before:** an image whose virtual allocation table (VAT) entry claimed more table data than the file's
    length, a descriptor area longer than its sector, a reserved descriptor type or a length over 4 GB made the
    plug-in write past its table buffer while the image was listed or unpacked - a crash, or memory corrupted
    without notice.
  - **Now:** such an entry is not taken as the table: the volume does not open ("Missing virtual allocation
    table."), nothing is extracted, and "Delete archive after unpacking" keeps the image.
  - **Limitation:** a table whose descriptors cover less than its length is still read (its tail is not
    defined); other damaged UDF file entries are a separate fix.
- **A cut UDF disc image of a CD-R / DVD-R could make Tandem Commander stop answering** (feature 359). A disc
  image of a sequentially written UDF disc (with a virtual allocation table) that was cut short - for example a
  raw 2352-byte-sector dump of an interrupted download - could make the program hang for ever when opened or
  unpacked, so it had to be ended and other work in it was lost. Now the image does not open: the ISO plug-in
  shows "Error reading virtual allocation table" (or "Missing virtual allocation table." when the cut file holds
  part of the volume without its table), and the image is kept. Limitation: a raw 2352-byte dump of a whole
  such disc still does not open.
- **Opening or unpacking certain CD-R / DVD-R / BD-R disc images closed Tandem Commander** (feature 358).
  - **Before:** a UDF disc image of a sequentially written disc (CD-R, DVD-R or BD-R written in UDF, for example
    with mkudffs or by packet writing) whose file held more than the disc's volume - data or empty sectors after
    it - showed "Missing virtual allocation table." and then Tandem Commander closed ("A problem has occurred,
    forcing Tandem Commander to close"), on Enter and on Unpack (Alt+F9).
  - **Now:** the message is shown and the image does not open; Tandem Commander keeps running, and a whole
    Unpack with "Delete archive after unpacking" keeps the image. A disc image that also has an ISO 9660 part
    lists that part and is kept by such an unpack. Images that end with their table open as before.
  - **Limitation:** an image whose table is in the file but followed by other data still does not open.
- **Unpack could delete an old-format disc image (Easy CD Creator, WinOnCD, Roxio, NTI, CIF, PDI) together with its second session** (feature 357).
  - **Before:** a disc image in one of the older formats the ISO plug-in recognises without a cue sheet - Easy CD Creator, WinOnCD / Roxio `.c2d`, `.cif`, NTI `.ncd`, `.pdi`, Nero images without their footer, 2336- and 2332-byte sector images - showed only the files of its first session. When it held a second session, a whole Unpack (Alt+F9) with "Delete archive after unpacking" deleted the image, and the second session's files were lost.
  - **Now:** a whole Unpack extracts what is listed and keeps the image when data lies past the listed volume (as features 354 and 355 do for cooked and raw images). A one-session image of those formats unpacks and is deleted as before.
  - **Limitation:**
    - No message says why the image was kept.
    - An image of those formats that ends with more than 16 sectors of other data after its volume is now kept too.
    - Only the first session is listed.
    - Checked with crafted images, not with real images of those formats.
- **Unpack could delete a UDF-only disc image together with a second image or other data stored after it** (feature 356).
  - **Before:** a disc image with only a UDF file system (as Windows writes images, as Blu-ray discs are made) showed only the files of its first volume. When the file held another image or other data after that volume, a whole Unpack (Alt+F9) with "Delete archive after unpacking" deleted the image, and the data after the volume was lost.
  - **Now:** a whole Unpack extracts what is listed and keeps the image when data lies past the UDF volume, or when where the volume ends cannot be read. A plain UDF image - one that ends where its volume ends, as Windows' image writer, mkudffs and disc authoring tools write them - unpacks and is deleted as before.
  - **Limitation:**
    - No message says why the image was kept.
    - A UDF image followed by many empty sectors, and UDF images with blocks smaller than 2048 bytes, are now kept too.
    - Up to 16 sectors after the volume are still not checked.
    - Checked with images written by Windows and by mkudffs, not with a real Blu-ray disc image.
- **Unpack could delete a raw multi-session disc image not named `.img`, losing all but its first session** (feature 355).
  - **Before:** a raw disc image with a second session after the first showed only the first session's files. Examples: a `.bin` without its `.cue`, an Alcohol 120% `.mdf`, a raw dump named `.iso`. A whole Unpack (Alt+F9) with "Delete archive after unpacking" then deleted the image, and the later session's files were lost.
  - **Now:** a whole Unpack extracts what is listed and keeps the image in these cases:
    - it holds data past the volume it lists (more than a few sectors that are not empty);
    - its volume's size does not fit the file.
  - A raw one-session image unpacks and is deleted as before, also when it ends with an empty post-gap.
  - **Limitation:**
    - No message says why the image was kept.
    - A `.bin` of a data + audio disc without its `.cue` is now kept too, because its audio tracks are not listed.
    - The later sessions are still not listed.
    - Images in some other formats (for example Easy CD Creator images) can still be deleted; this is recorded for a later fix.
    - Checked with crafted images only.
- **Unpack could delete a multi-session disc image of 2048-byte sectors, losing all but its first session** (feature 354).
  - **Before:** a disc image of 2048-byte sectors (`.iso`, or an `.img` without a `.ccd`) holding a second session after the first - for example a copy of a multi-session CD - showed only the first session's files; a whole Unpack (Alt+F9) with "Delete archive after unpacking" then deleted the image, and the later session's files were lost.
  - **Now:** when such an image holds data past the volume it lists (more than a few sectors, not just zero padding), or its volume's size does not fit the file, a whole Unpack extracts what is listed and keeps the image. A plain one-volume `.iso` - also one padded with zeros, as xorriso writes it - unpacks and is deleted as before.
  - **Limitation:** no message says why the image was kept. Installation images with an appended partition (Ubuntu ISOs since 20.10, for example) are now kept too, because their partition is not listed. The later sessions are still not listed. A UDF-only image, and a raw (2352-byte) multi-session image not named `.img`, can still be deleted (recorded for later fixes). Checked with crafted images only.
- **Unpack could delete a CloneCD disc image whose `.ccd` file was missing, losing all but its first session** (feature 353).
  - **Before:** a CloneCD image (`.img`) without its `.ccd` file beside it was shown after the message "Missing .CCD file. Displayed image could be incomplete." with only its first session's files; a whole Unpack (Alt+F9) with "Delete archive after unpacking" then deleted the image, and the files of the later sessions were lost.
  - **Now:** when such an image holds more data past the first session than the listing shows (or its first volume's size does not fit the file), a whole Unpack extracts what is listed and keeps the image. A single-session image without its `.ccd`, and a plain `.img` disk image, unpack and are deleted as before.
  - **Limitation:** the later sessions are still not listed without the `.ccd`; a single-session CloneCD image with more than a few sectors after its data (padding, a post-gap, audio tracks) is now also kept. A multi-session image of 2048-byte sectors (`.iso` or plain `.img`) still lists one session and can be deleted (recorded for a later fix). Checked with crafted images only.
- **A damaged CloneCD `.ccd` file could corrupt memory, and Unpack could then delete the disc image** (feature 352).
  - **Before:** the ISO plug-in used the session number of each table-of-contents entry in a CloneCD `.ccd` file unchecked - a damaged or crafted `.ccd` naming a session it does not have wrote outside the plug-in's memory; in one measured case a whole Unpack (Alt+F9) with "Delete archive after unpacking" then went on and deleted the image. A `.ccd` whose session list did not match its tracks, or one of whose values was not a number, was read past its tables or with random values.
  - **Now:** such a `.ccd` is refused with the existing message "Bad format of .CCD file. Displayed image could be incomplete." - the image is still shown as far as it can be read without it, and a whole Unpack keeps the image. A `.ccd` whose sessions and tracks do not match opens within bounds, and a whole Unpack keeps the image.
  - **Limitation:** a real multi-session CloneCD image (its tracks numbered across the disc) is now always kept by a whole Unpack with "Delete archive after unpacking", without a message, until its sessions are read correctly (recorded for a later fix); an image whose `.ccd` is missing is handled as before. Checked with crafted images only.
- **A CloneCD disc image of a data disc often did not open** (feature 351).
  - **Before:** opening or unpacking a CloneCD image (`.img` with its `.ccd`) of a data CD showed "Unknown file format or not a valid ISO image" and extracted nothing in most tries - at random, depending on the memory's content; a track of a Nero (NRG) image that its track list does not describe could be read at a random position.
  - **Now:** every track starts with defined values: a CloneCD data track is always examined for its file system, so the image opens every time; a Nero track the track list does not describe is treated as unknown - not listed, and a whole unpack keeps the image.
  - **Limitation:** checked with crafted images only; a damaged `.ccd` whose entries name a session that does not exist is still read unchecked (recorded for a later fix).
- **A damaged Nero (NRG) disc image could take a gigabyte of memory and freeze the window for a minute** (feature 350).
  - **Before:** opening an NRG image whose CUEX chunk (its track list) was damaged - shorter than its header, longer than the image, or claiming millions of entries - made the ISO plug-in build one audio track from every 16 bytes up to the end of the file: a 100 MB image took about 1 GB of memory and 50 seconds to 3 minutes before "Unknown file format" or a listing of millions of tracks; a track list a few bytes longer than its entries made the image not open at all.
  - **Now:** the plug-in reads such a track list only when it lies within the image and is no larger than any disc's can be, takes only the whole entries it holds and continues after it, so a damaged image opens at once with the tracks its intact parts describe, or is reported as not valid.
  - **Limitation:** checked with crafted images only (two of them in Nero's real layout); an image whose tracks have extra index points still gets extra hidden tracks, as before.
- **Files of a folder moved on a Mac were unpacked at the root of a disc image's HFS+ part** (feature 349).
  - **Before:** in a disc image with an HFS+ part, a folder made first and moved (on a Mac) into a newer folder had its files listed at the root of `HFS (...)`, and Copy or Unpack wrote them there; when the moved folder was left out because its path was too long, its files still appeared at the root.
  - **Now:** every file is listed and unpacked in its own folder whatever the order in which the image stores them; a left-out folder takes its whole contents with it. Folders of a damaged image that are each other's parents are left out with their contents, and Unpack with "Delete archive after unpacking" keeps such an image.
  - **Limitation:** a file whose folder record is missing or damaged is still listed at the root of `HFS (...)`; checked with crafted images only, not yet with one made on a Mac.
- **Two FTP uploads of one file as two users or through two ports of one server no longer
  store it at once** (feature 348). An upload running as another user of a server (two accounts
  that share a folder) or through another port of it (a forwarded port) and an upload of the
  same file into a panel stored the file at the same time, and the first upload's file was
  replaced without a question. Now the second upload's item is refused as "Target File Is
  Locked By Another Operation" until the first one ends (Retry). Cost: while one file is being
  written, a conflicting access to a file with the same server path and name on any other FTP
  connection - also on an unrelated server (`/index.html` uploaded to staging and production at
  once) - is refused and must be retried; two downloads still run together. Limit: a shared
  folder that two accounts see under different absolute paths is still not recognised.
- **Two FTP uploads of one file to one server under two of its names stored it at the same
  time** (feature 347) - an upload to `localhost` and one to `127.0.0.1` (a server's name and
  its address, same user and port) both stored the file and the first upload's file was replaced
  without a question. Now the second one stops with "Target File Is Locked By Another Operation"
  and can be retried when the first one ends. Two different servers with the same user, port,
  folder and file name now also refuse each other's conflicting access while one of them runs.
  Another user or port of one server is still told apart.
- **Shift+F6 renames the focused file or folder right in the panel** (feature 346).
  - **Before:** the keyboard offered only the Rename dialog (F2); the edit box over the name opened only when the already focused name was clicked slowly, and Shift+F6 did nothing.
  - **Now:** Shift+F6, or Files > Rename in Place, opens the edit box over the focused item's name with the name (without the extension) selected; Enter renames, Esc cancels, the renamed item stays focused. F2 still opens the Rename dialog. On `..` and inside archives nothing happens; in FTP and SFTP panels it works as the slow click does.
  - **Limitation:** Shift+F6 is now a program key: Plugins Manager no longer accepts it for a plug-in command (a binding made earlier is kept, but it never ran from the key).
- **An FTP upload as another user or on another port of a server could replace a renamed or newly uploaded file without asking** (feature 345).
  - **Before:** while an upload to an FTP server ran as one user (`ftp://v@...`) or on one port, a change made in an FTP panel connected to the same server as another user (two accounts that see the same folders) or on another port (a forwarded port) did not reach that upload: a file renamed in the panel to `b.txt` was then replaced by an uploaded `b.txt` without the "Target File Already Exists" question, and an upload into the panel could trust the panel's older listing after a file was stored as the other user or port.
  - **Now:** a change made through any FTP connection (Create Directory, Quick Rename, Delete, Send FTP Command, an upload) makes every running upload through any other connection - another server name, user or port - list the folder again before it decides whether a name exists, and a panel listing taken before such a change is not trusted - the overwrite question appears. Nothing new is sent over the network beyond listing the folder again.
  - **Limitation:** which accounts and ports share folders cannot be told, so two uploads through different connections - also to two unrelated servers - list their folders again after each other's changes, and a large folder's listing can be restarted for as long as the other upload keeps storing files - slower, never less safe. The panel's own refresh and the opened-file lock under two names are not covered yet (recorded for later fixes).

## [0.2.0] — 2026-10-25

**Build 195.** Feature release. Quick search finds the typed text anywhere in
a name, also without its accents, and shows only the matching items. Settings
of Altap Salamander and Open Salamander can be imported after a preview; panel
tabs get optional browser-like shortcuts and Reopen Closed Tab; the Markdown
Viewer can use the whole window. Settings move once to a key that no longer
changes with the version - going back to 0.1.x is not supported. Unpack with
"Delete archive after unpacking" no longer deletes a disc image or a TAR, cpio
or rpm archive that was not extracted whole, and ways of losing data in the
Registry Editor, ZIP, FTP and SFTP are closed. The Desktop view's column
headers read correctly on a non-English Windows, Linux CD images show their
real names, and long names are refused, never cut.

- **Settings are kept under a key that no longer changes with the version** (feature 343).
  - **Before:** all settings were stored under `HKEY_CURRENT_USER\Software\Tandem Commander\0.1`, a key named after the version line; a release numbered 0.2.0 would have started with no settings at all, so every release had to stay 0.1.x.
  - **Now:** settings live under `HKEY_CURRENT_USER\Software\Tandem Commander\Settings`. At the first start of this version they are copied there from the `0.1` key without any question - window layout, panels and tabs, hot paths, user menu, plug-in settings, FTP and SFTP connections with their protected passwords, the update-check state - checked value by value, and used only when the copy is complete. The `0.1` key stays unchanged as a backup (you may delete it); settings you delete or reset later are not filled again from it. If the copy cannot be made, or the old settings cannot be read, the program says so, works with the settings where they are and tries again at the next start; nothing is deleted, and a key it cannot read is never replaced. A configuration file exported by 0.1.x still imports. Crash report names now carry the version with dots (`TC0.2.0X64-...TXT`).
  - **Limitation:** going back to 0.1.x after the update is not supported: what a 0.1.x version changes in the `0.1` key later is never carried over (deleting the `Settings` key gives default settings), and a configuration file exported by this version cannot be imported into 0.1.x.

- **An FTP upload could replace a renamed or newly uploaded file without asking when the server was reached under two names** (feature 341).
  - **Before:** while an upload to an FTP server opened as `localhost` was still in progress, a change made in an FTP panel connected to the same server as `127.0.0.1` (or under the server's name and its address, or two names of one server) did not reach that upload: a file renamed in the panel to `b.txt` was then replaced by an uploaded `b.txt` without the "Target File Already Exists" question, and a file uploaded through one name was replaced by the next upload through the other. An upload into the panel itself could also trust the panel's older listing.
  - **Now:** a change made under one name of a server (Create Directory, Quick Rename, Delete, Send FTP Command, an upload) makes every running upload to the same user and port under another name list the folder again before it decides whether a name exists, and a panel listing taken before such a change is not trusted - the overwrite question appears. No name is looked up and nothing new is sent over the network.
  - **Limitation:** whether two names reach one server cannot be told, so uploads under two names with the same user and port (also of two different servers) list their folders again after each other's changes - slower, never less safe. An upload as another user or on another port of the same server, the panel's own refresh and the opened-file lock under two names are not covered yet (recorded for later fixes).
- **Opening a damaged or crafted Nero image (NRG) of several sessions could crash the program** (feature 340).
  - **Before:** each session of an NRG image says how many tracks it holds, and the ISO plug-in believed it. When the sessions counted more tracks than the image has (or a count of 2^31 or more, read as a negative number), listing the image as "Session 01", "Session 02", ... read past the end of the plug-in's track table - in the Debug build a range-check message, in the release build a crash or a read of unrelated memory; with one such count a session's files were silently left out.
  - **Now:** each session gets at most the tracks the image really has, in order; those are listed in its folder as before. A session count that does not fit marks the listing incomplete, so a whole Unpack (Alt+F9) extracts everything there is and keeps the image, also with "Delete archive after unpacking". Images whose counts fit list and unpack exactly as before.
  - **Limitation:** no message says why the image was kept. The image information shown by View (F3) still reads the session counts unchecked when they add up to fewer tracks than the image holds (recorded for a later fix). Not tried with a damaged image made by Nero itself.
- **Unpack with "Delete archive after unpacking" deleted a Mac disc image after writing its compressed files empty** (feature 339).
  - **Before:** on the HFS+ part of a disc image made on a Mac, a file that macOS keeps compressed (HFS+ compression) or whose content is only in its resource fork (for example a custom folder icon) was extracted as an empty file, without a word, and counted as extracted. A whole Unpack (Alt+F9) with "Delete archive after unpacking" then deleted the image with the file's only content; Copy (F5) also produced the empty file.
  - **Now:** such a file is not written. A box names it and says why (compressed, or stored only in its resource fork) with Skip, Skip all and Cancel; a whole unpack then fails, so the image is kept, and everything else is extracted. Ordinary files extract as before.
  - **Limitation:** the content of such files cannot be extracted (no decompression). A file that has data and also a resource fork extracts its data only, and the image is still deleted (recorded as a decision). The listed size of such a file stays the size of its (often empty) data fork. Not yet tried with an image made on a real Mac.
- **Unpack with "Delete archive after unpacking" deleted a disc image after a file of it was skipped** (feature 338).
  - **Before:** a whole Unpack (Alt+F9) of a disc image counted as successful whenever it was not cancelled. A file that could not be read (a damaged sector) and was answered Skip or Skip all, a file that could not be created in the target folder, a file whose overwrite question was answered Skip, a folder that could not be created - after each the other files were extracted, the unpack reported success and "Delete archive after unpacking" deleted the image with the only copy of what was skipped. After Skip all (or after an overwrite question answered All) later read errors showed no box at all, and the file was simply missing. A damaged or crafted image listing two files of one name had the second written over the first, and the image was deleted too.
  - **Now:** a whole unpack in which any file or folder was not extracted whole fails, so the image is kept; everything that could be extracted stays extracted. A file written over a file the same unpack had written (told by the file system's identity, not by the names) fails it too. Unpacking an intact image, and replacing your own files in the target on your answer, work and delete the image as before. The boxes and their buttons are unchanged.
  - **Limitation:** no message says why the image was kept (each skipped file had its own box). Copy (F5) out of an opened image is unchanged. Where the target's file system gives no file identities (some network shares), a target file met again after anything was written keeps the image.
- **Unpack with "Delete archive after unpacking" deleted a disc image whose Video CD-like stream track a file covered only in part** (feature 337).
  - **Before:** since feature 336, a CD-ROM XA Mode 2 Form 2 stream track (a Video CD / SVCD video stream) of a disc image (NRG, CCD/IMG) counted as extracted as soon as any listed file started in it, however little of the track the file held. With a damaged or crafted directory whose `AVSEQ01.DAT` entry is shorter than its stream, Unpack (Alt+F9) with "Delete archive after unpacking" extracted that part, reported success and deleted the image with the rest of the stream.
  - **Now:** the stream counts as extracted only when every part of it that no listed file extracts whole is an empty gap (as the 2-second gaps around the video files of a real Video CD); otherwise Unpack extracts everything listed and keeps the image. Video CD and SVCD images made by vcdimager (NRG and CCD/IMG) are unpacked and deleted as before; a truncated image, or one whose track table gives the stream too few sectors, is kept.
  - **Limitation:** no message says why the image was kept. An image whose gaps are not empty (made by other software) is kept too. Video CD / SVCD video files still extract cut to 2048 bytes of each 2324-byte sector, and such an image is still deleted after a whole unpack; a file skipped after a read error still lets the unpack succeed (recorded for a later fix).
- **Unpack with "Delete archive after unpacking" deleted a disc image with a Video CD-like stream track that no file of the image refers to** (feature 336).
  - **Before:** since feature 335, a data track of a disc image (NRG, CCD/IMG) in CD-ROM XA Mode 2 Form 2 sectors - a Video CD / SVCD video stream - was taken as safe whether or not any listed file covered it. A Video CD extracts its streams through the `AVSEQnn.DAT` / `AVSEQnn.MPG` files of its first track, but a stream that no file refers to (in a session of its own, or on a Video CD whose directory lost those entries) listed nothing: Unpack (Alt+F9) with "Delete archive after unpacking" reported success and deleted the image with the stream.
  - **Now:** such a stream track counts as left out unless a listed file starts in it: Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". Video CD and SVCD images whose files cover their streams (made by vcdimager, as NRG and CCD/IMG) are unpacked and deleted as before.
  - **Limitation:** no message says why the image was kept. A file that merely starts in a stream track covered it, however little of the track it held (kept since feature 337); a Video CD whose directory does not refer to one of its streams keeps its image after a whole unpack. Video CD / SVCD video files still extract cut to 2048 bytes of each 2324-byte sector (measured on real images; recorded for a later fix), and such an image is still deleted after a whole unpack with "Delete archive after unpacking".
- **Unpack with "Delete archive after unpacking" deleted a disc image one of whose data sessions had lost its file system** (feature 335).
  - **Before:** in a disc image with a track table (NRG, CCD/IMG), a data track in which the ISO plug-in found no file system it knows (its volume descriptors destroyed, but the track within the image) was taken as raw data that lists nothing, like the video tracks of a Video CD. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted the other sessions, reported success and deleted the image: the files of the damaged session were lost.
  - **Now:** such a track counts as left out unless it is a Video CD / SVCD stream (its sectors from 16 on are CD-ROM XA Mode 2 Form 2, which never holds a file system): Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". Video CD and SVCD images (made by vcdimager, as NRG and CCD/IMG) and images whose tracks all have a file system are unpacked and deleted as before.
  - **Limitation:** no message says why the image was kept. A Video CD stream track with a zero-filled sector near its start keeps the image too; a Form 2 track that no listed file covers was still deleted with the image (kept since feature 336), and Video CD video files may extract cut to 2048 bytes a sector - recorded for a later fix.
- **Unpack with "Delete archive after unpacking" deleted a disc image with a track the ISO plug-in could not read, or with audio tracks** (feature 334).
  - **Before:** in a disc image with a track table (NRG, CCD/IMG), the ISO plug-in skipped a track it could not open - a session whose file system does not open (the "Some error(s) occured while reading multisession image" box), a track whose data lies past the end of the file, a track of a type it does not know, a track no session covers, the last data track of a single session - and listed the rest. It never extracts audio tracks, and in a single-session listing it does not even show them or the other data tracks. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted what was listed, reported success and deleted the image: the files of the skipped tracks and all audio were lost.
  - **Now:** such a listing counts as incomplete: Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". This includes audio CDs, CD-Extra and mixed-mode (data + audio) images. Images whose data tracks all open and that hold no audio are unpacked and deleted as before, also Video CD images with raw video tracks. The box and the listing in the panel are unchanged.
  - **Limitation:** no message says why the image was kept. A data track inside the image whose file system is destroyed was still taken as raw data that lists nothing (kept since feature 335).
- **Unpack with "Delete archive after unpacking" deleted a hybrid disc image whose HFS+ part could not be read** (feature 333).
  - **Before:** a hybrid CD/DVD image (ISO 9660 or UDF plus an HFS+ part for Macs) is listed with one folder per part. When the ISO plug-in could not read the HFS+ part at all - its volume header of an unknown version, its catalog damaged, empty or past the end of the file, or an entry of the image's Apple partition map damaged - it left the part out without a word. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted the other parts, reported success and deleted the image: files that exist only in the HFS+ part were lost.
  - **Now:** when the image holds an HFS+ volume (its own signature is there) that cannot be read, the listing counts as incomplete: Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". Undamaged hybrids, and Linux install images whose Apple partition map holds only their EFI boot image, are unpacked and deleted as before.
  - **Limitation:** no message says why the image was kept. An HFS+ part whose signature itself is destroyed, and APFS, original HFS and HFSX parts (which the plug-in never lists), still let Unpack delete the image - the last three wait for a decision.
- **Unpack with "Delete archive after unpacking" deleted a disc image whose HFS+ part held a damaged entry** (feature 332).
  - **Before:** when the ISO plug-in met a damaged record in the HFS+ part of a disc image (a Mac or hybrid CD/DVD image) - a file or folder entry whose data does not fit, whose name is too long or broken, or of a kind the plug-in does not know - it skipped the entry (or stopped listing the HFS+ part) without a word. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted what was listed, reported success and deleted the image: the skipped files were lost.
  - **Now:** such a listing counts as incomplete: Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". Undamaged images, including the internal records every HFS+ volume holds, are unpacked and deleted as before. A UDF file whose entry cannot be read already kept the image since feature 330.
  - **Limitation:** no message says why the image was kept. An HFS+ part whose catalog cannot be read at all, a name with a null character inside, and hard-linked files (extracted empty, their data under internal `iNode` names) are recorded for later fixes.
- **Opening a damaged or crafted Nero image (NRG) could crash the program or corrupt its memory** (feature 331).
  - **Before:** an audio track whose CD-Text title was longer than 256 bytes overran a fixed buffer of the ISO plug-in while the image was listed; a CD-Text block whose size did not match the image, or a track table naming tracks the image does not have, made the plug-in read or write outside its memory - in the Debug build a run-time check or heap-corruption message, in the release build a crash or silent memory corruption.
  - **Now:** the track's name is kept whole, whatever its length: it is listed, or - when longer than the panel can show - left out and named in the usual message about entries that could not be listed. The CD-Text block is used only when it lies within the image, and track information is applied only to tracks the image has. Undamaged images list exactly as before.
  - **Limitation:** a CD-Text block that claims to reach past the end of the file makes the image open as an unknown format, as other truncated Nero images do. Two other unchecked values of the Nero format (the cue-sheet size and the session track counts), and audio track names that are not converted to Unicode or made safe, are recorded for later fixes.
- **Unpack with "Delete archive after unpacking" deleted a damaged disc image although some of its folders could not be read** (feature 330).
  - **Before:** when the ISO plug-in could not read a folder of an image (its data past the end of the file, a damaged record), it showed "Error reading directory structure ... Incomplete content of ISO image" and listed no folder after it. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted what was listed, reported success and deleted the image: the files of the unreadable folder and of every later folder were lost. The same happened in ISO 9660, UDF and Xbox images, when a UDF folder's entry could not be read (no message at all), and when the UDF part of a UDF + ISO 9660 image could not be read at all.
  - **Now:** a listing that met such a damaged folder or file-system part counts as incomplete: Unpack extracts everything listed and keeps the image even with "Delete archive after unpacking". The messages are the same as before; undamaged images are unpacked and deleted as before.
  - **Limitation:** folders after the damaged one are still not listed (recorded for a later fix); a damaged HFS+ part of an image, and a session of a multi-session image that cannot be opened, still let Unpack delete it (both recorded for a later fix). When nothing was shown while listing (a UDF folder whose entry cannot be read), the image is kept without a message.
- **A disc image whose UDF, Xbox or HFS+ file system holds a folder tree deeper than the panel can show opened with "Error" or "too long path" and later folders missing, and "Delete archive after unpacking" could delete it after a partial unpack** (feature 329).
  - **Before:** feature 328 fixed this for ISO 9660 volumes only. In the UDF part of an image (or a UDF image) and in an Xbox image, an entry deeper than the panel listing takes (a folder path of more than 255 bytes) showed "Error" and no folder after it was listed; in an HFS+ part the message was "This disk image contains a too long path" and the rest of the HFS+ volume was missing; an audio track whose CD-Text name was too long (an NRG image) emptied the listing. Unpack with "Delete archive after unpacking" then extracted what was listed and deleted the image.
  - **Now:** such an entry is left out alone - a folder with its contents - and everything else is listed; the same message as for ISO 9660 names the left-out entries with their whole paths in the image (for example `UDF (label)\...`). Unpack of such an image extracts everything listed and keeps the image even with "Delete archive after unpacking".
  - **Limitation:** an HFS+ folder whose catalog number is lower than its parent's (moved into a newer folder on a Mac) still has its contents listed at the HFS+ root; entries skipped because the HFS+ data is damaged still let Unpack delete the image (both recorded for a later fix; damaged UDF data keeps the image since feature 330).
- **A disc image with a folder tree deeper than the panel can show opened with a bare "Error" and most of its folders missing, and "Delete archive after unpacking" could delete it after a partial unpack** (feature 328).
  - **Before:** when an entry of an ISO image lay deeper than the panel listing takes (a folder path of more than 255 bytes - five nested folders of 60 letters are enough), the ISO plug-in showed "Error", threw away everything it had listed so far and listed no folder after it: the image opened with the deep tree and later folders missing, with nothing naming them. This hit images made by genisoimage (Rock Ridge or Joliet); images made by xorriso were listed whole but under their upper-case, shortened ISO 9660 names. Unpack (Alt+F9) with "Delete archive after unpacking" then extracted what was left and deleted the image.
  - **Now:** an entry the panel cannot show is left out alone; everything else is listed, and one message names the left-out entries with their whole paths in the image. Unpack of such an image extracts everything listed and keeps the image even with "Delete archive after unpacking". A Rock Ridge image keeps its real names wherever they fit; only the deep folders that must be shorter for their contents to be shown get their ISO 9660 names, so the deep files stay reachable. A file keeps its real name also when its path in the image is very long. A crafted image whose folders point back to themselves opens at once instead of keeping the program busy.
  - **Limitation:** a Joliet image has no second name to fall back on, so its too-deep entries stay out of the listing (named in the message). A file deeper than 259 bytes in the image cannot be copied by selecting a folder from the image's root - the usual "Name ... with full path is too long" question appears; Unpack, or a copy from a folder nearer to it, extracts it. UDF, Xbox and HFS+ volumes are handled the same way since feature 329; an image with an unreadable folder is kept by Unpack with "Delete archive after unpacking" since feature 330.

- **A disc image with crafted file names could put files outside the folder they were extracted to, or hide their data in an NTFS stream** (feature 327).
  - **Before:** the ISO plug-in took the names an image stores as they were - also from Joliet, plain ISO 9660, UDF, HFS+ and Xbox images, and the volume label a hybrid image is listed under. An image can hold names Windows must not take: `12:30.txt` became a file `12` with the data in a hidden stream, `con.txt` a device name, `name.` a file Windows tools cannot open, a name with `/` or `..\` was lost with an error, and a volume label `v\..\..\w` made every file of the image be written next to the target folder instead of into it. Only Rock Ridge names were made safe (feature 326).
  - **Now:** every name the plug-in lists, from any of its file systems, and every volume label folder is made safe the way archive names are: `\`, `/`, `:` and the other characters Windows forbids become `_`, a trailing dot becomes `_`, a device name gets a `_` prefix (`_con.txt`); names are never shortened or dropped, and ordinary names stay exactly as they were. Extraction makes the name safe once more before it writes.
  - **Limitation:** two names that differ only in such characters (`a:b` and `a_b`) end up with the same name, and the usual overwrite question appears.

- **CD images made on Linux with xorriso showed and extracted files under upper-case, shortened names** (feature 326).
  - **Before:** Rock Ridge stores a file's real name in an image (lower case, up to 255 letters). The ISO plug-in read it only when an image marked each file with an old Rock Ridge entry that current tools no longer write: in an image made by xorriso, the tool most Linux distributions build their images with, `top.txt` was listed and extracted as `TOP.TXT`, a folder `folder` as `FOLDER`, a file of a 200-letter name under 31 upper-case letters, and two files could end up under the same name. A Rock Ridge name containing `;` was cut at it (`a;b.txt` came out as `a`).
  - **Now:** the plug-in recognises Rock Ridge by the marker every such image carries at its root, and lists and extracts files and folders under their real names, whole and with their case, also with a `;` in them. A Rock Ridge name Windows cannot take as it is is renamed safely, as in other archives: `..\x.txt` becomes `.._x.txt` and stays in the target folder, `12:30.txt` becomes `12_30.txt`, `con.txt` becomes `_con.txt`, a trailing dot becomes `_`. Names that differ only in case (`a.txt` and `A.txt`, folders `D` and `d`) stay two items, as in TAR and 7-Zip archives. Images made by genisoimage keep their Rock Ridge names, now made safe in the same way; images without Rock Ridge and Windows images (Joliet) keep their names as before.
  - **Limitation:** an image that has both Rock Ridge and Joliet is still listed through Joliet, as before; an image whose Rock Ridge folders are nested deeper than the panel can show is listed with its upper-case ISO 9660 names, as before; a CD-XA image whose Rock Ridge marker does not lie at the start keeps the upper-case names.

- **Copying the files shown in a folder of a TAR archive left out the second names of hard-linked files without a word** (feature 325).
  - **Before:** GNU tar and Python store a file that has several names (hard links) once, and its other names as links to the first. The TAR plug-in did not show those names in the panel, so a user who opened a folder of the archive and copied the files shown there (Select All, Copy) got only the files stored with data - the other names were missing, with no message. A link could not be copied or viewed on its own either.
  - **Now:** a hard link is listed as a file with the size of the file it names, and copying it - also alone, also without the file it names, also from a compressed `.tar.gz` - writes that file's content under the link's name; F3 shows it. When that content was already passed, the archive is read a second time for it. For an archive updated with `tar -u` (a name stored twice) the link gets the version stored last before it, as tar extracts it. A link to a file the archive does not hold is named in a message and the operation ends as failed, so "Delete archive after unpacking" keeps the archive.
  - **Limitation:** symbolic links are still not listed (they cannot be created); FIFO and device members are still skipped without a message (recorded for a later fix); a link to a member whose path is too deep for the panel is listed with size 0.

- **Undelete could restore files onto the very disk they were being recovered from without its warning** (feature 324).
  - **Before:** before restoring, Undelete warns when the target folder is on the disk the deleted files come from, because writing there can overwrite files not yet recovered. When the target was reached through a folder the disk is mounted at and that folder's name had a letter outside the English alphabet (for example `C:\mnt\Zálohy`), or through a junction that names the disk by its volume ID, the program could not tell the target's disk, took it for another one and restored without the warning. Viewing a deleted file could likewise put its temporary copy on that disk without asking for another folder.
  - **Now:** when the disk of the target cannot be told by name, Undelete compares the disks the two folders are actually on (their volume serial numbers, through any mount folder or junction); when even that cannot be read, it shows the warning (or asks for another temporary folder). Targets on another disk are restored without a warning, as before.
  - **Limitation:** a target whose disk reports no serial number (some network or RAM drives), a network folder that does not answer, or a source disk whose root cannot be opened now shows the warning - press OK to continue; "Don't show this again" still turns the warning off.

- **An FTP upload could replace a file that had just been renamed in the FTP panel, without asking** (feature 323).
  - **Before:** while an upload to an FTP server was still in progress (for example waiting on an overwrite question), a file renamed in the FTP panel (Quick Rename) to `b.txt`, followed by an upload of a local `b.txt` into the same folder, was stored over the renamed file without the "Target File Already Exists" question. A folder created with Create Directory (F7) by typing a path outside the panel's folder was unknown to that upload: it tried to create the folder again and stopped with "Error Creating Target Directory". The panel reported these changes to the upload with the server's host and user name in each other's places, so they never arrived.
  - **Now:** Create Directory and Quick Rename in the FTP panel update what a running upload knows about the server: the overwrite question appears for the renamed file, and a folder made with F7 is joined. After a Quick Rename or a command sent with Send FTP Command, the upload lists the server's folders again before it decides whether a name exists. A folder created with a path (`.cfg/new`) never makes the upload believe that the folders on the way are new and empty - a folder the listing does not show (a hidden dot folder, or `Docs` typed as `docs` on a server that ignores case) is listed again, so its files are not overwritten without the question.
  - **Limitation:** an upload to the same server under another name (`localhost` and `127.0.0.1`) still does not learn of the panel's changes; Send FTP Command updates it only with "Command can make changes on working path" ticked (the default).

- **A CD image with Chinese or Japanese file names (Joliet) extracted files under shortened names, and a damaged Mac disk image (HFS+) could be read outside its catalog** (feature 322).
  - **Before:** in an ISO image made on Windows (Joliet), a file whose name is mostly Chinese, Japanese or Korean letters lost the end of its name in the listing and when extracted - a file of 12 such letters and `.txt` came out without `.txt`, a longer name broke inside a letter and came out as unreadable characters. In the HFS+ part of a Mac disk image, the ISO plug-in followed the node numbers, links and record positions of the catalog without checking them, so a damaged image could make it read memory outside the catalog or loop without end.
  - **Now:** Joliet file names are kept whole. Every node, link and record of an HFS+ catalog is checked against the catalog it was read from; a damaged catalog is refused with the message "The Catalog file of the HFS Plus partition is damaged." (in an image that also holds ISO 9660 or UDF, those parts open as before), and a single record that does not fit is left out of the listing. Valid images list and extract as before.
  - **Limitation:** Rock Ridge names in images made by xorriso (most Linux distribution images) are still shown as their short ISO 9660 names, and such an ISO + HFS+ image still shows "Cannot read sector #00000020." when it opens - both as in 0.1.10.

- **Opening a TAR archive whose member has a name of 300 Chinese or Japanese letters closed the program with a bug report** (feature 321).
  - **Before:** a GNU-format TAR member at the top of the archive whose name has a part longer than any file system takes (measured: 300 CJK letters) was handed to the panel whole, and the panel's fixed name buffers overflowed as soon as the archive was shown - "A problem has occurred, forcing Tandem Commander to close". A GNU-format member deeper than a panel listing holds (for example 12 folders of 200 letters), or a folder of 255 CJK letters with files in it, made the whole archive refuse to open with "Internal error: file data structure corrupted.".
  - **Now:** GNU-format long names are treated exactly like extended-header paths (features 306, 308): a member whose name no file system takes is left out with the message "The filename or extension is too long." and its path - never shortened; Unpack extracts everything else and then ends as failed, so "Delete archive after unpacking" keeps the archive. A member deeper than a panel listing holds is not shown in the panel (the same message on opening), but Unpack and copying its folder extract it. A top-level folder whose name is long but valid (up to 255 characters) is listed and extracted as in 0.1.10 - also from an extended header; as in 0.1.10, such a folder of more than 85 Chinese or Japanese letters cannot be opened in the panel ("The path specified is too long."), but Copy and Unpack extract it with its contents. The panel itself also refuses an entry whose name is longer than its name buffers (780 bytes), whatever plug-in lists it (an archive's top level, FTP, SFTP, the registry editor and other file-system plug-ins), and the icon code with *Simple icons in archives* no longer overflows on a name just under that bound; every name these plug-ins list today keeps working.
  - **Limitation:** only the first member left out is named in the message. Such a name in a cpio or rpm archive (opened by the same TAR plug-in) no longer crashes but makes the whole archive refuse to open with "Internal error: file data structure corrupted."; from another plug-in it makes that plug-in report its own "could not add" error (some leave just that entry out, some stop the listing) - no such names occur on real Linux or Windows file systems.

- **Adding files to a ZIP archive, or deleting from it, while another program held it open left a stray "Sal....tmp" file - and in rarer cases lost the archive while saying "Archive was not changed"** (feature 320).
  - **Before:** the ZIP plug-in deleted the archive and renamed its temporary working file to the archive's name. When another program (an indexer, a viewer, another archiver) held the archive open, the message "Cannot replace original archive with temporary working file. Archive was not changed." was true, but a "Sal....tmp" file was left next to the archive every time. When instead the new temporary file was held (an antivirus scanning it), the archive was deleted, the rename failed, and the archive was gone - under the same "not changed" message.
  - **Now:** the new archive takes the old one's place in a single step. If that cannot be done, the archive stays exactly as it was, the temporary file is removed, and the message is true. A changed archive keeps its own attributes, permissions and the "downloaded from the internet" mark; "Set zip file time to the newest file time" still applies.
  - **Limitation:** an archive reached through a symbolic link can no longer be changed this way - the message is shown and nothing changes (before, the link was replaced by a plain file). A temporary file held by another program cannot be deleted and may remain. If the archive vanished during the operation, its new content is kept in the temporary file, which the message names but does not describe as the only copy.

- **Pack hid the archive in a hidden part of a file when its name held a colon - no archive could be found** (feature 319).
  - **Before:** an archive name typed in the Pack dialog (Alt+F5) with a colon in it ("report:zip", "rep:x.zip") created an empty file "report" (or "rep") and wrote the archive into a hidden part of it (an NTFS "alternate data stream"), which Explorer and the panel do not show. With a file "report" already there, the archive was attached to it in the same hidden way; adding to such a hidden archive failed with "Archive was not changed." yet changed it and left a temporary file behind.
  - **Now:** a name with a colon in its last part is refused with "The path specified is invalid." and the dialog opens again; nothing is created or changed, also when the file or the hidden part already exists, and also with "Use the other panel for packing". A drive letter ("C:\archives\report.zip", "C:report.zip") and the full-width colon "：" work as before.
  - **Limitation:** the message does not say that the colon is the problem. A colon in a folder part of the name ("sub:x\a.zip") is left to the packer, which refuses it (nothing is created).

- **Pack created an archive whose name ended in a dot or a space - a file other programs could not open or delete** (feature 318).
  - **Before:** an archive name typed in the Pack dialog (Alt+F5) that ended in a dot or a space ("report.", "report.zip ") was created exactly so; Explorer and most programs could not open, rename or delete such a file. A name like a Windows device ("CON.zip", "con", "NUL .zip", "COM1.zip") was created too.
  - **Now:** such a name is refused with "The path specified is invalid." and the dialog opens again; nothing is written. An archive that already exists under such a name can still be added to or overwritten. Names with dots or spaces inside or at the start ("report.v1.zip", " report.zip") and names that only begin like a device ("CONSOLE.zip", "COM10.zip") work as before.
  - **Limitation:** the message does not say which part of the name is the problem. A colon in the name still put the archive into a hidden part of a file - fixed by feature 319 above.

- **Pack dropped a leading space of the archive name - the items went into a differently named archive** (feature 317).
  - **Before:** packing (Alt+F5) a file or folder whose name starts with a space (" report") offered the archive " report.zip", but OK packed into "report.zip" - another archive; when "report.zip" already existed, the "add or overwrite?" question was about it, and Add or Overwrite changed it. A typed archive name starting with a space lost the space the same way.
  - **Now:** the archive name keeps its leading spaces: " report.zip" is created, or - when it exists - the question names it and Add or Overwrite work on it; an existing "report.zip" is not touched. A name made only of spaces and dots (" ..", " .") is refused with "The path specified is invalid." and the dialog opens again. Names without a leading space work as before.
  - **Limitation:** an entry of spaces only gets the extension and keeps its spaces ("   .zip"). A name ending in a dot or a space was still created as typed - fixed by feature 318 above.

- **Unpack into a subfolder named after the archive dropped a leading space - the files went into a differently named folder** (feature 316).
  - **Before:** with "Use the archive name as a subfolder", an archive whose name starts with a space (" report.zip") was offered the subfolder " report", but OK unpacked into "report" - another folder, merged with it when it already existed (overwrite questions were still asked), even when " report" itself existed. A typed target starting with a space lost the space the same way.
  - **Now:** the target keeps its leading spaces: an existing folder of that name receives the files; a new one is refused with "Error Creating Directory" and the dialog opens again - as for the same folder given with its full path. Targets without a leading space work as before.
  - **Limitation:** the program does not create a folder whose name starts with a space, so the offered subfolder of such an archive has to be edited (or the folder created first). The Pack dialog had the same defect - fixed by feature 317 above.

- **Unpack offered the other panel's long folder path shortened - one Enter unpacked into another, newly created folder** (feature 315).
  - **Before:** when the other panel showed a folder whose path is longer than 259 bytes (about 260 characters, or 87 Chinese or Japanese letters), the Unpack dialog (Alt+F9) offered that path cut short - with Chinese or Japanese letters sometimes as unreadable text. The cut path was accepted, so with "Use the other panel for unpacking" a single Enter unpacked the files into a new folder named after the cut path, nothing asked. With "Use the archive name as a subfolder" a path that had no room for the subfolder was offered without it, and the files went straight into the other panel's folder. An empty target in such a long folder unpacked into a cut folder too.
  - **Now:** a path that does not fit is not offered (the dialog offers what it offers when the other panel is not a folder on a disk); with the subfolder setting the archive's name alone is offered - a subfolder next to the archive. An empty target in a folder that is too long - or, with the subfolder setting, an archive name that is too long for a folder name - is refused with "The path specified is too long." and the dialog opens again. Paths that fit are offered as before.
  - **Limitation:** with "Use the other panel for unpacking" and a long other panel, Enter now unpacks next to the archive (overwrite questions are still asked); to unpack elsewhere, type a path that fits. A plug-in's own unpack mask that is too long is replaced by `*.*`.

- **The Markdown Viewer kept the text in a narrow column - a wider window only added empty margins, and wide tables and code scrolled inside the column** (feature 314).
  - **Before:** a document was always shown in a centred column of a fixed width (46rem, about 736 pixels at 100 %, 80-90 characters a line), whatever the window size; zoom made the text and the column larger together, so it did not help.
  - **Now:** View > Page Width chooses the column: *Normal* (as before, the default), *Wide* (64rem), *Wider* (90rem) or *Full Window* (no limit, the margins stay). The choice applies at once to the open document - also in View Source - and is remembered for the next documents and after a restart. Tables, code blocks and images use the chosen width, so in *Full Window* a wide table needs no scroll bar when the window is wide enough. A user who changes nothing sees the same page as before.
  - **Limitation:** like a color-scheme change, choosing a width shows the document again from the top. A width chosen in one viewer window does not change other open viewer windows.

- **Quick search did not find names with accents when the text was typed without them - "zlut" did not find "žluťoučký"** (feature 313).
  - **Before:** the new quick search (feature 244 below) ignored case but not accents: typing "zlut" showed "zlutý" but not the folder "žluťoučký", "cesky" never reached "Český", and typing "žlut" did not find "zlutý". The quick way of typing, without accents, and every keyboard without the language's letters found nothing.
  - **Now:** accents are ignored in both directions - "zlut" and "žlut" find both names, "cesky" finds "Český", "ubersicht" finds "Übersicht", also in names stored with separate accent marks. "ł", "ø", "đ", "ß", "æ", "œ" and "ı" are found by "l", "o", "d", "ss", "ae", "oe" and "i" ("lodz" finds "Łódź", "strasse" finds "Straße"). Folded letters can be typed one by one ("stras" already finds "Straße"); the cursor, Left, Right and Backspace work on whole letters of the name, and typing is as fast as before.
  - **Limitation:** only the accents of Latin, Greek and Cyrillic letters are ignored; marks that tell letters apart in other scripts (the Japanese voiced mark, Hebrew points, Indic signs) still count. Other letters ("ð", "þ", "ħ") are not folded. With *Quick search finds text anywhere in names* switched off, quick search keeps the earlier rule, which does not ignore accents.

- **Panel tabs: a Tabs page in Configuration, optional browser-like tab shortcuts, and Reopen Closed Tab** (feature 312).
  - **Before:** the tabs used Chrome's keys with Shift added (Ctrl+Shift+T new, Ctrl+Shift+W close, Ctrl+Shift+Page Down / Up next / previous), because the plain Ctrl+T, Ctrl+W and Ctrl+Page Down / Up keep their classic meanings; a tab closed by mistake was lost; *Show tabs in panels* was one checkbox on the Appearance page.
  - **Now:** Configuration has a **Tabs** page (after Appearance) with *Show tabs in panels*, the new option **Browser-like tab shortcuts** (off by default) and a list of the tab shortcuts that follows the option at once. With the option on and tabs on, Ctrl+T opens a tab, Ctrl+W closes it, Ctrl+Page Down / Up switch tabs, Ctrl+Shift+T reopens the tab closed last, Ctrl+Shift+W restores the selection and Ctrl+Shift+G goes to a shortcut's target - in the panel and in the command line; Ctrl+Shift+Page Down / Up and Ctrl+Tab stay. With the option off every key does what it did. **Reopen Closed Tab** (the *Tabs* submenus and a tab's context menu) brings back the last closed tabs of a panel one by one - up to 10, each with its folder, view, sort, filter, cursor, selection and history, at its old position; the list is kept in memory only and emptied by Clear History. *Tabs* is also under Options > Show and in the toolbars' context menu. Menu labels and tooltips show the keys of the chosen mode, and *Go to Shortcut or Link Target* is in the Commands menu at every skill level. A configuration from an earlier version opens the Configuration page it remembered.
  - **Limitation:** with the option on, Ctrl+Page Up / Down no longer go to the parent / into a folder (Backspace and Enter do). Ctrl+Shift+G can no longer be given to a plugin command; a plugin command that already has it keeps it, but the browser-like option takes it over. The real keyboard and the new page in the eight languages have not yet been checked by a person.

- **Find searched for a shortened "Containing" text and found files that do not contain the typed text; the internal viewer's Find did the same** (feature 311).
  - **Before:** the Containing field takes 200 characters, but the program keeps the text in 200 bytes. A longer text in bytes - 67 or more Chinese or Japanese letters, 101 or more accented letters - was shortened without a word, and Find searched for the shorter text in every mode (plain, regular expression, hex), listing files that do not hold what was typed. The shortened text was then written back into the field and its history, also by Options > Add Current, Manage and Ignore and when a stored option without a Containing text was chosen. The internal viewer's Find shortened its text the same way, and viewing a found file put the shortened Containing text into the viewer's Find.
  - **Now:** such a text is refused with "The path specified is too long." before anything is searched - in Find (also Find Duplicates and the refine commands), in Options > Add Current, Manage and Ignore, and in the viewer's Find - and the field keeps the whole text. A stored option without a Containing text keeps the field as typed. Viewing a found file leaves the viewer's Find text as it was when the Containing text is too long. Shorter texts work exactly as before.
  - **Limitation:** the message speaks of a path. Typing with a real keyboard has not yet been checked by a person. When the viewer's Find is opened over a selection of non-ASCII text, the selection is still shown in the wrong code page, and a long one is now refused; hex mode still turns quoted letters outside the system code page into `?` - both recorded for later.

- **Unpacking a cpio archive or an rpm package gave hard-linked files empty and left symbolic links out without a word - with "Delete archive after unpacking" the archive was deleted** (feature 310).
  - **Before:** cpio (and the payload of every rpm) stores a file with several names as one entry per name, with the data under only one of them - usually the last; the TAR plug-in wrote the other names as empty files. A symbolic link was skipped silently. Either way the unpack ended as successful, so "Delete archive after unpacking" deleted the archive with the content of those names.
  - **Now:** every name of a hard-linked file arrives with its content (as a copy, with the usual overwrite question) - in Unpack, in copying from the opened archive, also when only a name stored without the data is copied or viewed. A symbolic link is named in a message with its target, the rest is extracted, and the operation ends as failed, so the archive is kept - the rule feature 309 brought for tar.
  - **Limitation:** symbolic links are never created, so unpacking an rpm or cpio that holds them now ends as failed (the files are extracted the same). When the data is stored with an earlier name and only a later name is copied or viewed, that name is reported instead of shown. The panel still shows such names with size 0.

- **Unpacking a TAR archive left out files stored as hard links without a word - with "Delete archive after unpacking" the archive was deleted and those files were lost** (feature 309).
  - **Before:** GNU tar and Python store a second name of the same file (a hard link in the source tree - common in backups and package trees) as a link to the first one. The TAR plug-in skipped every link member, hard or symbolic, and the unpack still ended as successful, so the file arrived under its first name only, and "Delete archive after unpacking" deleted the archive with its other names.
  - **Now:** a hard link is extracted as a copy of the file it names when that file was extracted in the same operation (Unpack, or copying a folder out of the opened archive) - with the usual overwrite question; long and non-ASCII link names (GNU and PAX formats) are understood. A link that cannot be reproduced - a symbolic link, or a hard link to a file not extracted (outside the mask or selection, skipped, not in the archive) - is named in a message with the name it points to, the rest is extracted, and the operation ends as failed, so "Delete archive after unpacking" keeps the archive.
  - **Limitation:** symbolic links are never created, so a whole Unpack of an archive that holds them (most Linux tarballs and `.deb` packages) now shows one message and ends as failed where it used to look successful - the files are extracted the same. Link members are still not shown in the panel, so copying the files shown inside an archive folder leaves hard-linked names out (recorded for later); cpio and rpm archives: see feature 310 above.

- **TAR archives made by Python, by GNU tar in POSIX format or by Windows `tar.exe` showed long or non-ASCII names cut or as question marks - files were extracted into a wrong folder or not at all** (features 306, 308).
  - **Before:** such tools store a member's real path, size and time in an extended (PAX) header and leave only a substitute in the classic header: the name cut after 100 bytes, letters outside ASCII as `?`. The TAR plug-in skipped the extended headers, so it listed and extracted the substitute: a long path ended in a cut folder, a Chinese or Czech name failed with "invalid name", two members with the same substitute collided, a large member's size of 0 made the rest of the archive unreadable, and times were wrong.
  - **Now:** the plug-in reads the extended headers - a member's own and the global ones - and lists, views and extracts members under their real names, with their real size and time (to 100 ns). A member whose path no file system takes (a name over 255 characters) is left out with the message "The filename or extension is too long." and its path - never shortened; the rest is extracted, and the unpack then ends as failed, so "Delete archive after unpacking" keeps the archive. A member deeper than a panel listing holds (a folder path over 255 bytes - a deep source tree, `node_modules`) is not shown in the panel, with the same message on opening, but Unpack and copying its folder extract it. A damaged extended header refuses the archive with the plug-in's header error instead of listing wrong names.
  - **Limitation:** only the first member left out is named in the message. GNU sparse files keep their old handling (links: see feature 309 above); an archive cut off right after an extended header no longer opens. A GNU-format long name with a component over 255 characters still crashed the program on opening - fixed by feature 321.

- **A shortcut to a folder whose path has 260 or more characters opened its parent folder or failed - a file dropped onto it could land in the parent folder** (feature 305).
  - **Before:** for a shortcut (`.lnk`) pointing at a folder or file whose path has 260 or more characters on a drive without 8.3 short names, Windows answers the target cut after 259 characters, and the program used that path. Enter on the shortcut and Go to Shortcut Target showed "is invalid" / "Cannot obtain shortcut target" - or, when the cut fell on a backslash, silently opened the target's parent folder. A file dropped onto such a shortcut went to that other folder, and Browse on such a network location took the cut path.
  - **Now:** the program checks such an answer against the shortcut's own record of its target and uses the whole path, so Enter, Go to Shortcut Target and a drop reach the target itself; when the whole path cannot be proven, the shortcut is treated as one whose target cannot be read (Browse says "The path specified is too long.") - never a shortened path. Shorter targets work exactly as before.
  - **Limitation:** a shortcut on a mapped network drive whose target path has exactly 259 characters in its network form is now refused as well. A drop and Browse with such a shortcut have not yet been checked by a person; the Network plug-in (not shipped by default) still reads such targets cut - recorded for later.

- **PictView, UnCAB and Undelete: picking a network location whose target folder path has 260 or more characters could give a shortened path - another folder** (feature 304).
  - **Before:** the folder picker of these plug-ins follows a picked network location (a folder shortcut) to the folder it points at. On a drive without 8.3 short names, Windows answers such a long target cut after 259 characters, usually in the middle of a folder name, and the picker took that path - a folder that does not exist, or a parent folder of the target.
  - **Now:** the picker checks such an answer against the shortcut's own record of its target: it takes the whole path when that proves it, and otherwise refuses the pick with "The filename or extension is too long." - never a shortened path. Shorter targets work exactly as before. A whole path still has to fit the plug-in's own limit (PictView and Undelete refuse paths over 259 bytes, UnCAB's unpack over 256).
  - **Limitation:** checked with real shortcuts by the program's tests; picking one in the real dialog has not yet been checked by a person. The same cut in the main program (Enter or a drop on such a shortcut) is fixed by feature 305.

- **FTP: an upload of `B.txt` replaced the server's `b.txt` without asking, on servers that show Unix-style paths but ignore case** (feature 303).
  - **Before:** many FTP servers list their folders like a Unix server but store the files on a file system that ignores case - FileZilla Server and other servers running on Windows. Uploading `B.txt` (or `čaj.txt`) into a folder holding `b.txt` (or `Čaj.txt`) was sent without the "Target File Already Exists" question, because the names differ in case, and the server wrote the upload over its `b.txt`.
  - **Now:** a file or link in the target folder whose name differs from the uploaded file's name only in case counts as existing: the question appears (or the answer configured for existing files is applied), and nothing is sent until it is answered. Overwrite uploads the file as before; folders whose names differ only in case do not stop a file upload.
  - **Limitation:** the program cannot tell whether such a server ignores case, so on a server that does not (a real Unix server) the same question also appears for `B.txt` beside `b.txt`, and a configured automatic answer (skip, auto-rename, resume) is applied there too. Checks on real servers are recorded for a person.

- **A subst drive mapped to a folder with a long name in another script was handled through a path full of question marks - Delete did not recognise a junction on it** (feature 301).
  - **Before:** for a subst drive (`subst Z: <folder>`) whose folder path took more than 259 bytes as UTF-8 - for example a folder named by 80 Chinese or Japanese letters - the program asked Windows for the folder in the system code page, so every letter outside it became `?`, and used that wrong path. F8 on a junction of such a drive asked to delete a "directory" instead of the junction, Drive Information showed no drive type and no subst folder, and Copy UNC Path, the Change Drive menu and the bug report used the `?` text.
  - **Now:** the subst folder is read exactly, at any length. F8 names the junction, Drive Information shows "local drive (subst: <the whole folder>)" with its mount point and volume, and moves inside the drive are still renames on one volume. Where a folder does not fit (Copy UNC Path past 520 bytes, a line that cannot hold it) the program says the path is too long or shows no folder - never a shortened or `?` path.
  - **Limitation:** Copy UNC Path on such a drive has not yet been checked by a person (it needs the clipboard) - recorded for later.

- **Drive Information wrote a new volume label with accented letters garbled** (feature 300).
  - **Before:** a label typed in Drive Information was handed to Windows in the system code page, although the program held it as UTF-8: every letter outside ASCII arrived as two or three wrong letters - `Zálohy` became `ZĂˇlohy` on the drive.
  - **Now:** the label (and the drive's path) reach Windows exactly as typed. An unchanged label is still not written, a failed write still shows "Unable to change drive label." and keeps the dialog open.
  - **Limitation:** the label field still cannot hold letters outside the system code page - a label in another script is shown, and written back after an edit, with question marks - recorded for later.

- **Unpack (Alt+F9) shortened a long target path or file mask and unpacked into another folder or other files - with "Delete archive after unpacking" the archive could go with files never unpacked** (feature 299).
  - **Before:** in the Unpack dialog a target path or an "Unpack files" mask whose text was longer than 259 bytes (as UTF-8; a CJK letter takes three) was shortened silently and used. A long path unpacked the archive into another folder - a shorter path, possibly an existing folder of yours. A shortened mask unpacked other files than the ones named; when "Delete archive after unpacking" was checked, the archive was then deleted although the files the mask named had never been unpacked.
  - **Now:** OK refuses such a text with "The path specified is too long."; the dialog stays open with the whole text in the field, and nothing is created, unpacked or deleted. Text that fits works as before.
  - **Limitation:** when the other panel shows a path longer than 259 bytes, the dialog still offers that path shortened as a choice of the target field - recorded for later.

- **A single file mask longer than 259 bytes could crash the program, even at every start** (feature 298).
  - **Before:** a mask list (masks separated by `;`) holding one mask longer than 259 bytes overran the program's memory while it was being prepared. Such a mask cannot be typed into the usual fields, but it can come from the settings - a hand edit of the registry, a settings import, a plug-in's thumbnail masks, a tab's filter, saved search criteria - or from a plug-in. With a plug-in's thumbnail masks the program crashed at every start ("A problem has occurred") until the value was removed by hand.
  - **Now:** a mask of any length is prepared whole - never shortened, so it selects exactly the files it describes. Mask lists that worked before give exactly the same result.
  - **Limitation:** a mask list stored in the program is still limited to 1000 bytes in all, as before.

- **Registry Editor: deleting or moving a key that holds a registry link deleted the key the link points at** (feature 297).
  - **Before:** a registry link is a key made as a symbolic link, which any user can create in their own part of the registry. Deleting (F8) a key that held such a link, or the link itself, deleted the key the link pointed at - a key the user never selected, possibly anywhere in their registry - and left the link, so the selected key then could not be removed ("Unable to delete a registry key"). Moving it (F6, also drag and drop) or renaming the link (Quick Rename) first copied the linked key into the target as an ordinary key and then deleted it.
  - **Now:** Delete removes a link as the link itself, never what it points at; a link to a key that does not exist is removed too. A Move or Quick Rename refuses a link, before anything of it is copied, with "Unable to remove the original registry key. The request is not supported." (*Retry*, *Skip*, *Skip All*, *Cancel*); *Skip* leaves the link, and the key holding it, where they were. Keys that are no links are deleted and moved as before, and Copy (F5) still copies what a link points at as an ordinary key.
  - **Limitation:** the message does not say that the key is a link. A Move goes key by key, so what was moved before a refused link stays moved. A selected link that points at a missing key cannot be deleted by itself, only together with the key above it. Copy and Find through a link that points back into the copied tree repeat it until names get too long - recorded for later.

- **Registry Editor: moving a key into a key that holds a registry link to it could delete values without any question** (feature 296).
  - **Before:** when the target of a Copy or Move (F5 / F6, also drag and drop and Quick Rename) held, somewhere below it, a registry link - a key made as a symbolic link, which any user can create in their own part of the registry - pointing into the key being moved (or into the key above it, with the moved key holding the path back), the copy wrote through the link into the moved key itself and the Move then deleted it: those values were gone, with no box and no other copy. Copy wrote into the key it was copying from. A link pointing at a key that did not exist made the copy create keys inside the moved key - in the worst case dozens of copies of it inside itself.
  - **Now:** each key the copy is about to write is checked first. Through a link that leads into the moved key the key is refused, before anything of it is written, with "Name: <key> Error: Can't move a key to itself." (*OK* skips the key and a Move then keeps the original, *Cancel* stops). A link pointing at a key that does not exist is refused with "Unable to open a registry key." (*Retry*, *Skip*, *Skip All*, *Cancel*). A link to any other key is followed as before; keys that are not links behave as before.
  - **Limitation:** what was copied before the refused key stays in the target. The message is the existing "to itself" one and does not name the link. A link to a missing key elsewhere, which used to be created through, is now refused too. Deleting or moving a key that itself holds a registry link still deletes the key the link points at (fixed by feature 297).

- **A dialog's status text or the size field of a panel's path line could crash the program when memory ran out** (feature 295).
  - **Before:** when a text in a dialog - for example the file name or status in the progress dialog of a copy, move, delete or pack - had to show a text longer than any it had shown before and memory ran out half-way through making room for it, the text gave back memory it was still using; the next repaint, the next text or closing the dialog could crash the program or damage its memory. The free-space field of a panel's path line wrote into memory it had not got when memory ran out.
  - **Now:** the dialog text keeps showing its previous text and stays usable; the next longer text, once memory is available, is shown normally. Without memory the free-space field shows nothing and tries again at the next update. Nothing changes when memory is available.
  - **Limitation:** the low-memory case cannot be produced in the running program; it is checked by unit rules that make each step fail.

- **Registry Editor: moving a key into the key above its parent could delete a value without any question** (feature 294).
  - **Before:** when a key held a subkey of its own name - for example `A\K` holding `K`, which holds another `K` with a value - and that middle `K` was moved (F6) into `A\` (so into `A\K`, the key it came from), the copy wrote the innermost key onto the moved key itself and then deleted it: the innermost key's values were gone, with no box and no other copy. The same happened with the target written under another root name (`\HKEY_USERS\<your SID>\...`) and with a longer repeated chain (`A\K\M\K` holding `M\K`, moved into `A\`). Copy (F5) wrote into the key it was copying from.
  - **Now:** such a Copy or Move is refused for that key, before anything is written, with "Name: <key> Error: Can't move a key to itself." (*OK* skips the key, *Cancel* stops). Moving a key into the key above its parent when it does not hold that repeated chain still merges it as before.
  - **Limitation:** the message is the existing "to itself" one. A registry link inside the target pointing into the source is still followed by the copy (rare; fixed by feature 296).

- **The panel's path line or information line could crash the program when memory ran out** (feature 293).
  - **Before:** when the line above a panel (the path) or below it (the information line) had to show a text longer than any it had shown before and memory ran out half-way through making room for it, the line kept using memory it had already given back; the next repaint, the next text or closing the panel could crash the program or damage its memory.
  - **Now:** the line keeps showing its previous text and stays usable; the next longer text, once memory is available, is shown normally. Nothing changes when memory is available.
  - **Limitation:** the low-memory case cannot be produced in the running program; it is checked by unit rules that make each step fail. A dialog's status text and the size field of the path line have similar low-memory defects - recorded for later.

- **Registry Editor: moving a key onto itself under another root name deleted it** (feature 292).
  - **Before:** a key or value moved (F6) into the key that already holds it, written with another root name - `HKEY_CURRENT_USER\Software\X\Key` into `\HKEY_USERS\<your SID>\Software\X\`, or `HKEY_CURRENT_USER\Software\Classes\...` into the same key under `\HKEY_CLASSES_ROOT\` - was not recognised as a move onto itself. The overwrite question named two different paths, and after *All* (or *Yes*) the key with all its subkeys, or the value, was **deleted** - there was no other copy. Copy asked to overwrite instead of refusing, and a Move into one of the key's own subkeys under another root name filled it with copies of itself many levels deep.
  - **Now:** the Registry Editor compares what the registry itself says each key is, so every name of one key (`HKEY_USERS\<SID>` and `HKEY_CURRENT_USER`, `HKEY_CLASSES_ROOT` and its user and machine halves, `HKEY_CURRENT_CONFIG`, registry links) is the same key: such a Copy or Move is refused with the same message as under one root name ("Can't move key or value to itself." / "Can't move a key to itself."), and nothing is deleted. Other copies and moves behave as before.
  - **Limitation:** with `HKEY_CLASSES_ROOT` and one of its halves (or a key held by both halves) as source and target, values are refused even when they would reach the other half, and each key is decided on its own. The run-as-administrator case (moving into `HKEY_LOCAL_MACHINE\Software\Classes`) was checked without administrator rights only - recorded for a person.

- **A long Recycle Bin mask list, Find mask, viewer or compare mask was shortened silently; a long view name too** (feature 291).
  - **Before:** in Configuration > System, "Move following files to the Recycle Bin, delete others permanently", a mask list longer than the program holds (259 bytes - about 86 Chinese or Japanese letters) was cut and stored shorter; a mask dropped from the end no longer matched, so the files it named would have been **deleted permanently** instead of going to the Recycle Bin. In Find, such a "Named" mask was cut and the search found other files (`M*Q` searched as `M*`); Options > Add Current, Manage or Ignore, or choosing a stored option, also left the cut mask in the field. The viewer's text / hex mode masks and the Compare Directories ignore masks were stored cut, and renaming a view in Configuration > Views kept only the first 29 bytes of the name.
  - **Now:** each of these refuses the text with "The path specified is too long." and leaves it whole in the field; nothing shorter is searched for or stored. A view name that does not fit is refused and the view keeps its name. Text that fits behaves as before.
  - **Limitation:** a refused view name is not kept - press F2 and type a shorter one. A refused compare mask can sit in a field that is switched off (check its box to edit it). The Find dialog's "Containing" text, the target path and mask of Unpack with an external unpacker, the User Menu's names to compare and the Change Icon file name are still shortened; they are recorded for later.

- **Adding a file into a ZIP that holds names differing only in case could replace the other one** (feature 290).
  - **Before:** in a ZIP that holds, for example, `A.txt` and `a.txt`, or folders `D` and `d` (made in a case-sensitive folder, by WSL, or on Unix), copying or moving a file into it matched the existing files ignoring case. Copying `x.txt` into folder `d` asked to overwrite `D\x.txt` - a file in the other folder, not shown where you were - and *Yes* deleted it; adding `a.txt` asked twice and, after *Yes* to both, only the new `a.txt` was left, `A.txt` was gone. In a ZIP made on Unix the new file could replace `A.txt` instead of `a.txt`.
  - **Now:** in such an archive a file you add replaces only the file of exactly its name, after the usual question; the other one keeps its content. Archives without such names behave as before.
  - **Limitation:** in such an archive a name that differs from an existing one only in case (`B.txt` beside `b.txt`) is added as a second file without a question. An archive holding two names that Windows treats as different but the older comparison took for one (e.g. `ĥ.txt` and `Ĺ.txt`) is treated the same way.

- **A CD or USB drive named in another script showed as question marks in the Change Drive menu** (feature 289).
  - **Before:** the label of a CD / DVD and the name of a removable drive were asked of Windows in the system's code page, which turns every letter outside it into `?` before the program sees it - a disc labelled `Диск` on a Czech or English system showed as `????` in Alt+F1 / Alt+F2 and the drive bar tooltip. The same held for the type name of folders in the *Type* column ("File folder") when the Windows display language is outside the code page. The program's own words in the drive list ("Local Drive", "Network", "As Other Panel", the free space, …) and the type of the `..` entry were also code-page text where everything else is Unicode.
  - **Now:** these names and words come from Windows and the language file as Unicode and are shown exactly; a long name is never cut. Where they showed correctly before, they look the same.
  - **Limitation:** checked on fixed drives in English and Czech (the stored texts are Unicode, the display unchanged); a real CD, a USB stick and a display language outside the code page were not available - recorded for a person.

- **FTP: a new name reached an old (code-page) server garbled, and a name seen on one server was sent wrongly to another** (feature 288).
  - **Before:** on an older FTP server whose names are in the system's code page (not UTF-8), a folder you created, the new name of a rename or an uploaded file with letters outside ASCII (`nový`, `čaj.txt`) arrived as UTF-8 and the server stored a garbled name (`novĂ˝`). And a name the program had once seen in the code page on one server was sent in the code page to every server: after browsing an old server, deleting, renaming or downloading a file of the same name on a UTF-8 server failed with "550 No such file".
  - **Now:** the program learns each server's encoding (by its address, port and user name) from the names its listings show: a server whose listings show only code-page names gets new names in the code page; a UTF-8 server gets UTF-8; what one server showed no longer decides another. Names of UTF-8 servers and names taken from a listing go as before.
  - **Limitation:** until a listing shows a name with letters outside ASCII, a server is unknown and gets UTF-8 (a folder created or a path typed right after connecting to an old server still arrives garbled there; it stays reachable under that name later). One file with a code-page name on a UTF-8 server whose other names are plain ASCII makes the program take that server for an old one. The program does not ask the server (the FTP command `FEAT`) - that would be a new command sent to every server. A name the code page cannot hold exactly (e.g. Chinese, or `señor` in the Central European code page) still goes in UTF-8 - never as a look-alike such as `senor`, which would be another file. What was learned lasts until the program ends.

- **Registry Editor: copying or moving a key onto a key of the same name never warned that the class name would be lost** (feature 287).
  - **Before:** when the target already held a key of the same name with another *class name* (a rarely used attribute of a registry key), F5 / F6 merged the contents into it without a word - the target kept its own class name and, with Move, the source key was deleted. The warning "Class name of the key cannot be copied to the target key" was written for this case but compared the source key with itself, so it never appeared (in Open Salamander as well).
  - **Now:** the warning appears before that key's contents are copied, naming the key - for the copied key itself or for any subkey that meets such a key in the target: *Cancel* stops the operation, *Yes* continues as before, *All* stops asking for the rest of the operation. A Move stopped this way loses nothing: the key in question and the keys above it stay at the source (a key is deleted there only after it was moved whole). Copying into a key that has no key of that name, or one with the same class name, is unchanged.
  - **Limitation:** when the warning comes for a subkey, what was already copied above it stays in the target after *Cancel*. Windows cannot change the class name of an existing key, so the target keeps its own after *Yes*.

- **A folder picked in Browse For Folder could come back as another folder, and a long network location as itself** (feature 286).
  - **Before:** in the Browse For Folder dialog (Change Drive > Network, the browse of a Copy / Move target, Find, the User Menu, Configuration > Drives, plug-ins), a folder whose path is long in letters outside ASCII (more than 259 bytes in UTF-8, e.g. about 85 Chinese letters) came back in the system's code page - letters turned into `?` or look-alikes, another folder - and was taken without a word. A network location (a folder shortcut) whose target is that long was not followed: the location's own folder came back instead.
  - **Now:** both are refused with "The path specified is too long." and nothing is picked - the field or panel keeps what it had. Folders and network locations that fit come back whole, as before.
  - **Limitation:** such folders still cannot be picked there (the callers, plug-ins included, hold the result in 260 bytes); a folder of 260 or more characters cannot be selected in the dialog at all (Windows). The network-location case was checked by unit tests against real folder shortcuts; the dialog with a real network location is recorded for a person.

- **A server that wants a name and password before it lists its shares showed only "Access is denied"** (feature 285).
  - **Before:** `\\server\` in Change Directory (and, since feature 284, Backspace or *Go to root* in the root of a share) showed "Error: (5) Access is denied." when the server lists its shared folders only to a signed-in user, and stopped there - while a full path `\\server\share` in the same case offers Windows' sign-in dialog.
  - **Now:** the same Windows sign-in dialog appears; after you sign in, the server's shares are listed and you pick one. Cancel in the dialog leaves everything as it was; a failed sign-in shows the same message as for a full share path. The dialog is offered once: if the server still refuses the list after a sign-in, its error is shown. The program sees no name or password - Windows asks for them and keeps them only if you choose so in its dialog.
  - **Limitation:** checked with a test switch of the development build in place of Windows' dialog and of a refusing server (also with a server name in Chinese letters); Windows' real dialog on a real file server is recorded for a person.

- **Backspace and Go to root did nothing in the root of a network share** (feature 284).
  - **Before:** in `\\server\share` the panel listed no `..` entry, Backspace and the *Parent directory* command did nothing, and *Go to root* opened the same share root again - the way to another share of the same server was typing `\\server\` into Change Directory (feature 125).
  - **Now:** the root of a share lists `..`; it, Backspace, *Parent directory*, *Go to root* and *Open in other panel* on `..` show the server's shares under the directory line, as Change Directory does with `\\server\`: pick one to open it, Esc to stay. A server that refuses the list shows its error and the panel stays. Dropping files onto that `..` is refused, as nothing can be stored at `\\server\`. With a Network plug-in installed, its `net:` panel still opens instead.
  - **Limitation:** holding Backspace now ends at the share list instead of stopping at the share's root; a server that lists no folder share answers "A share name is missing in the path specified". Checked against this computer's own shares (`\\localhost`) with the list given by a test switch of the development build; a real file server, Esc in the wait window and dropping onto `..` are recorded for a person.

- **A file mask like `*.čtx` missed `A.ČTX`, and `*.ĥ` converted or selected `x.Ĺ`** (feature 283).
  - **Before:** a mask made of `*.` and an extension with accented letters compared the extension byte by byte through the system's code page. It missed the other case of an accented letter (`*.čtx` did not find `A.ČTX`, nor a name written with a separate accent mark), an exclusion like `|*.čtx` excluded nothing, and on some systems two different letters counted as one - with a Czech system locale `*.ĥ` matched `x.Ĺ`, and Convert rewrote that file. The same masks are used by Select / Unselect, the panel filter, Find, Copy / Move masks and the Recycle Bin masks (a file the mask missed was deleted permanently instead of being recycled).
  - **Now:** such a mask matches whole letters without regard to case, as every other mask with accented letters already did; masks made only of ASCII letters work exactly as before.
  - **Limitation:** a mask with an accented extension is matched a little more slowly than an ASCII one (noticeable only with long lists of such masks). Archive associations by extension still use the code page for accented extensions (the shipped ones are ASCII).

- **A file could be left renamed to "salNNN" without a word after a copy, a new folder or an unpack** (feature 281).
  - **Before:** when a new file or folder had a name that is only the short (8.3) name of another one - for example `LONGFI~1.TXT` next to `longfilename.txt` - the program moved the other one aside to a temporary name like `sal3F0`, created the new one and moved the other one back. When another program (a virus scanner, an indexer) held it at that moment, it stayed under the temporary name: copying a file or a folder (F5), Create Directory (F7), Edit New File and unpacking from an archive showed only the copy's own error, and nothing said where the other file was. PictView's and the Renamer's rename gave up on the first failed attempt to move it back.
  - **Now:** the move back is retried for about a second on every route, and when it still fails an "Error Renaming File" message shows the whole path of the `salNNN` entry and the reason - also after you cancel the copy, and for plug-ins that create files through the program (FTP, SFTP, the Renamer). Quick Rename's and F6's message shows a long path whole now too.
  - **Limitation:** the message names the temporary entry, not the file it was (open it to see); it is not shown while the program is closing (a shutdown, "Cancel all operations"). The failure itself needs another program to hold the file for that moment, so it was tested with a test switch of the development build; PictView's rename and FTP / SFTP were checked by reading.

- **A User Menu command could run on the parent of a panel's folder, or run for some selected files before refusing a long name** (feature 280).
  - **Before:** with a panel in a folder whose path has 260 or more bytes (in UTF-8; about 87 Chinese letters already), a User Menu command using `$(FullPathLeft)`, `$(FullPathRight)` or `$(FullPathInactive)` could get the folder's parent - another folder - or said that the variable is "not defined". A command run without a shell over several selected files ran for the files before the first one with a too long name, then refused it. `$(ListOfSelectedFullNames)` refused a list that fits as "too long", and a too long name to compare opened the compare dialog with an empty field and no reason.
  - **Now:** every value the User Menu inserts is whole, or the command is refused with "Cannot finish operation because of too long name." before anything runs; the list of selected full names holds long names whole. A command started without a shell that fails to start keeps the panel's selection, as before.
  - **Limitation:** files and folders whose full name has 260 or more bytes still cannot be used with the User Menu (refused). A command run without a shell now starts nothing when any selected file is refused while preparing (also on Cancel at a missing environment variable), as a command run through a shell always did. A list command is refused when the first selected file's full name is too long. The Find window's route was checked by reading (recorded for a person).

- **A folder uploaded again into an upload-only SFTP folder failed with "Cannot create directory"** (feature 279).
  - **Before:** in a server folder that accepts uploads but does not show its content (an "upload" right without "list", hosted drop boxes), a local folder that had been uploaded there before failed as a whole: "Cannot create directory ...: SFTP error 4: Failure", and none of its files were sent.
  - **Now:** its files are sent, each only if no file of that name is there (as for files uploaded alone into such a folder). When the server confirms nothing of the folder - an empty folder, a file of that name in the way, a folder that cannot be entered - one box names the folder and says that the server does not show whether it is there (or that it is not there), and a Move keeps the local folder; a Move removes a local folder only when something of it was confirmed to arrive.
  - **Limitation:** a file of the folder that the server refuses for want of a right still shows its own box (an upload-only service answers so for a file that is already there); checked against a test server modelling such a folder and against OpenSSH, not against a real upload-only service (recorded for a person).

- **The Registry Editor's Find with a regular expression could miss text at the end of a name or value with accented letters** (feature 278).
  - **Before:** on Windows set to use UTF-8 for the system (the "Beta: Use Unicode UTF-8" option) or to a Chinese, Japanese or Korean system locale, a regular expression searched only part of a key name, value name or text value that contained letters taking more than one byte - for example, `bar` did not find `čččč bar` - or searched leftover bytes of an earlier text in its place. Other system locales (such as Czech or Western European) were not affected.
  - **Now:** the whole text is searched; a text that cannot be converted for the search is skipped instead of being searched as leftover bytes.
  - **Limitation:** checked by tests with each code page; the Find window itself was tried only with a Czech system locale (a check with the UTF-8 option is recorded for a person). Viewing (F3) such a text value can still show it cut on those systems (recorded for a later fix).

- **Copying an FTP folder whose server path is very long could download another folder's files under its name** (feature 277).
  - **Before:** when the server reported a folder's path longer than 300 bytes - in the form German AIX servers use (`257 '/path' ist das aktuelle Verzeichnis.`), or from an older server with accented folder names whose path grows longer in UTF-8 - the FTP plug-in cut the path and took the cut one, an ancestor folder, as the folder it was in. Such a path appears, for example, for a link to a deeply nested folder. After a reconnect, copying the folder downloaded the ancestor's files under the deep folder's name. A path of exactly 300 bytes in the usual form was refused, although it fits.
  - **Now:** a path that does not fit is refused with "Error Getting Working Path On Server", as the usual form already was, and nothing is read from or written to another folder; a path of exactly 300 bytes is accepted. Also: the Create Directory report to the upload's folder cache, AS/400 member names used as download names and the upload's size estimate of a linked file no longer work on a cut name or path, and the lock that keeps two operations off one server file now compares file names by the Windows rule (`Č.txt` and `č.txt` are one file on a case-insensitive server).
  - **Limitation:** server paths longer than 300 bytes are still not supported (refused). The AS/400, OS/2 and VMS parts were checked by reading only. Folder names on case-insensitive servers are still compared by the code-page rule (recorded for a later fix).

- **Moving the cursor onto a file with a very long name showed "Expanded string is too large."** (feature 276).
  - **Before:** when the cursor landed on an archive file with a long name - for example 200 Chinese letters - an error box "Expanded string is too large." appeared (sometimes twice), and the information line below the panel kept describing the previous file. The same happened on disks that do not keep short (8.3) names. The information line names the file twice by default (its name and its short name, which is the name itself when there is no short one), and the text did not fit.
  - **Now:** no box appears; the information line describes the file - its name, size, date, time and attributes - whatever the length of its name. A malformed Information Line content (Configuration) still reports its error once.
  - **Limitation:** an Information Line content with very large widths (such as many `$(FileSize:9999)`) can still be too large and reports it as before. A plug-in that fills the information line itself keeps its own limit.

- **Viewing or editing an archive file whose path inside the archive is long still said "resulting filename is too long"** (feature 275).
  - **Before:** F3 (View) and F4 (Edit) refused a file whose folders and name inside the archive took 520 bytes or more - for example a name of about 172 or more Chinese letters at the top of the archive, or a shorter one inside folders with long names - although its temporary copy would fit. F5 (Copy) extracted such files.
  - **Now:** F3 and F4 open such files with ZIP, 7-Zip and TAR archives (and the other archive types the program ships), and an edited file goes back under its whole path, which the Archive Update list shows whole. The only length limit left is the temporary copy's: a name too long for the temporary folder is refused as before. The CAB plug-in refuses a path that does not fit its buffer with a message instead of cutting it (no real cabinet holds such a path).
  - **Limitation:** *Copy Selected To...* in the Archive Update dialog refuses an edited file whose target path would be longer than 259 characters (Update All works). Editing was tried with ZIP and 7-Zip archives; ISO images and CAB archives were checked by reading only.

- **Create Directory (F7) refused a new folder's name in a deep folder with "The path specified is too long."** (feature 274).
  - **Before:** a name typed without a path was refused whenever the folder's path and the name together reached 260 bytes - in a deep folder, or for a long name in letters that take three bytes each (for example a Chinese name of 87 or more letters, even in a short folder). Typing the full path worked. A name longer than any file system takes got the same message, which blamed the path.
  - **Now:** the folder is created from a typed name up to the program's path limit (as Edit New File, feature 259); a name longer than 255 characters is refused with "Cannot finish operation because of too long name." before anything is created, and a path over the program's limit with "The path specified is too long."; the dialog comes back with the text.
  - **Limitation:** a new folder whose name is 260 bytes or longer is created but not selected afterwards.

- **Copying from a TAR folder opened by a path typed in another case copied nothing** (feature 273).
  - **Before:** a folder inside an archive can be opened by typing its path - on the command line, in Change Directory (Shift+F7) or from a hot path - also in another case than the archive spells it, for example `archive.tar\DOCS` for the folder "Docs". The panel listed the folder but kept the typed spelling, and in a TAR archive (also .tgz, .tbz and the other formats of the TAR plug-in) Copy (F5) of its files then extracted nothing: the target stayed empty and no error was shown. 7z archives copied the files.
  - **Now:** the panel enters the folder under the archive's own spelling (the directory line shows `archive.tar\Docs`), and copying its files extracts them in every archive format. Archives that hold names differing only in case, and folders entered by Enter, behave as before.
  - **Limitation:** in an archive that holds names differing only in case in some other folder, a path typed in another case still opens the archive's root instead of the folder; copying files from disk into an archive by typing the target as `archive.7z\DOCS` may still create a second folder "DOCS" beside "Docs" (suspected, not yet measured). Both are recorded for a later fix.

- **Changing the attributes of a file symbolic link compressed or re-dated the file it points to** (feature 272).
  - **Before:** *Change Attributes* on a file symbolic link (also through a selected folder with "Include subdirectories" holding such a link, and the Compress / Uncompress commands) set the compression and the dates of the file the link points to - also a file outside the selection - not of the link. The link kept its own state. Encrypt / Decrypt would have encrypted or decrypted that file too. Feature 253 had fixed this for junctions and directory links only.
  - **Now:** compression and dates change on the link itself; the file it points to keeps its own. Encrypting or decrypting a file link is refused with "Error Changing Encryption" (Skip goes on with the other items), as for a junction. Plain files, cloud placeholder files (OneDrive and similar) and other special files that are not links work as before.
  - **Limitation:** the refusal of encryption has not yet been tried on a real machine with file encryption set up.

- **In a ZIP archive holding names that differ only in case, deleting or copying one of them could also take the other** (feature 271).
  - **Before:** a ZIP made on Windows from a case-sensitive folder (for example by WSL or a .NET program) can hold both "a.txt" and "A.txt", or folders "D" and "d". The program showed "D" and "d" as one folder, so copying or deleting it took both; Hide Selected Names on one twin hid both, and Store / Restore Selection of one twin selected both. In a ZIP made on Linux or macOS, which already showed the two folders apart, copying only folder "d" also extracted the files of "D", and **deleting only folder "d" also deleted the files of "D"** from the archive.
  - **Now:** a ZIP that holds such names shows them apart, like a ZIP made on Linux: each twin is selected, hidden, copied and deleted alone, and folders "D" and "d" stay two folders, each copied or deleted with only its own files - also in ZIPs made on Linux or macOS. A ZIP without such names behaves as before (for example, a folder can still be opened by typing its name in another case).
  - **Limitation:** adding a file into such a ZIP still takes the twins for one name: adding "a.txt" asks whether to overwrite "A.txt" too, and adding into folder "d" asks to overwrite a file of the same name in "D" - answering Yes replaces that other file (recorded for a later fix). Pasting a twin from such a ZIP through the clipboard has been checked by reading only; a person has not yet tried it.

- **A long Select, Unselect or Convert mask, a long filter, volume label or hot path name typed in place was shortened silently and used** (feature 270).
  - **Before:** these fields hold up to 259 characters, but the program keeps their text in a buffer of 260 bytes, and letters such as Chinese take three bytes each. Text that fitted the field but not the buffer was cut at a whole letter without a word: a Select or Unselect mask of 87 or more Chinese letters selected other files (which a following Delete or Move then acted on); Convert converted files the typed mask does not match; Change Filter stored a shorter filter, also with "Don't use filter"; Drive Information tried to write a shorter volume label; renaming a hot path in place (F2 in Configuration > Hot Paths) stored a shorter name, and a second F2 on the row started from the shortened text.
  - **Now:** each of these refuses such text with "The path specified is too long." and keeps the dialog open with the whole text in the field; nothing is selected, converted, stored or written. A hot path renamed in place keeps the whole name until OK, which then refuses it with the hot path selected and its name shown whole (as for a name typed into the Name field). Text that fits behaves as before.
  - **Limitation:** other mask fields still shorten such text - the Recycle Bin masks of Configuration > System, the Find dialog's "Named" field, the viewer's text and hex masks and the compare ignore masks (recorded for a later fix; the Recycle Bin case can delete such files permanently instead of moving them to the Recycle Bin). A volume label with letters outside the system's code page is still written in the code page (recorded for a later fix).

- **The FTP client showed and downloaded a file name with an unpaired surrogate under another name, and uploading such a file again overwrote the server's copy without asking** (feature 269).
  - **Before:** Windows allows a file name with an unpaired UTF-16 surrogate (made by some programs; such names cannot be typed). Uploaded to an FTP server that keeps names in UTF-8 byte for byte (a typical Linux server), the name arrived intact, but the next listing read it in the system's code page: the panel showed another name ("a" + 3 other letters + ".txt" on a Czech Windows), a download created a local file of that other name, and uploading the same file again did not see the server's file - with the default "ask" setting there was no "Target File Already Exists" question and the server's file was overwritten.
  - **Now:** such a name is listed as it is: the panel shows it, a download creates the file under the same name (also for a folder), and an upload or download over a file of the same name asks first. Names in UTF-8 and names of older servers in the code page are read as before.
  - **Limitation:** on an older server that sends names in the code page, a name whose bytes happen to look like such a surrogate (in the Czech code page "í" followed by a no-break space and "€", for example; very rare) is now listed as a surrogate name, and uploading a local file of its real name creates a second file next to it instead of asking (nothing is overwritten).

- **A damaged entry in the viewers, editors or User Menu configuration erased every entry after it** (feature 268).
  - **Before:** at start-up the program read the lists of viewers, alternative viewers, editors and User Menu items only up to the first damaged entry - one with a required value missing or of the wrong type, for example after a hand edit of the registry or an imported .reg file. The entries after it were not offered, and when the program was closed it saved the lists as it had read them, so those entries were gone for good - without a word (a value of the wrong type showed one "Error Loading Configuration" box). A damaged first entry cost the whole list.
  - **Now:** the damaged entry is left out and every entry after it is loaded and saved. In the User Menu, a damaged item that began a submenu is left out together with that submenu's end, so the items inside move one level up; a damaged submenu end is replaced by a plain one, so the submenu still closes where it did. Lists without damage load exactly as before.
  - **Limitation:** the damaged entry itself is not kept. Each value of the wrong type still shows its own "Error Loading Configuration" box at start-up. A gap in the numbering of the entries still ends a list there. The settings import (Import Settings from Salamander) still stops at a damaged entry of these lists in the source configuration (recorded for a later change).

- **PictView never turned photos taken with the camera held upright, and its Exif information command never opened** (feature 267).
  - **Before:** a phone or camera photo taken upright is stored sideways with an orientation tag in its Exif block. PictView showed every such photo lying on its side, although its setting "Autorotate EXIF JPEG images (digital camera pictures)" (on by default) promised to turn it. File > Exif information (also in the viewer's right-click menu) stayed unavailable for every picture. Both had been switched off by mistake since the viewer got its built-in image engine.
  - **Now:** with that setting on, a JPEG photo is shown the way its orientation tag says - turned by a quarter or half, or mirrored, for all eight values of the tag, also when its name has letters outside the system's code page. File > Exif information is available for a JPEG with an Exif block and lists its tags (camera, date, exposure, orientation...); for a picture without Exif it stays unavailable. A photo is now turned by its tag even when the picture size recorded in the tag differs from the picture (PictView used to make an exception there, which showed many correctly tagged photos wrong). Update Thumbnail behaves as before.
  - **Limitation:** only JPEG files: TIFF and camera raw files are still shown as stored and get no Exif command (recorded for a later change). Whether the menu item looks enabled or grayed has been checked through the command only; a person has not yet looked at the menu.

- **Closing the File Comparator while it was still comparing two binary files could show a stray "cannot access the file" box** (feature 266).
  - **Before:** when the comparator's window was closed while a comparison in the hex view was still running, a file error the view had just reported (and not yet shown) could appear as an error box with Retry / Cancel over the closing window, and Cancel then asked whether to close the comparison - although the window was already going away. The timing was narrow.
  - **Now:** once the window has begun to close, such a pending error shows no box and the window closes. Errors reported while the window stays open show their box as before.
  - **Limitation:** the narrow timing could not be reproduced on purpose; the fix was checked by reading the code and by an independent review. Exiting the program while a Disk Map shell command runs, and answering "force it to unload?" Yes, still ends the map's work at once, as in every release (no crash; a Delete confirmation still waiting keeps the file, but a confirmed Delete or Paste already in progress is cut off; recorded for a later decision).

- **A remembered network drive whose path has letters outside the system's code page, or a long path, could not be reconnected** (feature 264).
  - **Before:** a remembered (persistent) network drive that Windows did not reconnect at sign-in is shown disconnected in the Change Drive menu and on the drive bars. Picking it, or opening a folder on it, reconnected it with its remembered path converted to the system's code page and cut at 259 bytes. A path with Cyrillic or Chinese letters on a Czech or English Windows (every such letter became "?"), or a path longer than 259 bytes on a double-byte code page, was handed to Windows wrong: the drive stayed disconnected and the program said "The path or file name "Z:\" is invalid." Since this version shows such a path exactly in the menu (feature 246), the failure was easy to run into.
  - **Now:** the drive is reconnected to exactly the path Windows remembers, whatever letters it holds and up to the longest path Windows accepts for a connection (259 characters). The saved user name and network provider are used as before, the "trying to reconnect, press Esc" window still lets a slow reconnection be cancelled, refused credentials still bring Windows' password dialog, and an unreachable server still reports Windows' own error (for example "The network path was not found"). Drives with ordinary paths reconnect as before.
  - **Limitation:** the password dialog, Esc and a saved user name of another account have been checked by reading only; a person has not yet tried them with a password-protected share. Logging in to a UNC path (\\server\share without a drive letter) whose share name has non-ASCII letters still goes through the code page (recorded for a later fix).

- **A configuration file imported at start-up could write and delete registry keys of other programs** (feature 263).
  - **Before:** at every start the program imports config.reg from its folder or from %APPDATA%\Tandem Commander, or the file given with `-C`. It wrote every key the file named - also keys of other programs or of HKEY_CLASSES_ROOT - and a line such as `[-HKEY_CURRENT_USER\Software\<other program>]` deleted another program's settings. When the file also held Tandem Commander's settings this happened without any message; a file without them was imported after the question "Do you want to import it anyway?".
  - **Now:** only Tandem Commander's own key (HKEY_CURRENT_USER\Software\Tandem Commander\Settings since feature 343; a file exported by 0.1.x names the former `0.1` key and is imported into `Settings`) may be written or deleted. A file that names any other key, or holds no Tandem Commander settings at all, is refused as a whole with "Unable to import the specified file. It is not a configuration file." before anything is written, and the question is no longer asked. Files exported by the program, and the settings backups of the settings import, import as before.
  - **Limitation:** the message does not say which line of the file caused the refusal (recorded for a later change), and a refused file is refused again at every start until it is corrected or removed. A configuration file that also sets something outside the program's key (for example file associations) is no longer applied at all.

- **The Code Viewer showed a DOS (CP852), ISO-8859-2 or other single-byte text in another code page with wrong letters, and offered no way to fix it** (feature 262).
  - **Before:** the Code Viewer (the default F3 viewer for source and text files) read a file without a byte order mark that is not UTF-8 or UTF-16 only in Windows' code page. A batch file written in DOS code page 852 on a Central European Windows showed "Pý˘lię §luśouźkě…" instead of "Příliš žluťoučký…". Its Encoding menu (F8) offered only UTF-8, UTF-8 with BOM, UTF-16 LE / BE and the system code page; the only way to read such a file was the built-in viewer.
  - **Now:** View > Encoding also lists every conversion table of the built-in viewer's Convert menu (ISO-8859-2, CP852, MAC CE, Kameničtí, KOI-8 and the others, in the same order). Choosing one shows the open file through it, as the built-in viewer does, and the status bar names the table. F8 / Shift+F8 step through the whole list. A table chosen from the menu is remembered, also after a restart, and used for the next file that is not UTF-8 or UTF-16; choosing *System code page* forgets it. Stepping with F8 changes only the open file. Until a table is chosen, files are read exactly as before.
  - **Limitation:** the Code Viewer does not recognize the code page by itself (the built-in viewer's *Auto-Select*) and has no separate *Set as default* command (recorded for a later change). A remembered table applies to every later single-byte file, including files in Windows' code page, until *System code page* is chosen again. On a Windows set to use UTF-8 for non-Unicode programs, the tables do not give readable text (the built-in viewer is limited the same way). The letters on screen have been checked by tests only; a person has not yet read them in the program.

- **In a folder that tells a.txt and A.txt apart, Compare Directories paired the wrong file, and the viewer's next / previous file, the User Menu's compare names and Ctrl+X could pick the other one** (feature 261).
  - **Before:** a case-sensitive folder (WSL, or one made case-sensitive with `fsutil`) can hold two files whose names differ only in case. Compare Directories paired a.txt on one side with A.txt on the other: both files of the pair could be marked although an identical A.txt existed, an identical file could be marked different, and two sub-folders holding other names (aB.txt / Ab.txt against ab.txt / AB.txt) were reported identical. After another program added a file to the folder, the viewer's next / previous file could start from the other twin (showing A.txt again, or skipping a.txt). The User Menu's second compare name and the ghosted "cut" mark in the other panel took the first name equal ignoring case.
  - **Now:** each of these takes the file with exactly the same name. Compare Directories pairs a.txt with a.txt; where a folder holds such twins, a name differing only in case is paired only when neither side has a twin of it. Without twins nothing changes: "Readme.txt" and "README.txt" are still one name.
  - **Limitation:** in ordinary folders, a pair differing only in case can still be missed when the folder also holds the same name with a soft hyphen or in a decomposed Unicode form (as before; recorded for a later fix). The Find window's next / previous file still takes the first name equal ignoring case. Ctrl+X and the User Menu have been checked by unit tests only; a person has not yet tried them in the program.

- **Viewing or editing an archive file with a long name said "resulting filename is too long", and a .gz file with a long stored name was extracted under a cut name** (feature 260).
  - **Before:** F3 (View) and F4 (Edit) of a file inside an archive whose name has about 70 or more Chinese or Japanese letters (or about 105 Cyrillic letters, with the usual Windows temporary folder) - a name Windows accepts - failed with "Unable to unpack file from archive to temporary directory because resulting filename is too long." The program limited its temporary copy to 259 bytes instead of what Windows allows. A .gz file stores the original file name; the program kept only its first 259 bytes, so such a file was listed and extracted under a shorter name, and a name cut inside a letter came out garbled.
  - **Now:** F3 and F4 work for such names (feature 275 removed the remaining limit of about 170 Chinese letters) and the edited file goes back into the archive under its whole name. The temporary copy's path may be as long as Windows allows (259 characters; an emoji counts as two). A .gz file's stored name is read whole; when it is longer than any file name Windows allows (255 characters), the file is refused with the system's "The filename or extension is too long." and nothing is extracted. Short names work as before.
  - **Limitation:** a name too long for the temporary folder is still refused with the same "too long" message (a path inside the archive of 520 bytes or more no longer is - feature 275). Plugins that ask the program for a temporary copy of their own files keep the old 259-byte limit. Folders with long names inside archives are still not listed (each archive type says so when it opens). Editing was tried with ZIP archives only.

- **Pasting a file with a long name into its own folder said "Cannot copy a file to itself.", and Edit New File refused paths of 260 bytes or more** (feature 259).
  - **Before:** when Paste (Ctrl+V) put a copy of a file or folder into the folder it came from and the copy's name ("name - Copy.txt") reached 260 bytes, the program dropped the name and reported "Cannot copy a file to itself." - also for names Windows accepts, such as 84 Chinese letters + ".txt". Edit New File (Shift+F4) refused with "The path specified is too long." every file whose full path was 260 bytes or longer: a short name in a deep folder, a typed long path, or a name of 100 Chinese letters. Pasting or dropping files into an archive or a plugin's file system could, on low memory, fall back to a name in the system's code page, and a source folder too long for the program was reported as a Unicode problem.
  - **Now:** the copy name is built whole. When it would be longer than Windows allows for a name (255 characters; an emoji counts as two), the "name is too long" question appears (Skip / Skip all / Focus / Cancel), and nothing is copied over its source. Edit New File creates files in folders of any length the program supports. A name longer than Windows allows gets "Cannot finish operation because of too long name." and the dialog returns with the text. Paste or drop into an archive or plugin file system never uses a code-page name: it does nothing when a name cannot be converted, and says "The path specified is too long." for a source folder that is too long.
  - **Limitation:** a name with a zero-padded number, such as "x (001).txt", is refused as too long at its first too-long copy name, even when a later numbered one would fit. A new file whose name is 260 bytes or longer is not selected in the panel after Edit New File. Pasting a long name has been checked by unit tests only; a person has not yet tried it in the program.

- **SFTP: uploading into an upload-only ("drop") folder always failed with "Permission denied"** (feature 258).
  - **Before:** on a server that lets an account create files in a folder but not look at them (an upload-only folder on SFTPGo or a hosted drop box), every Copy or Move into that folder failed with "Permission denied" before anything was sent: the program could not find out whether a file of that name was already there. The question before replacing a server file did not say what a replacement cannot keep. A temporary file `.tcpart-…` left when the connection was lost during an upload stayed on the server; nothing offered to remove it.
  - **Now:** a file is uploaded into such a folder when no file of that name is there; an existing file is never touched (the upload fails and says why). Where the server will not report the size of the uploaded file, its confirmation of every byte counts instead. A failed upload there removes its partial file where the server allows it, or says that one may remain. The overwrite question says that other hard links to the file keep the old content and that its ACL and extended attributes are not carried over. The next upload over the same connection offers to delete temporary files left by a lost connection. Uploads into ordinary folders work as before; a write-only folder on OpenSSH already worked.
  - **Limitation:** in such a folder an existing file is protected only by the server's "create only if new" rule; a server that ignores that rule lets the upload replace the file (its old content is lost; the new file is complete). A folder uploaded into such a folder a second time still fails with "Cannot create directory" (the server does not show that it is already there). Temporary files left before the program was closed, or by another computer, are not looked for. Hard links and ACLs are only stated, not kept (SFTP version 3 cannot report or set them). The drop folder was tried with a test server that behaves like one, not yet with SFTPGo or a hosted service.

- **The Registry Editor's Find could miss a whole word on the second line of a list, and searched other bytes for an accented letter in quotes of a HEX pattern** (feature 257).
  - **Before:** with "Regular expression" and "Whole words" checked, a word on the second or a later line of a multi-string value was judged by the letters of the first line: "foo bar" on the second line was not found for `bar`, while "xxbar" was. An empty regular expression with "Whole words" found nothing. In HEX mode, a letter inside `'...'` that takes more than one byte in the system's code page (every accented or non-Latin letter when Windows uses UTF-8 for non-Unicode programs, Japanese or Chinese letters on such systems) was searched as a zero byte.
  - **Now:** whole words are judged on their own line, an empty regular expression finds everything as an empty text does, and a quoted letter is searched as all its bytes in the code page - the same bytes a plain-text search uses. A pattern that becomes too long is refused as before. Searches without these options work as before.
  - **Limitation:** on systems that use UTF-8 or an East Asian code page for non-Unicode programs, a regular expression can still miss the end of a text with accented letters (recorded for a later fix). "Whole words" still counts only spaces, not punctuation, as word boundaries. The UTF-8 case has not yet been tried in the program by a person.

- **In a popup menu, typing the hot key of an item named in another alphabet could run another item, or nothing** (feature 256).
  - **Before:** a context menu, the User Menu or a plugin's menu took the typed key in the keyboard layout's code page. A hot key outside it (a Cyrillic letter on a Czech Windows, a Japanese letter typed through the IME) never matched, and a letter the code page could not hold ran the item whose hot key is "?". Shell extensions that draw their own menu items (TortoiseSVN) were never told which key was typed, so their hot keys did nothing. In the Find window, Alt + the hot key of a hidden option only opened the Options part when that hot key was an English letter or a digit.
  - **Now:** popup menus compare whole letters, so the item whose hot key was typed is chosen. Shell extensions get the typed letter and can select or run their item. The Find window also opens Options for an accented or non-Latin hot key. English hot keys and every other key work as before.
  - **Limitation:** a letter typed with the menu bar active before any menu opens (after F10) still goes through the code page. In the panel's background menu, in the New submenu and in the Find window's result menu, shell extensions still cannot answer a typed key (recorded for a later fix). Real keyboards, input methods and TortoiseSVN have not yet been tried by a person.

- **The Batch Renamer's regular expressions could refuse a rename, or replace the wrong letter, in names with accents or non-Latin letters** (feature 254).
  - **Before:** with "Regular expression" checked, `.`, a bracket class such as `[ž]` or `[^l]`, `\w`, `[[:alpha:]]` or an empty match could take only part of a letter. The rename was then refused with "(123) The filename, directory name, or volume label syntax is incorrect". `а\b` on "Жаба.txt" replaced the first "а" instead of the last ("ЖAба.txt"). `ž+` repeated only part of the letter, a look-behind stepped into the middle of one, and the escape `\xC5\xBD` did not match "Ž" when case-insensitive. The plain "Whole words" search treated an accent written as a separate character as the end of a word, so "Cafe" → "Tea" turned "Café" into "Teá". A case-insensitive search did not match the final sigma "ς" with "Σ".
  - **Now:** expressions work on whole letters: classes, `.`, `\w`, `\d`, `\s`, POSIX classes, `\b`, quantifiers, look-behind and empty matches. Accents written as separate characters and letters outside the Basic Multilingual Plane (rarer CJK characters, for example) count as parts of a word. Escapes such as `\xC5\xBD` or `\ž` give one whole letter, and a range such as `[à-ž]` covers the letters between. "ς" and "σ" are one letter when case-insensitive. The Search / Replace / New name histories no longer merge two entries that differ in a letter. Expressions and names made only of plain English letters work as before.
  - **Limitation:** a case-insensitive range compares the lower-case letters, so `[Ж-ж]` can match fewer letters than the same range case-sensitive. A letter whose upper and lower case differ in length (e.g. "İ") still matches only in its own case. An escape for half a letter (`\xC5` alone) never matches part of a letter. The look-behind `(?<=ab|ž)` is now refused as "not fixed width".

- **Changing the attributes of a junction compressed or re-dated the folder it points to** (feature 253).
  - **Before:** *Change Attributes* on a junction or a directory symbolic link (also through a selected folder with "Include subdirectories", and the Compress / Uncompress commands) set the compression and the dates of the folder the link points to, not of the link. The link kept its own state. Encrypt / Decrypt would have encrypted or decrypted that folder too.
  - **Now:** compression and dates change on the link itself; the folder it points to keeps its own. Encrypting or decrypting a link is refused with "Error Changing Encryption" (Skip goes on with the other items), because a link cannot be encrypted on its own. Plain folders and files work as before.
  - **Limitation:** the refusal of encryption has not yet been tried on a real machine with file encryption set up. (A file symbolic link passed compression and dates to its target file too - fixed by feature 272.)
- **In a 7z, RAR or TAR archive holding names that differ only in case, the other file could be copied** (feature 252).
  - **Before:** such archives (made on Linux, or from a case-sensitive Windows folder) were treated as if "a.txt" and "A.txt" were one name. Pasting a.txt could extract A.txt. Store / Restore Selection and Reselect selected both, and Hide Selected Names hid both. Folders "D" and "d" were shown as one folder, and copying it out of a TAR archive extracted only one of them, silently leaving the other's files behind. SFTP folders were treated the same way.
  - **Now:** an archive that holds such names tells them apart. Each twin is selected, hidden, copied and pasted on its own, and folders "D" and "d" are two folders whose files are all extracted. SFTP folders always tell them apart, as FTP folders do. Archives without such names work as before, including a path typed in another case.
  - **Limitation:** in such an archive, paths must be typed in their exact case. A ZIP made on Windows that holds such names is still treated the old way (recorded for a later fix).
- **A long name or command typed into a dialog could be shortened without a word, and the shorter one used** (feature 251).
  - **Before:** text that fitted the field but was too long for the program in UTF-8 (for example Chinese or Japanese letters, which take three bytes each) was cut at a whole letter. *Make File List* wrote its list into another file (the name cut, the extension lost) and dropped the end of a long line format. A command, its arguments or its initial folder in the *User Menu*, *Viewers* or *Editors* configuration was stored shorter, so another program or folder would be used. A hot path's path or name was stored as "?" characters, the *Drives* page's "If path is inaccessible go to" path was stored shorter, *Edit New*'s "Save as default" kept a shorter name, and the browse buttons beside these fields started from a shortened path.
  - **Now:** such text is refused with "The path specified is too long." The dialog stays open with the item and the field shown, and nothing is written, stored or browsed. Text that fits works as before, also when it fits exactly.
  - **Limitation:** the Select / Unselect and Convert masks, the filter, the volume label and the in-place rename of a hot path in its list still shorten such text (recorded for a later fix).
- **A damaged entry in the file highlighting list stopped the program from starting** (feature 250).
  - **Before:** if an entry of the panel item highlighting list (*Options → Configuration → Panels → Colors*) had no readable masks in the configuration (an edited registry, an imported `.reg` file), the start-up never ended: the program ran at full processor load without showing its window, or showed the same "Error Loading Configuration" message again and again.
  - **Now:** the damaged entry is left out and the program starts; the entries before and after it keep working. For a value of the wrong type or one too long, the message is shown once.
  - **Limitation:** the left-out entry is not kept: it is gone from the configuration after the program is closed.
- **Copying out of an archive could move your files from behind a link** (feature 249).
  - **Before:** when an archive was browsed through an external archiver (*Archive associations* → 7-Zip) and the archiver unpacked a folder of the archive as a junction or a directory symbolic link pointing elsewhere, copying files out of that folder (F5, drag & drop) silently moved the files of the folder the link pointed to into the target. The 7-Zip version tested (22.01) does not create such links itself, so it needed an archiver that does.
  - **Now:** the copy stops with an error before anything is moved, and the temporary folder is removed (the link itself only). Archives without such a link unpack as before.
  - **Limitation:** the error shows the system message ("System error: …: The object manager encountered a reparse point…") and the temporary path, not the folder in the archive.
- **The Desktop view's column headers were garbled on a non-English Windows** (feature 248, GitHub issue #13).
  - **Before:** in the Desktop view (the Folders plugin), the column names that come from Windows showed their accented letters as mojibake, e.g. "Typ poloĹľky" and "Datum zmÄ›ny" on a Czech Windows. The program's own headers and the texts in the rows were right.
  - **Now:** the headers read as Windows names them ("Typ položky", "Datum změny").
  - **Limitation:** column headers can show only the characters of the Windows code page. A letter it does not have (e.g. a Czech display language with a Western code page) shows as "?", not as a different letter; a name too long for the header is shortened at a whole character.
- **Quick search finds text anywhere in a name and shows only the matches**
  (feature 244).
  - **Finding:** typing in a panel found only names that start with the typed text. A folder such as "2024_chatbot" could not be found by typing "chat", unless one knew to type a leading "/". Now a name that contains the text anywhere matches. A name that starts with it still gets the cursor first, as before.
  - **Hiding:** while you type, the panel shows only the matching items. The arrows move among them, Enter opens one, and Esc (or deleting the whole text) shows everything again with the cursor where it was.
  - **Indication:** the searching panel is lightly tinted in its colour scheme (also in the Dark theme), and its directory line shows the text and the number of matches, for example "Search: chat (3 of 120)".
  - **Commands:** copy, move, delete, pack, select all and the other commands work only on the items that are shown. An item hidden by the search is never touched, and if it was selected it stays selected.
  - **When it ends:** the search now lasts until Esc, until the folder, tab or active panel changes, or until an operation creates or renames an item that does not match. Before, almost any command ended it.
  - **Previous behaviour:** to get it back, clear *Options → Configuration → Panels → Quick search finds text anywhere in names and shows only the matches*.
  - **Limitation:** where the match starts is not highlighted in the name; the cursor stands after its end.
- **Import settings from Altap Salamander and Open Salamander** (feature 245).
  - **Where:** *Options → Import Settings from Salamander*. At the first start of a new Tandem Commander configuration the program also offers it once, if it finds settings of Altap Salamander 2.5–4.0 or Open Salamander 5.0.
  - **What:** hot paths, FTP connections (bookmarks, proxy servers, server types, saved passwords), the user menu, shortcuts you gave to plugin commands, viewer and editor associations, saved searches and the search ignore list, histories, confirmations, panel, keyboard and general options, internal viewer settings, colours and highlighting, view templates, default directories of drives and the settings of the plugins Tandem Commander ships.
  - **Safe by default:** the old program's settings are only read, never changed. The wizard shows a preview before anything changes; with its defaults it only adds what is new and changes nothing you already have. Replacing a group, taking over options or adding viewer associations (they take files over from your row for all files) is off until you tick it, and every value it would change is listed (for a plugin's own settings the first 60 and a count) and must be allowed. A backup of your current settings is saved first, and the result says how to restore it.
  - **Never imported:** archiver settings (use *Archivers Autoconfiguration*), the plugin installation, the language, the theme, panel tabs, toolbar layouts and window positions — Tandem Commander's own plugins (SFTP, Markdown and code viewers) and file associations stay as they are. Plugins Tandem Commander does not include are named in the result.
  - **Passwords:** passwords the old program protected with a Master Password come over only if you type that Master Password; they are then protected like Tandem Commander's own, never with weaker protection unless you agree.
  - **Keyboard shortcuts:** shortcuts of Tandem Commander's own commands cannot be changed, so only the shortcuts you gave to plugin commands are imported.
  - **Removed:** the standalone script `utils/migrate-altap-settings.cmd` (0.1.3), which the wizard replaces; it replaced whole groups and could overwrite settings you had already made in Tandem Commander.
  - **For plugin authors:** plugin interface 108 adds `SetPluginSettingsImport`, through which a plugin merges its own settings from the old program; plugins built for 104–107 keep working.
- **Network drives show their Windows names, and their icon shows when they are disconnected** (feature 246; the same in Altap Salamander).
  - **Names:** a mapped network drive that you (or your administrator's policy) named in Explorer, e.g. "Archiv", was shown only by its path in the Change Drive menu (Alt+F1 / Alt+F2) and the drive bar tooltip. Both now show the name with the path: "Archiv (\\server\share\Storage)". A drive without a name looks exactly as before. Names and paths in any script are shown exactly, and a long one is no longer cut.
  - **Disconnected icon:** the drive bars kept the icon they had when they were built, so a remembered network drive that Windows could not reconnect (a red cross in Explorer) still looked connected there, and a reconnected one still looked disconnected. The drive bars now catch up when you return to the window, open the Change Drive menu or refresh; a drive whose connection Windows reports as unavailable or disconnected gets the disconnected icon also while its letter is still listed.
  - **Reconnecting:** picking a disconnected drive reconnects it with its path as Windows records it. A share whose name contains "&" could not be reconnected that way before.
  - **Limitation:** Windows does not report when a server stops answering, so a drive that loses its server while you keep working in Tandem Commander shows the change at the next of those moments; a state where Windows still lists the drive as connected while its server is off is shown as Windows reports it.

## [0.1.10] — 2026-10-17

**Build 194.** Fixes for the problems reported on GitHub after 0.1.9, and
for what checking those fixes found. Several ways of losing files are
closed: deleting a link in a very deep folder emptied the folder it points
to, a name that is another file's short name could overwrite that file, and
an archive opened through a drive letter that was pointed elsewhere could
be changed in place of another. Shortcuts open their targets, a server name
lists its shared folders, the program starts again on older Windows, and
messages, menus and the plug-ins show names in any language readably. Long
names are kept whole or refused, never cut; SFTP no longer fails about one
connection in 256.

- **Packing a folder that contains a folder with a very long name**
  (feature 241). Copying or moving it into an archive "succeeded" without
  packing anything and without a message. It now says the name is too
  long, and nothing is packed or moved.

- **Dragging a folder with a very long name into an archive** (feature 240)
  ended without a word; it now says the name is too long.

- **A folder whose name contains %...% opens as it is** (feature 238). A
  folder named, for example, "p%OS%q", given on the command line or typed
  into Change Directory, opened "pWindows_NTq" instead (the text between
  the percent signs was read as an environment variable). An existing
  folder now wins; a path that does not exist as typed is still expanded.

- **Menus: accented shortcut letters work in drop-down menus** (feature
  237). In menus such as the plug-in menus, a shortcut letter outside
  English (Č, Ř, ...) could not be typed, and a typed letter could select
  an item with another shortcut.

- **Menus: item names with letters outside English stay readable**
  (feature 236). An automatically added keyboard shortcut could be put
  inside such a letter in some menus (plug-ins, histories), which garbled
  the name. A name such as "R&D" no longer loses its shortcut.

- **Find window: the list of selected names from several folders**
  (feature 235). A User Menu command using the list of selected names, run
  on Find results from several folders, got bare names that pointed into
  the first folder. Such a list now holds full names.

- **User Menu from the Find window runs in each file's folder** (feature
  234). A User Menu command with a relative file name, started from Find
  results, ran in an unrelated folder (or, for files from several
  folders, all in the first one) - it could act on another file of the
  same name. Each command now runs in its file's folder.

- **Compare Directories: names that differ only in case are the same file
  again** (feature 232). "Readme.txt" on one side and "README.txt" on the
  other were both marked as different (since 0.1.0). A selection also
  survives again when another program changes only the case of a selected
  file's name.

- **Restoring a selection in a case-sensitive folder** (feature 231). In a
  folder that tells "a.txt" and "A.txt" apart (a WSL folder), Reselect,
  Restore Selection and Hide Selected Names also took the other file of
  the pair - the next command could act on a file nobody selected.

- **Dragging or pasting into an archive takes only the selected files**
  (feature 230). In a folder that tells "a.txt" and "A.txt" apart (a WSL
  folder), dragging or pasting "a.txt" into an archive also packed
  "A.txt" - with Move it was deleted - and could crash the program.

- **User Menu: names with %, ^, ! or & reach commands run through the
  command shell unchanged** (feature 229). A file named "50%off.txt",
  "a%OS%b.txt" or "a^b.txt" reached such a command under another name - it
  could act on another file; a name like "x&calc" inserted without quotes
  ran another command; a list of names split "Smith,John.txt" in two. The
  names now pass unchanged; a name that cannot (holding ^, or & | < >
  outside quotes) is refused with a message and nothing runs. The list
  variables now put names with , ; = & | < > ( ) ^ in quotes, and the
  command shell starts with delayed expansion off.

- **Dragging or pasting files into an archive from a deep folder**
  (feature 228). From a folder whose path is longer than about 260
  characters the program looked at a shortened path - an error, or another
  folder whose name starts the same, whose items' details were used for the
  dragged ones. It now reads the whole path.

- **User Menu: commands run through the command shell work with accented
  names** (feature 226). An item set to run through the command shell got
  file and folder names with letters outside English garbled, so it did
  not find the file (or found another one); a command with a relative name
  did not run in a panel folder with such letters; and when the item's
  initial folder did not exist, the command ran in the panel's folder
  instead. The names now reach the command unchanged (also Chinese or
  Japanese ones), the command runs in the panel's folder, and a missing
  initial folder stops it.

- **User Menu: a command is not run in a shortened folder** (feature 225).
  A User Menu command on the ".." item or in an empty panel whose folder
  path is very long ran in a shortened path - another folder. It is now
  refused with "name too long", as for other items.

- **FTP: files with accented names work on UTF-8 servers** (feature 224).
  Deleting, renaming or downloading a file such as "café.txt" on a server
  that uses UTF-8 failed ("No such file"): the name was sent in the
  Windows code page. Names now go in UTF-8 unless the server itself listed
  them in its old code page.

- **ISO images: long Rock Ridge names are kept, damaged images are safer**
  (feature 223). A file with a long Rock Ridge name (about 150 letters or
  more) was listed and extracted under a shortened name; it is now read
  whole. The ISO plug-in also checks the lengths an image declares
  before using them.

- **Archives with long file names open** (feature 222). A ZIP (or another
  archive) containing a file whose name has more than 255 bytes - for
  example about 86 Chinese or 128 Cyrillic letters, still a valid
  Windows name - could not be opened at all ("Cannot add file to the
  list."). Such files are now listed and can be extracted; an item that
  really is too long is skipped and the rest of the archive is shown.

- **A file briefly renamed to "salXXX" is renamed back reliably**
  (feature 221). When a rename or move collided with another file's short
  (8.3) name, that file was moved aside and back; if another program held
  it at that moment it silently stayed named "salXXX". The move back is
  now retried, and if it still fails you are told where the file is.

- **SFTP: viewing a file you may not read says so** (feature 220). F3 on
  a server file without read permission showed nothing at all; it now
  says "Permission denied". A connection whose server stopped answering
  is also released completely when it is closed.

- **Go to Shortcut Target works for a folder link stored with a "\\?\"
  target** (feature 219). A symbolic link whose target was written in the
  long form (`\\?\C:\...`) could not be followed ("The path specified is
  invalid"). Deleting deep folder links and deleting by Recycle Bin masks
  were checked and remove only the link.

- **A crash report stays complete after a stuck background task was
  stopped** (feature 218). When the program had to stop an unresponsive
  background thread (an icon reader or a path check), a crash report
  written later could lose its call stacks; the stopped thread is now
  removed from the report's list first.

- **SFTP: no more occasional "Unable to exchange encryption keys"**
  (feature 217). About one connection in 256 failed its key exchange
  with a valid server (a leading zero in the shared secret was encoded
  wrongly by the bundled SSH library), and a failed key exchange left
  memory behind. Both are fixed.

- **FTP: the encrypted connection's log lines are readable** (feature 216).
  The FTPS lines of the FTP log (the certificate, its issuer, the cipher,
  errors) lost their letters when the program's language differs from
  Windows' language; an OpenSSL error text also had a buffer smaller
  than OpenSSL requires.

- **FTP: long file names are no longer shortened** (feature 215). A name
  longer than 255 bytes (for example about 86 Chinese or 128 Cyrillic
  letters) was cut in the FTP panel: deleting or renaming it sent the
  shortened name to the server - another file, or none - and two long
  names starting alike looked like one. Such names are now kept whole;
  a download or upload of a name too long for the local side is refused
  with an error instead of being written under a shortened name.

- **Change Attributes, Change Case and Convert stay inside the selection**
  (feature 213). With "Include subdirectories", a junction or folder
  symbolic link inside the selected folder was followed: the files of
  the folder it points to got the new attributes, had their names'
  case changed, or were converted. Now only the link itself is changed.

- **The Copy, Move and Unpack dialogs never shorten what you typed**
  (feature 214). A target that did not fit was silently cut - with
  letters such as Chinese or Japanese ones a typed folder could be cut to
  its parent, and the files went there. Such a target is now refused with
  "The path specified is too long."

- **Cleaning up a temporary folder never deletes through a link** (feature
  212). When a temporary folder of the program (an archive unpacked for
  viewing, an external archiver's work folder, a plug-in's temporary
  folder) contained a junction or a folder symbolic link, the cleanup
  went through it and deleted the files of the folder it points to. Now
  only the link itself is removed.

- **Disk Map: the menu of a file never acts on its folder** (feature 211).
  For a file with a long name deep in the folder tree (its full path over
  about 780 characters), the map's context menu worked on the FOLDER the
  file is in - "Delete" offered to delete that whole folder permanently.
  Such an item has no menu now.

- **Renamer: search and replace never changes another letter** (feature
  210). With "Case sensitive" off, searching for "Ě" also replaced "Ċ" (and
  similar pairs of other letters) - the file got a wrong name; "Ž" did not
  find "ž"; "Whole words" missed words ending in a letter with an accent,
  and a cut such as $(OriginalName:0,1) split such a letter. They work on
  letters now.

- **Renamer: "Include subdirectories" after a rename shows the renamed
  folder's files** (feature 209). After renaming a folder to a full path
  or into a subfolder, ticking "Include subdirectories" failed with
  "Unable to read directory" - it looked for the folder in the wrong
  place, where another folder of that name could have been listed.

- **Renamer: changing the case of names with accents works** (feature 208).
  Lower, upper and mixed case and "remove diacritics" failed with "The file
  name is incorrect" (or changed only the plain letters) for names with
  letters such as "Č" or Chinese ones, and changing only the case of such a
  name asked to overwrite the file itself.

- **Renamer: long names and folders no longer crash it or reach other
  files** (feature 207). Undo, or "Remove source path", of a file whose
  full path has 260 or more bytes (for example a name of 90 Chinese
  letters) crashed the Renamer; in a folder with such a path it worked on
  names in the root of the drive instead. Both work or are refused now.

- **Renamer: a new name's folder is never another folder by its short name**
  (feature 206). With relative paths, a new name "LONGDI~1\x.txt" next to a
  folder "longdirname" (whose short 8.3 name is LONGDI~1) went into
  longdirname and offered to overwrite a file there - Yes replaced it; a
  folder with a very long name typed by its short name crashed the
  Renamer. The new name gets a folder of its own now.

- **FTP and SFTP downloads never write into another file by its short
  name** (feature 205). Downloading "LONGFI~1.TXT" over SFTP next to
  "longfilename.txt" (whose short 8.3 name it is) asked to overwrite and
  replaced that other file; a folder "LONGDI~1" went into "longdirname".
  The download is a file or folder of its own now, or - when the other one
  is open in another program - an error with the reason. The same for FTP.

- **An archive's folder is never unpacked into another folder by its short
  name** (feature 204). A member "LONGDI~1/a.txt" unpacked next to a folder
  "longdirname" (whose short 8.3 name is LONGDI~1) went into longdirname,
  and a member of the same name as a file there replaced it after one
  question. It gets a folder of its own now (ZIP, TAR, 7-Zip and the other
  archive plug-ins). An old archive that stored such short names unpacks
  beside the original folder instead of into it; a target typed with a
  short name still goes where it points.

- **Copying or unpacking to another file's short name never overwrites it**
  (feature 203). Copying "LONGFI~1.TXT" - the short (8.3) name of another
  file - into a folder where that file was open in another program asked
  to overwrite it, and unpacking such a member from an archive then
  replaced the other file's content; a copied folder "LONGDI~1" was merged
  into the other folder "longdirname". The error is reported now.

- **PictView's Rename to another file's short name never replaces it**
  (feature 202). Renaming the shown image to "LONGFI~1.PNG" - the short
  (8.3) name of another image - offered to overwrite that image and Yes
  replaced it; the shown image is renamed now and the other one kept.

- **Rename and Move to another file's short name never overwrite it**
  (feature 201). Renaming or moving a file to "LONGFI~1.TXT" - the short
  (8.3) name of another file - while that file was open in another program
  asked to overwrite the other file; it now reports the error instead.

- **PictView's Rename in a case-sensitive folder** (feature 200). Renaming
  the shown "a.png" to "A.png" while "A.png" is another file failed with
  "already exists"; PictView asks to overwrite it now.

- **Renamer no longer deletes a file whose short name is the new name**
  (feature 199). Renaming a file to "LONGFI~1.TXT" - the short (8.3) name of
  another file - offered to overwrite it and then deleted that other file;
  it is now kept (with a new short name), as in the main window's rename.

- **Changing only the case of a name never deletes the file on drives of
  other file systems** (feature 198). On a drive provided by a file system
  driver such as WinFsp or Dokan, which can give "a.txt" and "A.txt" of the
  same file two different file numbers, Quick Rename or Move from "a.txt" to
  "A.txt" could take the file for another one and delete it as the
  overwritten target. Another file is now recognised only when it is still
  there after the renamed file was moved aside under a temporary name.

- **Deleting a link in a very deep folder no longer deletes its target's
  files** (feature 197). With the Recycle Bin off, deleting a junction (or a
  folder containing one) whose path was longer than about 780 characters
  emptied the folder the junction points to. Only the link is removed now;
  *Go to Shortcut Target* also works for such links.

- **Renamer in a case-sensitive folder** (feature 196). Renaming "a.txt" to
  "A.txt" while "A.txt" is another file failed with "already exists"; the
  Renamer asks to overwrite it now.

- **Copying within a case-sensitive folder** (feature 195). In a folder that
  tells names apart by case, copying "a.txt" as "A.txt" (or a folder "d" as
  "D") was refused as a copy onto itself; it is copied now, and an existing
  "A.txt" that is another file is offered for overwriting.

- **Dropping files onto a shortcut works for long paths** (feature 194).
  A shortcut in a very deep folder, or one pointing to a folder with a long
  path, was not followed when files were dragged onto it.

- **Leaving the program while a server's share list is still being read
  frees what it held** (feature 193). After giving up waiting for a server
  that does not answer, the program left that request's memory behind at exit
  (a test build reported a memory leak).

- **Registry Editor's Find takes "0x" numbers** (feature 192). "0xff" now
  finds the value 255, as the help says; a hexadecimal number too big for 64
  bits no longer finds a smaller one, and an empty number value is no longer
  found by chance.

- **No crash in the Registry Editor's Find with long input** (feature 191).
  A long text in a time field, or a long quoted hex pattern, overran the
  stack; they are refused with a message now.

- **Registry Editor finds with regular expressions and in hex again**
  (feature 190). Such a search used an unset value; a test build stopped it
  with an error box.

- **Registry Editor shows text values to their end, and only to it**
  (feature 189). A multi-string value stored with one closing character showed
  a trailing space; in the Find window such a value, or a text with an odd
  length, was followed by stray characters, and a regular-expression search
  missed its last letter.

- **Dropbox and Google Drive folders are recognised under any account name**
  (feature 188). With an account name containing accented letters, the folder
  icons of Dropbox and Google Drive were not shown.

- **A too long server or share name says "too long"** (feature 187).
  Change Directory to a network path whose server or share name is longer
  than Windows allows said "A share name is missing" (or "A server name is
  missing") and offered the share list; it now says "The path specified is
  too long."

- **External archivers: messages show the whole command line and the
  right letters** (feature 186). "Command line too long" cut the command
  line, and from two routes overran a buffer; "Path to file too long"
  showed the path with wrong letters.

- **Messages cut to fit end at a whole letter** (feature 185). Nine
  messages (the Find log, a drive label, file associations, a temporary
  file) could end in a broken character when their text was too long. A
  link in a plug-in's message box is copied to the clipboard whole, and a
  User Menu environment variable with a name of 260 letters or more is no
  longer looked up under a shortened name - another variable.

- **External archivers never get another file's name** (feature 184). When
  unpacking or deleting through an external archiver, a file name longer
  than about 260 bytes was cut in the list of files handed to the archiver,
  which then worked on another file; the conversion for archivers that
  expect DOS letters could overrun a buffer. Such a name is now refused
  with "Path to file too long", and so is a drag & drop unpack target that
  does not fit.

- **No crash with very long paths in several messages** (feature 183). Copying
  from an archive into a very deep folder, and a few error messages that name
  a long path, could overrun a buffer.

- **No crash on a broken shortcut with a long name** (feature 182). *Go to
  Shortcut Target* on a damaged shortcut whose name was long (for example in
  Chinese) crashed the program.

- **Shortcuts in deep folders open** (feature 181). A shortcut in a folder with
  a long path (for example many accented letters) was refused as "too long" or
  "not a valid shortcut".

- **Error messages show the Windows text for more errors** (feature 180). Some
  errors (for example a file that is not a valid program) were reported as
  "System error 193, text description is not available." instead of their
  description.

- **PictView prints what its print preview shows** (feature 179). With *Scale
  to fit* a picture could be printed mirrored after a negative size had been
  typed, and a large print scale of a big picture printed a wrong size.

- **FTP: uploading a file with a long name shows its name whole** (feature
  178). The operation window's caption cut a local name of about 130
  accented letters or more, possibly inside a letter.

- **Packing over an existing archive keeps it when the packing fails**
  (feature 176). Choosing *Overwrite* deleted the existing archive before
  packing started; when packing then failed or was cancelled, the old archive
  was lost. It now stays until the new archive is complete.

- **Files > Convert keeps what the converted files had** (feature 175). The
  conversion deleted each file and put a new one in its place, so a file lost
  its permissions and additional data streams, and could be lost if the last
  step failed. It is now replaced in one step; Quick Rename onto an existing
  file likewise.

- **The exported configuration keeps every letter** (feature 174). Options >
  Export Configuration wrote letters outside the system's code page (Cyrillic
  folders, history, commands) as question marks, and a key or value with such
  a name made the export fail. The export is now a Unicode registry file, and
  importing it restores everything; files exported by older versions keep
  importing. A failed export no longer deletes the file it was meant to
  replace.

- **The viewer's Copy to File replaces a file safely** (feature 173). Copying
  onto an existing file deleted it first and then moved the new content in; if
  that move failed, the original was gone. The new content now takes the
  file's place in one step, and the file keeps its attributes.

- **Saving and opening files with accented names from the viewer** (feature
  172). The viewer's *Copy to File* refused every name with an accented letter
  ("The file name is incorrect") and suggested a garbled name; its *Open File*
  could not open such a file. Exporting the configuration under a name or into
  a folder with letters outside the system's code page (for example Cyrillic on
  a Czech Windows) failed, and the *Browse...* buttons of the configuration
  garbled such paths.

- **The program starts when installed in a folder with letters of another
  script** (feature 170). Installed under a folder whose name has a character
  outside the system's code page (for example a per-user install for a user
  named in Cyrillic or Chinese on a Czech or English Windows), the program did
  not start at all; its plug-ins would not have loaded either. The Add
  plug-in dialog takes such folders too. From such a folder the toolbar now
  shows its current icons instead of the old ones, the viewer and Convert find
  their conversion tables, and the Google Drive folder is found for the icon
  overlays (feature 171).

- **Change Case renames files with accented letters correctly** (feature 169).
  Changing the case of a name with letters outside English (Czech, Greek,
  Cyrillic, ...) failed with "The file name is incorrect" or renamed the file
  to a different, garbled name ("žluťoučký kůň.txt" became
  "żLUťOUďKý Kůň.TXT"). The panel's name format option showed such names
  garbled too.

- **Hardening of the shipped files** (feature 167): every program file built
  by the project uses Control Flow Guard, and `sqlite.dll` carries a version
  resource naming its origin.

- **The Markdown Viewer's settings are translated** (feature 166). Its
  configuration dialog was in English in every language.

- **ZIP archives with 65,535 files or more record their number correctly**
  (feature 165). Packing 70,000 files wrote "4,464" as the archive's count
  of files, and adding to or deleting from such an archive counted wrongly
  too; a program that trusts that number showed only part of the archive.
  The data itself was intact. Large archives now carry the count in their
  zip64 record, and an archive with a wrong count from an earlier version
  gets the right one the next time it is changed.

- **Deleting many files from a large ZIP archive is fast** (feature 164).
  Deleting 15,000 of 30,000 files took about 20 seconds and grew with the
  square of the archive's size; it now takes well under a second (100,000
  files: about one second).

- **A file with a very long name no longer stays selected after a dialog**
  (feature 163). With nothing selected, Quick Rename, Change Attributes,
  Change Case, Pack, Email or Convert select the file under the cursor for
  their time; a file whose name is longer than 259 bytes (about 130 letters
  with accents) stayed selected afterwards - the next Delete with the cursor
  on another file offered to delete that file. Find's ignore list now treats
  an entry like "Účty" as the same folder as "účty".

- **Portables: "selected devices" in the right plural** (feature 161) - it
  always read "N selected device" (in every language the English form).

- **Dropping files into an archive with a very long name** (feature 160): an
  archive whose full name is longer than 259 bytes refused files dropped or
  pasted into it; ZIP, 7z and TAR take them now.

- **Portables: the information line reads correctly in every language**
  (feature 159) - "selected devices" and "no devices" lost their accented
  letters.

- **Case-sensitive folders: renaming onto a name that differs only in case**
  (feature 158). Where `a.txt` and `A.txt` are two files (a WSL or
  case-sensitive folder), renaming `a.txt` to `A.txt` now asks whether to
  overwrite `A.txt` instead of failing with "already exists".

- **FTP: the information line about selected files reads correctly**
  (feature 157). With a size-in-bytes column it showed "bajt? v 3 vybran?ch
  souborech" in Czech (and the same in other languages with accents).

- **Texts about several selected files read correctly in every language**
  (feature 156). Dragging several files showed "vybran? 2 soubory" (a
  question mark for each accented letter); the Copy from archive, Delete from
  archive and Pack dialogs for several files showed their sentence garbled.

- **Clearer refusals** (feature 155). A folder copied onto itself says so
  (it said "Cannot copy a file to itself."), a folder moved into one of its
  own subfolders says that, packing an archive into itself tells to leave it
  out of the selection, and the Batch Renamer says "Cannot move a file to
  itself." instead of "already exists". An empty folder copied onto itself is
  refused too.

- **Text typed while the program catches up keeps its characters**
  (feature 154). Characters outside the keyboard layout's code page (another
  script, emoji) typed into the command line right when the program came back
  to the foreground or while an operation was running arrived as `?`.

- **Archive Update warns when another program changed the edited member**
  (feature 153). A file opened for editing from an archive (F4) whose member
  was changed or removed in the archive by another program meanwhile is now
  marked in the Archive Update dialog - updating it overwrites that change.
  The dialog's list also scrolls sideways now.

- **PictView: the print preview shows the picture** (feature 152). The
  preview in the Print dialog stayed an empty page in every release since
  the image engine was replaced; it now shows the picture as it will be
  printed - mirrored or turned as in the viewer, only the selection when
  printing the selected area.

- **Plug-ins dialog: Focus works in a long or non-English install folder**
  (feature 151). Focus built the plug-in's path in the system code page into
  a fixed buffer - an install folder with characters outside it was named
  wrongly, and one near 260 bytes long overran the buffer.

- **Focus from a plug-in or a message reaches files in long folders**
  (feature 150). Focus from Checksum, PictView, the "name is too long"
  messages and the Shares dialog cut a folder path longer than about 460
  (PictView: 260) bytes - the panel reported an error or went to another
  folder.

- **Checksum: a list with a very long path is verified** (feature 149). A line
  whose path was longer than about 780 bytes stopped the whole check with
  "Cannot finish operation because of too long name." - also for every other
  file of the list. Such a name is shown with its end visible.

- **Undelete: restoring deleted files of one name never overwrites another
  restored file** (feature 148). Two deleted `a.txt` and a deleted `a (1).txt`
  were all named `a (1).txt` at least twice, and the restore asked to
  overwrite one with the other. The numbers now skip the names the list
  already has; in FAT folders below a folder with a single item the deleted
  files of one name are numbered too.

- **Checksum and File Comparator windows close reliably** (feature 147). A
  read error met just while a Checksum window was closing could block it for
  good; after a declined close the File Comparator stopped taking comparisons
  from other programs (fcremote).

- **Deleting, copying or viewing in an archive through a drive letter that
  was pointed elsewhere no longer acts on the other archive** (feature 146).
  F8 deleted the members of the same names from the archive the letter led
  to now; F4 could put the other archive's member back into this one. Such an
  operation is refused with the note that the archive has changed, and the
  panel is reopened.

- **An edited archive member is never packed into another archive** (feature
  145). When the drive letter an archive was opened through (SUBST or a
  network drive) was pointed elsewhere while a member was being edited,
  leaving the archive packed the edit into the archive the letter led to now.
  The update is now refused ("Packing ... has failed": point the letter back
  and try again, or copy the edited file to a folder), and a refresh reopens
  such an archive. An archive updated in place by an archiver still takes the
  edit.

- **Archives through a re-pointed drive letter keep their own members**
  (feature 144). With both panels on the same SUBST or network drive name of
  an archive, the letter pointed to another folder in between and both
  archives of the same size and time, viewing or editing a member in the
  second panel worked on the FIRST archive's member - and the edit was packed
  into the second archive, replacing its own member.

- **Disk Map: closing the program with a map's context menu open no longer
  crashes** (feature 143). The same was true while Windows' own confirmation of
  a command chosen from that menu (Delete) was open, and when an installer
  closed the program for an update while the menu was open. A map closes now
  when its menu or box has ended; the confirmation of a shell command is left
  for you to answer, and the map closes after it.

- **FTP client: messages, the operation window and the log show names
  readably in every language** (feature 134; the last part of GitHub #7).
  In languages whose texts have accented letters, a message made of a
  translated sentence and a file, directory or bookmark name, a Windows error
  or the server's reply showed one half as garbage: creating a directory,
  changing a path, renaming, downloading, the Copy / Move / Delete questions,
  the descriptions, states and title of the operation window, bookmark
  questions. Fixed in about 120 places.
  - **The log is readable.** One directory with an accented name made the
    whole log of a connection show through the wrong encoding - in English
    too. Every line is right now; a saved log is UTF-8 (with a byte-order
    mark) and *Copy* puts Unicode text on the clipboard. **The bytes of a
    saved log therefore differ** from earlier versions.
  - A server reply in the system code page no longer spoils an English
    message either.
  - Places that could only show text of the system code page - the
    "Connecting to ... as ..." line of the password prompt, the list of logs,
    the lists of server types and proxy servers, the certificate error text -
    show any name. The Quick Connect address is stored in the address history
    as it was typed (an accented address was stored garbled).
  - Nothing sent to a server changes.
  - Undelete: the "restore ... to" label names the file readably.
  - For plug-in authors: `GetCommonFSOperSourceDescr` returns its whole text
    as UTF-8 (it was a code-page word around a UTF-8 name).

- **PictView: Update Thumbnail works for every file name** (feature 142). A
  photo whose name or folder has letters outside the system code page -
  Japanese, Greek, an emoji on a Czech system - could not get its thumbnail
  updated on a volume that keeps no short names (the default for every disk
  but the system one): each file showed "Unable to create a file with the new
  thumbnail. Disk full?" with OK only. The Exif library now takes any name
  and long paths; the Exif information window likewise.
  - A failure offers Skip / Skip all / Cancel like the command's other
    errors, with the Windows reason where one is known; "Skip all" was never
    honoured and is now (separately for each kind of error).
  - A read-only picture updated with your consent is read-only again
    afterwards.

- **Long names in other scripts are copied, moved and renamed whole**
  (feature 141; so in 0.1.9 too). A file or folder whose name is long in
  Chinese, Japanese or Korean letters (from about 240 letters; Windows allows
  255) could not be copied or moved at all - "the file name ... syntax is
  incorrect" - because the name was cut inside a letter on the way. Quick
  Rename to such a name failed the same way, and a typed name longer than
  Windows allows was **shortened silently** (256 letters became 173). Now the
  whole name is used, and a name that is too long is refused with a message.
  The same for a new name typed into Copy / Move, and for Edit New File.
  - A mask with `?` or fixed letters works on whole letters: `?.*` on
    `été.txt` gives `é.txt` (it produced a broken name). Results for plain
    ASCII names and masks are unchanged. For plug-in authors: the `MaskName`
    service follows the same rule.
  - **FTP: an automatically renamed upload is shortened at a whole letter**
    (the download direction was repaired in 137), and a rename on an OpenVMS
    server no longer crashes for a name like `a_123;1` that was already
    renamed once.

- **SFTP: a lost connection stops the operation** (feature 140; so in 0.1.9
  too). When a request timed out, a copy, move, delete or attribute change
  went on with the next item - and the next answer read from the server could
  be the late answer to the earlier request: the content of one file under
  the name of another, a "not found" for the wrong path. Now the operation
  ends there with one message, nothing more is sent on that connection and
  nothing is removed on either side after it; the next operation offers to
  reconnect as before.
  - **Devices, FIFOs and sockets are not downloaded** (also behind a link and
    with F3): a link to `/dev/zero` filled the disk without end, a FIFO froze
    the program. They are reported as "not a regular file" and left in place.
  - **Change Attributes and Change Owner say when the server refused**: one
    message with the first refused item, its reason and the number of others.
    Refusals went to the log only.

- **SFTP: nothing is replaced without a question, and never before its
  replacement is whole** (feature 139; all of this was so in 0.1.9 too).
  - **An upload asks before it replaces a file on the server** (Yes / No /
    Cancel = skip the rest). It replaced it without a word.
  - **A replaced file keeps its old content until the new one has arrived
    whole.** An upload goes to a temporary name in the same directory
    (`.tcpart-…`), the size the server reports is compared with the local
    file, and only then does it take the place of the old file, with the old
    file's owner and permissions. A download over an existing local file goes
    through a temporary file likewise. A failed or stopped transfer leaves the
    old file as it was and no partial file under its name. Where the server
    does not allow this (the target is a link, the account may not create or
    rename files there, the file belongs to another account) the file is
    written in place as before - after the question - and the log says so.
  - **Quick Rename to a name that already exists is refused.** It replaced
    the other file silently.
  - **Move to the server removes a local file only after its own upload is
    confirmed**, and a folder when everything in it was moved. Before, the
    local tree was deleted by listing it again after the upload - including a
    folder the server had refused to create.
  - A folder that is a link (junction, symbolic link) is skipped and you are
    told once; cloud folders (OneDrive) are uploaded - they were skipped
    silently and the upload reported success. A very deep local tree no longer
    exhausts the stack.

- **SFTP: Move from the server moves directories** (feature 138). A moved
  directory was copied and stayed on the server whole, without a word. Now
  each file is removed from the server once its local copy is confirmed (the
  same size as the file on the server), and a directory once everything in it
  was moved. What could not be moved stays, with the directories above it,
  and is reported. Two files on the server whose names are one name on
  Windows (`A.txt` and `a.txt`) are not merged: the second stays on the
  server.

- **Quick Rename on a server refuses a name that is too long** (feature
  137). A typed name longer than about 85 Chinese or 130 accented letters was
  cut - possibly inside a letter - and the server was asked to rename the
  file to the cut name; the in-place rename line could even send the name
  through the system code page (a row of question marks). The program says
  the name is too long and nothing is renamed. Renaming a file on a disk to
  such a long name in the in-place line works now.
- **FTP: automatic rename of a download** shortens a name at a whole letter.
  With an accented or Asian name the cut could fall inside a letter and the
  file was not downloaded at all ("the file name is incorrect").

- **Registry Editor: texts in the information line are readable in every
  language** (GitHub #3, feature 124). In Czech, German and Slovak the word
  for a key (`KLÍČ`) came out as replacement characters; so did the
  "selected" text in five languages, the name of the `(Default)` value in
  four, and the data of any text value with accented letters in every
  language, English included. A long text value is now shortened after a
  whole character. *Copy Name*, *Copy Full Name* and *Copy Path* put names
  with accented letters on the clipboard correctly. The Size column and the
  plug-in's Find window were right and stay right.

- **SFTP: a directory that could not be read whole is an error** (feature
  133). When reading a remote directory failed in the middle, the part read
  so far was taken for the whole directory: a copy "succeeded" with part of
  the files and the panel showed a partial list. Now the copy or move fails
  with "Cannot list directory ...: reason", and the panel returns to the
  parent directory. Deleting a tree no longer asks the server to remove a
  directory whose items could not all be deleted (one message instead of one
  per level). Error messages with a long path keep their reason at the end.
  An address typed as `sftp://user@host/path` is accepted. The SFTP fixes of
  feature 131 were checked against a real server.

- **PictView: *Update Thumbnail* works again - and cannot damage a picture**
  (feature 132). The command has done nothing in any release so far ("Unable
  to save the image"). It makes the thumbnail now, and a file is replaced only
  when the new one differs from it in the thumbnail alone: the picture, the
  XMP data, colour profile and whatever follows the picture (motion photo) are
  compared byte for byte first. The old Exif code would have dropped the XMP
  data of every file and written a truncated file for some; such a file is
  left untouched and reported. A file with Exif is no longer asked "this file
  does not contain EXIF data". The Exif data themselves are not rewritten:
  only the thumbnail picture is swapped and every other byte of the block
  stays where it is, so the camera maker's own data survive (feature 135 -
  the old Exif code changed or shortened them in 30 of 82 real camera files
  tested). The old thumbnail does not stay readable in the file.

- **Plug-ins: a batch of defects found while reading them** (feature 131).
  - **FTP: an address with `%` in the host name crashed the program**
    (`ftp://a%sb/`) - the name was used as a format of the error text.
  - **ZIP: a self-extractor favourite with a long name was lost.** A name of
    about 25 accented letters (17 CJK) did not load, and the favourite with
    all its options was deleted at the next save. Favourite names with
    accented letters are also shown right after a restart now.
  - **SFTP never works on a shortened path**: a remote or local path that did
    not fit was cut and the download, upload, delete or rename went on with
    the cut one; it is refused ("path too long") and a move deletes nothing.
    A failed operation shows the server's reason ("Permission denied")
    instead of nothing or the reason of an earlier failure.
  - **PictView: *Update Thumbnail* works for files with accented letters in
    the path** (none of them could be opened).
  - PE Viewer: a version-resource name with a letter such as `č` no longer
    loses the rest of its line. Undelete: the names of its virtual folders are
    right in every language. Renamer: "Duplicate name." is no longer followed
    by an unrelated Windows error; long search and command histories load.
    Registry Editor: a broken regular expression in Find shows its own error
    only. File Comparator, DiskMap, 7-Zip: buffer overruns with long font
    names, long paths and a wrong plural. FTP: Quick Rename with a mask
    refuses a name that is too long instead of renaming to a cut one.
  - Spanish: 7-Zip said "El archivo '...' es Aceptar."; the "SFTP error"
    sentence was wrong in seven languages.

- **Plug-ins: messages with a file name are readable in every language**
  (feature 130, the follow-up of GitHub #7). In a translated version a
  plug-in's question or error that named a file showed the name as wrong
  letters (`PĹ™Ă­liĹˇ` for `Příliš`) whenever the sentence itself had an
  accented letter - Checksum's "file already exists, overwrite?", the
  result of *Test Archive* in ZIP and 7-Zip (Slovak, Hungarian, ...), the
  window titles of PictView, Database Viewer and PE Viewer, the errors of
  SFTP, TAR, UnISO and Renamer with the reason Windows gives. Thirteen
  plug-ins are corrected. The title of the progress window of an archive
  operation shows an accented archive name right now too (it was wrong in
  English as well). The FTP client follows separately.

- **Registry Editor: questions and errors name the key** (feature 129).
  Copying or moving a key to a target that does not exist asked whether to
  create it in a box with *Yes* and *No* and **no text** when the target's
  name held a letter such as `č`, `ř`, or any letter outside Western
  European; "can't copy a key to itself" was empty the same way, and
  "unable to open registry key" stopped in the middle of the name. Viewing
  (F3) a value of such a key used one temporary file for the same-named
  values of different keys. All four are right now, in every language.

- **A server name is enough to get to its shared folders** (GitHub #5,
  feature 125). Change Directory with `\\server\` (or `\\server`) answered
  *A share name is missing in the path specified*. The program now asks the
  server for its shared folders and offers them in a list under the path
  line - visible folders first, the hidden `$` shares after them; pick one
  and the panel opens it. A server that cannot be read is reported with the
  reason Windows gives, and the wait can be cancelled with Esc. Nothing
  changes where a Network plug-in is present. `PRIVACY.md` describes the new
  request.

- **The program no longer needs Windows 8 functions to start** (GitHub #6,
  feature 126). Two functions used to look up command shells installed as
  Store packages were bound when the program is loaded; on Windows 7 SP1,
  Server 2008 R2 and Windows 8.0 that ended the start without any window or
  message. They are now looked up when needed, and where they do not exist a
  packaged shell is simply not found. Windows 11 remains the only supported
  system; nothing changes there. (The Code Viewer and Markdown Viewer
  plug-ins still need a newer Windows.)

- **Translated messages show names and error texts readably** (GitHub #7,
  feature 127). In languages whose texts have accented letters, a message
  composed from a translated sentence and a file name, a path or the reason
  Windows gives showed one half as garbage: the Find Files status line and
  log, the Find window's title with an accented mask, about twenty message
  boxes (a folder that cannot be read, a name that is too long, a viewer or
  editor that cannot be started, ...), the View With / Edit With menu, five
  Registry Editor messages, the viewer's *Cannot find the string*, the
  message about a broken regular expression, and every message of the
  external archivers. Ctrl+C in a message box copies its text readably. The name the program generates for a copy pasted
  into the same folder is spelled correctly in Slovak and Hungarian. English
  is unchanged. The progress window's title no longer overruns its buffer
  with a very long file name.

- **Shortcuts open their targets** (GitHub #8, feature 128). Enter or a
  double-click on a shortcut (`.lnk`) to a folder answered *(123) The
  filename, directory name, or volume label syntax is incorrect* whenever the
  target path held a letter outside plain ASCII - any accented letter, any
  other script. The same for *Go to Shortcut Target*. Both read the target
  as Unicode now, like Windows Explorer.

## [0.1.9] — 2026-10-07

**Build 193.** Feature release. The program now tells you when a newer
version has been published: on by default, one request to GitHub about once a
day, nothing about you or your computer is sent, and one option turns it off.
RAR archives open and unpack without installing anything, on a 7-Zip engine
updated from 16.04 to 26.03. External archivers, which never started in any
earlier release, work; the MS-DOS archivers are gone. A long series of fixes
ends silent data loss around archives and file operations, makes file names,
passwords and typed text in any script work in the program and its plugins,
opens archives and folders at very long paths, and makes PictView's Save As
save again. The privacy defects found while writing the privacy statement are
fixed. Plugin interface 107; plugins built for earlier versions keep working.

New version check (feature 123). Tandem Commander tells you when a newer
version has been published. **It is on by default and is the first thing the
program does on the internet without being asked:** once a day, when it
starts, it asks GitHub which release is the latest. It sends nothing about you
or your computer and downloads nothing; `PRIVACY.md` describes it, and one
option turns it off. Because this version is the first that can look, you will
first be told about the version that follows it.

Working external archivers (feature 084). **External archivers never worked
in any Tandem Commander release:** every archive operation that used an
external program ended with "Unable to execute new process
...\utils\salspawn.exe", because a helper program that no build ever shipped
started the archiver. The list of external archivers dated from the 1990s, and
most of its entries were MS-DOS programs that 64-bit Windows cannot run at all.
Archivers are now started directly. Of the old list only RAR (WinRAR) is kept,
for creating RAR archives; 7-Zip is added for opening and unpacking ARJ and
LZH/LHA archives. RAR archives are opened and unpacked by the 7zip plugin
(feature 087, below).

RAR without installing anything, and a current 7-Zip engine (feature 087).
The 7zip plugin's engine is updated from 7-Zip 16.04 (2016) to 26.03, which
fixes the security defects found in it since, and with it the plugin opens
and unpacks RAR archives itself. The engine now contains only the 7z and RAR
formats, the only ones the plugin uses.

Privacy fixes (feature 085): privacy defects found while writing the privacy
statement of 0.1.8 are fixed, and `PRIVACY.md` now describes the program
without them.

Updates with viewer windows open, and plugin interface 107 (feature 088).

Follow-ups in the 7zip plugin and in the plugin text converters (feature 089).

File names that differ only in the case of an accented letter (feature 092).
The program decided whether two names are the same name with a table for one
code page, applied byte by byte to UTF-8 text. So `Článek.txt` and
`článek.txt` were two different names for it although they are one file for
Windows, and on a Central European system some unrelated names - `ĥ.txt` and
`Ĺ.txt` - were taken for the same name. The program now uses the rule of the
Windows file systems wherever it finds a file by name, decides about
overwriting, deleting or renaming, compares paths, or keeps a list of names.

Text outside the system code page in Find, Configuration and the command
line, and passwords in the 7zip plugin (feature 093). On a Czech Windows a
character such as `Ж` or `日` typed into Find Files, into a Configuration
page or into the command line became `?`, and the 7zip plugin handed every
password with a non-English letter to the archive engine garbled.

### Added

- **Check for a new version.** When a newer version of Tandem Commander has
  been published, a window says so shortly after the program starts: it shows
  the version you have, the new version and its release date, and offers
  *Download* (the installer opens in your web browser — the program downloads
  and installs nothing itself), *Remind Me Later* and *Skip This Version*; a
  link opens the release notes. The check runs about once a day (when the
  server could not be reached, it is tried again at a later start, at most
  once an hour) and never delays the start: without a connection, or when the
  server does not answer, nothing is shown. **Help → Check for New Version** asks at any time and
  always answers — a newer version, "the latest version", or why the check
  could not be made. The **About** box shows what is known next to your
  version, with a link to the download. To turn the automatic check off, clear
  **Options → Configuration → General → Check for a new version of Tandem
  Commander at start-up**, or the same option in the window itself. What is
  sent: one request to `api.github.com` with the fixed identification
  `TandemCommander-updatecheck` — not your version, no identifier, no cookies
  (see `PRIVACY.md`). Only published releases with an installer are offered,
  never pre-releases. If the program was installed with the Windows Package
  Manager, `winget upgrade` may offer the new version a little later than
  this window does; the download works in either case.

- **RAR archives** (RAR 1.5–4 and RAR5) open in the panel like a folder, can
  be viewed with F3, copied from with F5 and unpacked with Alt+F9 — no other
  program needs to be installed. Encrypted archives ask for the password,
  also before showing the file list when the list itself is encrypted. A
  split archive (`name.part1.rar`, `name.part2.rar` … or `name.rar`,
  `name.r00` …) opens from its first part; a missing part is reported.
  RAR archives cannot be changed: adding, deleting or updating files is
  refused with a message; creating RAR archives remains WinRAR's job (see
  *Only programs that work are offered*). An archive that would need more
  memory to unpack than half of the computer's memory, or more than 4 GB, is
  refused instead of exhausting the memory. *Unpack and delete* removes all
  parts of a split archive. **Links are not created**:
  symbolic and hard links stored in an archive are left out, and you are told
  how many. **Passwords** can contain any characters (see *Fixed*, feature
  093).

- **Cancel.** While an external archiver runs, the small "Executing external
  program" window has a *Cancel* button, and Esc does the same. It stops the
  archiver and anything it started. Esc also stops reading an archive's list
  of files. Unpacking from the panel, and with the built-in 7-Zip unpacker,
  writes nothing to the target folder when cancelled. A custom unpacker that
  does not use `$(TargetPath)` starts in the target folder and may leave some
  files there. After a cancelled pack or delete you are told the archive may be
  incomplete.
- **7-Zip.** With 7-Zip installed, ARJ and LZH/LHA archives open in the panel
  and can be unpacked through the 7-Zip console program (`7z.exe`). File
  names outside the system code page survive listing and unpacking.
- **Archivers Autoconfiguration finds installed programs without a disk
  scan.** It reads where 7-Zip and WinRAR are installed (their registry
  entries and the Program Files folders). The drive scan is still available
  and now looks only for `7z.exe` and `Rar.exe`.
- **`$(ListUnicodeFullName)`** for custom packers and unpackers: the list of
  files written in Unicode (UTF-16), for archivers that read such lists.

### Changed

- **An update no longer fails because a viewer window is open.** When an
  installer or `winget upgrade` asks the running program to close, windows of
  the Code Viewer, the Markdown Viewer, PictView and the Database Viewer are
  now closed without a question, like the internal viewer's. Since 0.1.8 the
  program declined in that state and the update failed. It still declines -
  at once, showing nothing - while a viewer has a dialog of its own open,
  while PictView shows an image that exists only in its window (pasted,
  scanned, captured), and while a window of another plugin that may hold
  unsaved work is open (Batch Renamer and others; File Comparator, Disk Map
  and Checksum Verify windows, the Registry Editor's Find window and FTP's
  log and message windows no longer stop an update - see *Fixed*, features
  118 and 121).
- **Plugin interface 107** (for plugin authors): `IsUnattendedClose` and
  `SetWindowClosesUnattended`; `SAL_MAX_PATH_UTF8` and `CSalMaxPathBuffer`
  in the plugin headers; the headers now state the real size of the buffers
  that receive full paths (`GetNextFileNameForViewer`,
  `GetPreviousFileNameForViewer`, `SalSplitGeneralPath`,
  `SalSplitWindowsPath`, `CheckAndCreateDirectory`). Plugins built for
  interface 104-106 keep working; the two viewer file-name services skip
  files whose name does not fit the 260 bytes the old headers promised.
- **The viewer engine's crash reports stay on your computer.** If the engine
  that the Markdown Viewer and the Code Viewer display documents with
  (Microsoft Edge WebView2) crashes, its crash report is no longer sent to
  Microsoft. While Tandem Commander 0.1.5 to 0.1.8 is running at the same time
  and has used one of these viewers, the two cannot share that engine: in the instance that starts it
  second, the viewer reports that its display engine is unavailable and
  closes, until the other instance is closed.
- **Only programs that work are offered.** An external archiver's entries in
  *Pack* (Alt+F5) and *Unpack* (Alt+F9), and the archive types it serves, are
  offered only while its program is found. Install it and run *Archivers
  Autoconfiguration*, and they appear. *RAR (WinRAR)* is offered for creating
  RAR archives when WinRAR's console program `Rar.exe` is installed.
- **The 7zip plugin is registered for RAR** (its configuration is updated
  once). In *Archives Associations in Panels* the `rar;r##` entry shows the
  7-Zip plugin for viewing and *RAR (WinRAR)* for packing, on an updated
  installation exactly as on a new one. With WinRAR installed, copying into
  an open RAR archive is done by WinRAR.
- Symbolic links in a 7z archive made on Linux or macOS are no longer
  unpacked as small text files holding the link's target. They are left out
  like the links in RAR archives, you are told how many, and *Unpack and
  delete* keeps such an archive.
- In a 7z archive made on Linux or macOS, a backslash that is part of a
  file name is now shown as a character of that name (as in 7-Zip itself)
  instead of starting a new folder.
- The DOS (8.3) variables are no longer offered in the variable menus of the
  packer and unpacker configuration. Commands that already use them keep
  working.

### Fixed

- **Find searches the folder you are in, however deep it is.** The *Look in*
  field held 259 bytes - about 130 accented characters: opened from a deeper
  folder it took the path cut there (inside a character too), so Find searched
  another folder or none, and a longer typed path was cut the same way. The
  field now takes any path the program can open.
- **Message boxes break lines between words.** When a message contained a long
  path, every line of it was cut at the box's edge, inside words. Now only the
  path itself is split, preferably after a backslash.
- **Copying a name, a path or text to the clipboard says when it fails.**
  While another program held the clipboard open, *Copy Full Name*, *Copy Name*,
  *Copy Full Path*, *Copy UNC Name*, the copy commands of the Find window, the
  directory line, the viewer and the message boxes did nothing, silently; they
  now show the system's reason.
- **Checksum: a list that cannot be written completely is reported.** A full
  disk (or a file locked by another program) left a truncated checksum list
  without a word; the plugin now shows "Error creating file" with the reason.
- **Disk Map's log shows file names correctly** - names with letters outside
  English were garbled there.
- **The plugins' folder pickers follow network shortcuts** (folders in
  *Network shortcuts* / NetHood) to the folder they point at, as the program's
  own picker always did, and no longer accept a selection that is not a
  folder on disk.
- **FTP: a user name, server name or password typed into a path that is too
  long is refused** ("too long path") instead of being cut - a cut user or
  server name was another account or server, and the password went there.
  The login command that carried the password is now wiped from memory after
  the connection, like the transfer workers' copy.
- **Closing the program right after the File Comparator's `fcremote` started
  it no longer asks "plugin has rejected to unload. Force?"**
- **An update goes through while the Registry Editor's Find window (not
  searching) or FTP's Logs or server-message window is open.**
- Smaller: the "name already used" error of a copy or move shows its
  translation exactly also when the system's code page lacks some of its
  letters; the Romanian ZIP message about multi-volume archives begins with a
  capital letter.

- **PictView's pipette and histogram show the picture's real colors.** Since
  the built-in image engine of 0.1.0 the pipette showed, for three of every
  four pixels, the color of another pixel with its channels mixed up, and the
  histogram was wrong for every picture - the engine's rows were read in the
  wrong format. Both now read every pixel correctly (checked against an
  independent decoder on 24-bit, 32-bit, transparent, palette, gray and
  black-and-white pictures). On a mirrored picture the pipette also showed the
  pixel opposite the cursor, and on a very large picture zoomed in it could
  show another pixel; it now always shows the one under the cursor.
- **PictView renames a picture onto a file that another PictView window
  shows.** Choosing *Rename* onto an existing file that a second PictView
  window had open failed with "Access is denied" (nothing was lost).
  After "Yes" to the overwrite question the rename now goes through, and the
  second window shows what that name holds now; a window that is printing or
  saving keeps its file and the rename is refused as before.
- **A rotated picture stays rotated when PictView changes its background
  color.** With a different background color for full screen, switching to
  full screen (or changing the colors in the configuration) undid a rotation
  made in the viewer - also the automatic one from a photo's orientation -
  and the picture was drawn squeezed and saved unrotated.
- **A failed multi-volume ZIP archive leaves nothing behind, and a set never
  ends with a misnamed last volume.** When packing a multi-volume archive
  stopped part-way - a file that could not be read, Cancel, a declined
  "Overwrite?" question - the volumes already written stayed in the folder, a
  set that no program can open. They are now deleted; files the operation did
  not create are never touched (a volume name whose overwrite you confirmed
  goes with the set; when the disk cannot tell whether a volume is still the
  file that was written, it is kept). On removable disks only the volume
  still being written is deleted; cancelling "insert the next disk" no longer
  deletes the file of that name on the newly inserted disk. Packing a multi-volume archive into a name that already
  exists (answering "Add") used to end with the last volume named `.z0N`
  instead of `.zip`, silently - and with "Delete files after packing" the
  files were deleted. The ZIP plugin now refuses this before it starts ("The
  multi-volume archives can be created only like a new archive"); choose
  "Overwrite" or another name.
- **Packing an archive into itself is refused, with its name.** Packing
  (Alt+F5, F5 / F6 into an archive in the other panel, drag and drop, paste)
  into an archive that is itself one of the selected files - or lies inside a
  selected folder - made the ZIP plugin report a sharing violation, and the
  7zip plugin packed the old archive into the new one (with "Delete files
  after packing" then failing with "Delete Error"). It is now refused before
  anything happens, and the message names the archive. **Changed behaviour:**
  the pack is refused as a whole (before, ZIP added the other files after you
  skipped the archive) - leave the archive out of the selection. The Pack
  dialog no longer asks "Add or Overwrite?" in that case (feature 119).
- **An update no longer fails because a finished comparison, disk map or
  checksum verification was left open.** When an installer or a package
  manager (winget) updates Tandem Commander while it is running, it asks the
  program to close; since 0.1.8 the program declines while a window it cannot
  close without asking is open - and so far that was every window of the File
  Comparator, Disk Map, Checksum and Batch Renamer plugins. A File Comparator
  window, a Disk Map window (with its Log window) and a Checksum Verify window
  only show what they read, so the program now closes them and lets the update
  go on - also while the comparison, scan or verification is still running
  (it is cancelled, as Esc does). Windows that hold something that would be
  lost still keep the program running, without showing anything: a Checksum
  Calculate window with checksums that were not saved - each checksum type
  it calculated must have been saved, as one save writes one type - or that
  are still being calculated, a Batch Renamer window (its masks and its Undo of the renames
  already done), and any dialog or message box of these plugins. Also fixed:
  closing a File Comparator window while it was comparing was lost when the
  comparison ended at that moment - the result's message box appeared instead
  (or the window stayed open); and Disk Map could write into freed memory when
  the program could not unload it at once, or when a scan was stopped just as
  it finished (feature 118).
- **Checksum lists are read in the encoding they were written in.** Verifying
  a .md5, .sha1, .sha256, .sha512 or .sfv list reported files with accented
  names as missing when the list was written in the Windows code page (Open
  Salamander, older tools, PowerShell Set-Content), and refused a list saved
  as UTF-8 with a byte order mark (Total Commander when a name needs Unicode,
  PowerShell Out-File -Encoding utf8) or as UTF-16 (PowerShell 5.1 ">") as
  "not a checksum file". The encoding is now recognised for the whole list;
  a name that cannot be read exactly is reported missing and never matched to
  a similar-looking file. Lines such as "./folder/file" or
  "folder/../file" (lists made with find) were always reported missing and
  now work; a name with "?" or "*" (what a code-page tool writes for a
  character it cannot store) is reported missing instead of being taken as
  a wildcard that found some other file and then ended in an error; a
  folder named in a list is reported missing instead of an error; a name
  with a full path is checked only when it lies on the list's own drive or
  network share - any other, in particular a network path such as
  \\server\share\file, is reported missing without contacting that server;
  lines that GNU sha256sum escapes (names with a backslash) are read. Lists
  saved by Calculate in the MD5 and SHA formats now end lines with LF and
  have no comment line, so GNU sha256sum (also in Git for Windows) and 7-Zip
  can check them - neither could before; SFV lists are unchanged (feature
  117).
- **FTP passwords are the text you type, in any script and up to 100
  characters.** A character outside the Windows code page typed into the
  password field of the FTP Connect dialog or of a proxy server - Cyrillic,
  Chinese or Japanese, an emoji, or accented letters such as "à" on a Czech
  Windows - was turned into "?" or into a look-alike ("a") before it was saved
  or sent, so the login failed; "Show password" showed and copied the same "?".
  Worse, a correctly saved password with such characters (typed as part of the
  address, ftp://user:password@server) was saved back as question marks when
  you merely moved through the password field. Passwords now reach the server
  as typed (as UTF-8, as before for every other character), and "Show password"
  shows and copies them exactly. A password, account or proxy password of up
  to 100 characters is now always sent as typed: version 0.1.8 sent one of
  more than 50 accented letters (or 34 Chinese characters) in another form -
  bytes of the Windows code page, "?" for every other character. A password
  that 0.1.8 saved in that form keeps working unchanged, also with "Retry"
  after a failed login. Saved passwords keep their format; a password longer
  than 100 bytes (more than 50 accented letters, or 34 Chinese characters)
  saved by this version is cut to its first 100 bytes if you go back to
  version 0.1.8 or older; an anonymous-login password (e-mail address) of
  more than 100 bytes is not read by 0.1.8 at all - it uses its default and
  saves that default over it. A SOCKS 5 proxy accepts at most 255 bytes of
  user name and of password (its protocol's limit): a longer one is refused
  when you enter it, and never sent cut. User names, server addresses and
  start folders keep their limits (about 50 accented letters for a user
  name) and are refused, not cut, when longer. A proxy server entry with a
  refused field is no longer saved with that field empty (feature 116).
- **Undelete's "Restore Encrypted Files from Backup" no longer crashes in
  deep folders.** Restoring a folder whose contents lie deeper than about
  260 characters of path (fewer with accented letters), or a folder holding a
  junction or symbolic link back to itself, made the program crash. A source
  panel in such a deep folder restored nothing and left empty folders behind.
  Folders of any depth are now restored; a link back into the folders being
  restored, or the target folder lying inside them, is reported and skipped.
  Also in Undelete: the virtual folder {All Deleted Files} of a FAT disk
  showed a file twice when its deleted folder was found twice, and could
  leave out a different small file (up to 20 bytes) that had the same name as
  another; deleted files whose names differ only in the case of an accented
  letter (for example "Č.txt" and "č.txt", one name for Windows) are now
  numbered like "A.txt" and "a.txt" always were, instead of the second
  asking to overwrite the first; and a failed restore of an encrypted file into its backup form
  could delete a file of the same name without the ".bak" in the target
  folder (feature 115).
- **Undelete restores deleted files under their own names, and from the
  volume chosen.** A file whose name begins with one of 4,096 Chinese and
  Japanese characters (U+5000 to U+5FFF) was listed with a "$" and two
  garbled characters, and restoring it asked for "the first letter of the
  damaged name" and wrote the file under a name that was not its own - on
  every file system (NTFS, exFAT, FAT). A rule that belongs only to the old
  8.3 short names of FAT disks had been applied to all names; it now applies
  only there. On FAT disks (USB sticks, memory cards) also: short names with
  accented letters are read correctly, a deleted file whose long name starts
  with an accented letter, or with a letter Windows leaves out of the 8.3
  name, keeps its long name (it was shown under its 8.3 name), the
  lower-case markers of 8.3 names are honoured, and the
  "All" button of the damaged-name question also remembers an accented
  letter. A disk mounted into a folder whose name contains a character
  outside plain English letters was shown with a wrong name, and choosing it
  could open the disk the folder lies on instead of the mounted one. Also
  fixed: an alternate data stream with a very long name could be mixed into
  the file's main content when restoring from NTFS, error messages showed
  file names garbled in translated user interfaces, and several overruns on
  long names, including a crash when restoring two deleted files of the same
  very long name (feature 114).
- **A file that cannot be read while it is added into an archive no longer
  costs the archive's own copy of it.** Adding files into a ZIP archive (F5,
  F6, or an edited file packed back) that already holds a file of the same
  name, answered *Yes* to "overwrite?", removed the old file from the archive
  before the new one was read; when the new one then could not be opened
  (another program had it open, it had vanished) or could not be read to the
  end (a read error), and the answer was *Skip* or *Skip all*, the archive
  lost the old file too. With the ZIP option "Use temporary copy of archive
  for its modifications" turned off it was lost also on *Cancel* and when the
  progress was cancelled. Now the old file stays in the archive exactly as it
  was whenever the new one is not stored, in both modes. In the same place:
  a file added with AES encryption that could not be read to the end was
  stored incomplete after *Skip* (it could not be extracted, and a Move
  deleted the original), and *Cancel* did not stop the operation - now such a
  file is not stored and *Cancel* ends the operation. The 7zip plugin had the
  same loss: a file replacing one in a 7z archive is now offered *Retry* and
  *Cancel* only when it cannot be opened (*Cancel* leaves the archive as it
  was), and a file skipped during a Move is no longer deleted although it was
  not packed (feature 113).
- **An edit of a file from an archive is no longer lost when the other panel
  updates the same archive.** With both panels showing one archive, a file
  opened for editing (F4) in one panel and saved, but not yet packed back,
  was thrown away when the other panel updated the archive (its own edits
  packed on leaving it) or reopened it after another program had changed it:
  viewing (F3) or editing that file again in the first panel extracted it
  from the archive over the edit, and leaving the archive then offered
  nothing - the edit was gone without a word. This happened whenever the
  first panel did not refresh in between (automatic refresh off for the
  drive, a network share that does not report changes, Ctrl+R in the other
  panel). The edited file is now kept until its panel has packed it back. In
  the same place: a file opened for editing whose copy already existed (viewed
  first, or opened in the other panel) could be taken as unchanged when the
  editor saved very quickly, and when memory ran out the copy was deleted
  under the editor just opened; now such a file is not opened for editing and
  "Insufficient memory." is shown. One consequence to know: a file opened
  for editing is kept even when it was not changed, so if another program
  changes that file in the archive meanwhile, the panel that opened it goes on
  showing (and editing) the copy it opened until it is refreshed (Ctrl+R) or
  the archive is left - and packing an edit of it back replaces the other
  program's change, as it already did when the panel was refreshed first
  (feature 112).
- **PictView renames, deletes and saves over the picture it shows.** Since the
  built-in image engine of 0.1.0, the picture shown in a PictView window could
  not be renamed ("The process cannot access the file because it is being used
  by another process") or deleted (Windows' "File in use"), and a second
  PictView window showing the same picture made Save As, Rename and Delete fail
  in the first one. Every PictView window showing the picture now lets go of it
  for the operation and takes it back afterwards: it keeps the picture, its zoom,
  mirror and rotation when the file did not change (renamed, or the operation
  failed), shows the saved picture after a Save As over it, and shows the
  picture as `<Deleted>` after Delete. A failed Save As over the shown picture no
  longer resets the zoom and the mirror. Save As now starts from what the
  picture really is: an opaque PNG, TIFF or icon no longer asks about losing an
  alpha channel; a black-and-white picture is offered "2 colors" and the CCITT
  G3/G4 TIFF compressions; gray and 16-color pictures start at 256 gray levels
  and 16 colors; the window title and Image Information show the picture's own
  colors and bit depth (they said 16777216 colors / TrueColor 24Bit for every
  picture). The *Set as Wallpaper* commands work: *Center*, *Tile* and
  *Stretch* always failed with "Unable to save the image" and then still made
  Windows re-apply the desktop wallpaper without a file; now the picture is
  saved as `%LOCALAPPDATA%\Tandem Commander\PictView_Wallpaper.bmp` and becomes
  the desktop background, *Restore Previous* switches to the remembered
  previous background (also one whose path has accented letters - it was
  garbled; nothing happens when none is remembered) and
  *None* removes the background; nothing changes when the picture cannot be
  saved or Windows refuses it. A TIFF
  comment with letters outside ASCII is now also stored as an XMP description,
  which programs read without guessing the encoding, and a JPEG comment no
  longer ends with a NUL byte (feature 111).
- **Adding a file to a ZIP archive replaces only the file of that name.**
  The ZIP plugin compared names in a way that took names differing in
  letters a Central European code page treats as one - `ĥ.txt` and `Ĺ.txt`,
  `Ítem.txt` and `Ýtem.txt`, `ž.txt` and `ż.txt`, many Cyrillic and Chinese
  pairs - for the same name. Copying `ĥ.txt` into an archive holding
  `Ĺ.txt` asked to overwrite `Ĺ.txt` and, on *Yes*, replaced it; packing
  back an edit of one such file deleted the other one from the archive; and
  answering *Skip* to such a mismatched question while edits were packed
  back could delete the edited file itself and store the other one twice.
  In an archive made on Unix the copied file was even renamed to the other
  file's name and then not found. The plugin now uses the rule of the
  Windows file systems: names are the same only when Windows would see one
  file. The other way round, `č.txt` copied into an archive holding `Č.txt`
  now asks to overwrite it, as `a.txt` and `A.txt` always did (Windows
  cannot hold both in one folder). For the same reason, on a Czech, Slovak,
  Hungarian or Croatian system `cHata.txt` and `chata.txt` were two names
  (the old comparison read "ch" as one letter) and are one now. And when an
  archive held several files of one name in different letter case
  (`ax.txt`, `Ax.txt`), answering *Yes* for one and *Skip* for another
  deleted the first one without storing the new file; now *Skip* keeps only
  that file and the new one is stored. Also: deleting the last file of a
  folder in an archive made on Unix that has another folder differing only
  in letter case (`Dir` and `DIR`) made the emptied folder disappear
  (feature 110).
- **A file viewed or edited from an archive is the file of that archive.**
  Two archives whose names differ only in letters that a Central European
  code page treats as one - `ĥ.zip` and `Ĺ.zip`, `Ítem.zip` and `Ýtem.zip` -
  shared their temporary copies: with both open (one in each panel), viewing
  (F3) a file of the second showed the file of the first, and editing (F4) a
  file of the second opened the first archive's copy; leaving the archives
  then packed that one copy into BOTH archives, so the second archive's file
  was replaced by the first's without any warning. Also: leaving an archive
  discarded the temporary copies of every archive whose name merely starts
  with its name (`p.zip` and `p.zip.zip`), and editing such a file again
  afterwards silently replaced the copy - with the changes not yet packed
  back - by the file from the archive. And one archive opened in both panels
  through two paths of the same folder (a SUBST drive letter,
  `\\localhost\C$\...`) gave one file two temporary copies, so the second
  update replaced the first edit; the two panels now share one copy, as they
  already did for one path. Finally, with both panels showing one archive,
  an update of that archive by another program was not noticed by the
  viewer: F3 went on showing the old content until both panels had left
  the archive (feature 109).
- **Every file edited from an archive is packed back as itself.** Editing
  two files of one archive whose names differ only in letters that a
  Central European code page treats as one - `ĥ.txt` and `Ĺ.txt`,
  `Ítem.txt` and `Ýtem.txt`, `ž.txt` and `ż.txt`, and many Cyrillic and
  Chinese pairs - lost the second edit: its temporary copy was deleted while
  the editor had it open, and leaving the archive did not offer it for the
  update. In a ZIP archive the second file then disappeared from the
  archive entirely when the first one was packed back. Both edits are now
  packed back, each into its own file - in a 7z archive by this change, in
  a ZIP archive in every case together with the ZIP plugin's own fix
  (feature 110, above; before it, only when the two temporary copies ended
  up in one temporary folder). Also: a file opened once through a
  folder typed in another letter case (Change Directory to `archive.zip\DIR`
  for the folder `Dir`) and once through the folder itself got two
  temporary copies, and the second update replaced the first edit; both
  routes now open the same copy, and the update goes into the folder as the
  archive stores it (feature 108).
- **A folder is never copied or moved onto another path of itself.** Moving
  a folder "into the place where it already is" through another path of
  that place - `\\localhost\C$\...`, `\\127.0.0.1\C$\...`, a mapped network
  drive, a SUBST drive letter, a junction, the short (8.3) name of a folder
  above it, a second name of a WebDAV server - deleted the folder's empty
  subfolders, after a string of "Cannot move a file to itself." and "The
  directory is not empty" messages. Moving a folder into itself or into one
  of its own subfolders through such a path moved its whole content one
  level down (`F\a.txt` became `F\F\a.txt`) and deleted the originals, and
  a junction moved onto itself that way was deleted. No file was lost, but
  the folder you had was rearranged. These are now
  refused before anything is touched: "Cannot move a directory to itself."
  (a copy onto itself: "Cannot copy a file to itself."). Copying a folder
  into one of its own subfolders still makes a copy there, as it always did.
  Also: copying (or moving to another drive letter or server name) a file
  that has several hard links onto the very same file through such a path
  asked "Overwrite?" with two identical lines and then failed with a
  sharing error; it is now refused as "Cannot copy a file to itself." -
  overwriting *another* hard link of the file works as before (feature 107).
- **Packing never writes the archive over a file that is being packed.**
  When a multi-volume ZIP archive was created from a folder that held a
  file named like one of its volumes (packing into `a.zip` with `a.z01` or
  `a.z04` among the selected files), the ZIP plugin asked "Overwrite?" and
  on *Yes* overwrote that file with the archive - the file was lost even on
  a copy, and with "delete files after packing" the archive itself was
  broken and the other packed files deleted too. In the Pack dialog,
  choosing *Overwrite* when the archive name was one of the selected files
  deleted that file before anything was packed, with every packer. Both are
  now refused before anything is touched - also when the same file is
  reached under another spelling (an 8.3 name, `\\localhost\C$\...`, another
  letter case, a hard link): the ZIP plugin says "This file is one of the
  files being packed", the Pack dialog "Cannot copy a file to itself." and
  comes back (with feature 119, above, before its "Add or Overwrite?"
  question and naming the archive). Also fixed: answering *Cancel* to the
  ZIP plugin's "Overwrite?" question for the second or a later volume
  deleted the existing file you had just declined to overwrite (feature
  106).
- **PictView's *Save As* saves again, and never loses the file it replaces.**
  Since 0.1.0 Save As (Ctrl+S) could not save anything: every format ended
  with "Unable to save the image". Worse, when the name chosen was an
  existing file, PictView first asked "Do you want to replace it?" and on
  *Yes* **deleted that file** - and then failed to save, so the file was
  simply gone. Now the image is written into a temporary file next to the target first,
  and only a complete file takes the target's place; if anything goes wrong -
  no permission to write in the folder, the file opened by another program, a
  full disk, Esc during the save - the existing file stays exactly as it was
  and the message says why. Save As writes BMP, PNG, JPEG, GIF and TIFF with
  the built-in Windows encoders, with the dialog's color depths, compressions,
  JPEG quality and subsampling, rotation and flip, and a comment (stored as
  UTF-8 text); formats Windows cannot write (PCX, Targa, CEL, IFF, PNM, SGI,
  Sun Raster, RLE, SKA, WBMP) are no longer offered, and the GIF *Interlaced*
  and TIFF *strip* options are disabled (Windows always writes non-interlaced
  GIF89a and its own TIFF strips). Saving over the image shown in the window
  works and the window then shows the saved image. *File > Save As...* is
  back in the viewer's menu (feature 105).
- **The plugins use the file and folder names you give them.** With a
  name containing letters outside the system code page (a Russian or
  Chinese name on a Czech Windows, an emoji) several plugins failed, showed
  the name garbled, or - worse - replaced letters with look-alikes
  (`voilà` became `voila`, fullwidth `ＡＢ` became `AB`) and **used another
  existing file or folder without a word**. The Batch Rename plugin renamed
  a file to `voila.txt` when told `voilà.txt` (and offered to overwrite the
  existing `voila.txt`); a mask such as `Ж*.txt` became `?*.txt` and selected
  other files for renaming; its manual list and history showed accented
  names garbled. The Database Viewer's *Open* opened `voila.csv` instead of
  `voilà.csv`; PictView's *Copy To* copied into the look-alike folder and
  its *Save As* asked to replace the look-alike file; the FTP plugin's save
  dialogs (logs, listings, server types) could overwrite a look-alike file
  and failed for every name with an accented letter; the CAB plugin took the
  next volume from a look-alike folder; Undelete opened a look-alike disk
  image; the ZIP plugin's password and overwrite dialogs showed names
  garbled. All of these now use the exact name. A name too long for a
  plugin's field is now refused with Windows' "The filename or extension is
  too long." instead of being changed; nothing is saved and the dialog stays
  open. In the FTP plugin this also applies to a user name of more than 100
  bytes (about 50 accented letters): Connect and Close refuse it - before,
  such a name was saved and sent in the system code page; FTP passwords are
  no longer limited this way (see *FTP passwords are the text you type*,
  above) (feature 104).
- **Renaming or moving a file no longer deletes it when the server sees the
  new name as the same file.** Some servers treat two spellings of a name as
  one file even though Windows treats them as two, for example `café.txt`
  with the accent stored as a separate character, as on a macOS server, and
  `café.txt` typed on the keyboard. Renaming a file to such a spelling of its
  own name made the program ask whether to overwrite "the existing file"
  (both lines identical), and on Yes it deleted the file it was renaming.
  With *Confirm file overwrite* turned off it deleted it without asking. The
  program now asks Windows whether the existing file is the file itself, and
  renames it through a temporary name instead. Copying a file onto another
  path of itself - a SUBST drive, `\\localhost\C$`, a junction, or a WebDAV
  server reached under two names - is now refused with "Cannot copy a file to
  itself.", and so is moving it to another drive letter or server name of
  itself ("Cannot move a file to itself."); a move within one drive through a
  junction was always harmless (Windows leaves the file where it is). Before,
  the program asked to overwrite the file with itself. Through WebDAV a move
  then deleted the only copy; elsewhere a sharing error stopped it. Renaming
  or moving a symbolic link onto the file it points at deleted that file and
  left a link to itself; it is now refused. The Renamer plugin and PictView's
  Rename follow the same rules (feature 103).
- **The File Comparator compares the files you name.** With a name
  containing characters outside the system code page (a Cyrillic or Chinese
  name on a Czech Windows, an emoji) the comparison failed, and the name was
  saved into the history as `?`. Worse, when files were dropped onto its
  dialog or passed by another program through `fcremote.exe`, some letters
  were replaced by look-alikes - `voilà.txt` became `voila.txt` - and **if
  such a file existed, it was compared instead without a word**. Since the
  first release, `fcremote.exe` (used by version-control and other programs
  to show differences) failed for every name with a letter outside plain
  English, even `Petrů.txt`; and the history list showed every such name
  garbled. All of this is fixed: names of any script and length reach the
  comparison exactly; very long paths no longer freeze the window; a folder
  name ending with a dot or a space is no longer confused with the one
  without. Also fixed: "Insert line" in the list of differences named the
  wrong file; a folder dropped as the second item was taken for a file. An
  old `fcremote.exe` copied elsewhere now reports that it does not match
  instead of waiting forever with `-w` (feature 102).
- **Smaller fixes** (feature 101):
  - The tip of the notification-area icon shows folder names with accented
    and other non-English letters correctly (they were garbled).
  - Pasting a path from the clipboard as a panel path (Ctrl+Shift+V) works
    for paths of any length.
  - *Copy UNC name* says "The path specified is too long." instead of
    failing silently, also in the Find window.
  - Shared folders: a share on `C:\foo` was taken for the share of
    `C:\foobar\...` as well, and deep paths under a share were cut.
  - Dragging part of a very long path from the directory line no longer
    builds a drag image hundreds of thousands of pixels wide.
  - When *Move* into an archive is refused because a folder cannot be read
    or is nested too deeply, the message now says that (it used to speak of
    a link), and long folder names in these messages are shortened visibly
    with "...". New texts in all languages.
- **Window titles show names in any script.** The title of a viewer window
  (Code Viewer, internal viewer, Markdown Viewer, PictView, Database Viewer,
  File Comparator, DiskMap) and of the main window showed `?` for every
  character outside the system code page - a Cyrillic or Chinese file name on
  a Czech Windows, an emoji anywhere - on the taskbar and in Alt+Tab too, and
  two such files in one folder got the same title. The file itself was always
  the right one. The titles are exact now, and the main window no longer
  re-sets its title on every refresh (feature 100).
- **Moving into an archive or to an FTP server no longer deletes files
  outside the selection.** Moving (F6, drag and drop with Move, cut and
  paste) a folder that contained a junction or a symbolic link to another
  folder - or the link itself - into a ZIP, 7z or other archive packed the
  files *behind* the link and then deleted them, without any warning; moving
  such a folder to an FTP server did the same. Those files are not part of
  what you moved. Moving into an archive now shows the existing warning about
  links and does nothing; use Copy (F5) if you want the content. Moving to an
  FTP server moves the link itself and leaves what it points to alone. Every
  release so far was affected (feature 099).
- **Packing from a long folder packs everything.** When a selection with
  sub-folders was packed (Alt+F5, or copied into an archive) from a folder
  whose path was 260 bytes or longer - about 130 accented characters - the
  contents of the sub-folders were left out of the archive **without any
  message**; with *Move* they then stayed on disk. Every file is packed now;
  a folder that cannot be read or is nested absurdly deep is reported. A
  *Move* into an archive whose selection contains such a folder now keeps
  all source files (the warning shown is the one for links) (feature 098).
- **No crash in very deep folders.** Entering a folder whose path was about
  7,500 characters long crashed the program (the directory line); paths up
  to the Windows limit work now, and clicking a part of the path goes there.
- **Change Directory to a long file path** (typing the full path of a file
  of 260 bytes or more) no longer overruns a buffer; the panel goes to the
  folder and selects the file.
- **Pasting a long path** (Ctrl+Shift+V) no longer goes to a cut path -
  paths of any length are accepted (with feature 101, above) - and a path
  copied from a Unicode program keeps characters outside the system code
  page.
- **Copying the UNC name** of a file (on a SUBST drive or a share) no longer
  overruns buffers with long paths.
- **7zip plugin**: two error messages are built with a bound.
- **Archives in deep or accented folders open.** An archive whose full path
  was longer than 259 bytes could not be opened in a panel - with accented
  folder names that is a path of only about 130 characters. The path was cut
  without a word: Enter did nothing, or an error named a path you never
  typed, or - if a file happened to exist at the cut path - **a different
  archive was opened**. ZIP, 7z, TAR and the other archives handled by
  plugins now open at any path length the program can reach, and viewing,
  unpacking, editing with update, adding and deleting work there. A path is
  never cut any more: where a limit remains, the message "The path specified
  is too long." is shown and nothing else happens. Limits that remain:
  archives handled by an external archiver program and by plugins built for
  an earlier version of the program (259 bytes); a folder *inside* an archive
  deeper than 259 bytes; copying to the clipboard or dragging from an archive
  whose name is longer than 259 bytes (feature 097).
- **Paths are refused instead of being cut** in a few more places where a cut
  path could lead somewhere else: the `-L`, `-R` and `-A` command-line
  parameters (the program now says the path is too long instead of starting
  in another folder), assigning a hot path, inserting a panel's path into a
  dialog field, and dropping a path on the directory line or the command
  line.
- **Unpack (Alt+F9) and Pack (Alt+F5) in long folders** no longer overrun a
  buffer: Alt+F9 on an archive in a folder of about 360 bytes or more, and
  the default archive name from a folder name of 260 bytes or more.
- **ISO plugin**: opening an image that cannot be read at a path of 240 bytes
  or more could crash the plugin while it built the error message.
- **An edited file with an accented name is packed back into its archive.**
  When you edited a file inside an archive (F4, or Enter and the program it
  opens) and its name contained any character outside plain English letters
  - `článek.txt`, a Cyrillic name - the program did not offer to update the
  archive when you left it or closed the program, and said nothing: **the
  edit was lost**. This affected every release so far, for ZIP, 7z and every
  other archive type. The archive is now updated as for any other file. A
  temporary copy that cannot be examined for another reason is offered for
  the update too, instead of being forgotten (feature 096).
- **Opening or editing a file deep inside an archive works.** When the path
  of the archive, the folder inside it and the file's name together came to
  about 520 bytes or more (for example 200 + 200 + 130), Enter and F4 on the
  file ended with "File not found" - the program asked the archiver for the
  folder instead of the file. F3 was not affected. The right file is opened
  now (feature 095).
- **A ZIP password with characters outside the system code page protects the
  archive.** The ZIP plugin replaced every character the system code page
  does not contain with `?` before using the password - without saying so. On
  a Czech Windows an archive encrypted with a six-letter Cyrillic word was
  really encrypted with `??????`: any other six-letter Cyrillic word opened
  it, and other programs refused the word you had typed. Such a password is
  now used as typed. Passwords made of characters of the system code page
  (for example Czech letters on a Czech Windows) are used exactly as before,
  so 7-Zip and earlier versions keep opening new archives. **Archives you
  made earlier with such a password still open with it** - but they stay as
  weak as they were; to protect the content with the real password, unpack
  the archive and pack it again. Self-extracting archives are not changed:
  their password prompt is a separate small program that still reads the
  password the old way. With AES encryption a password that needs more than
  128 bytes is refused (65 or more Cyrillic letters, for example); until now
  it was accepted and replaced by question marks.
- **ZIP archives encrypted on other systems open.** An archive whose key was
  made from the password's UTF-8 form (usual on Linux and macOS) never
  opened, and an AES-encrypted archive made by a console tool that used the
  DOS code page did not open either. The typed password is now tried in each
  of these forms, file by file.
- **A ZIP password of 255 characters is used whole**; the last character was
  dropped.
- **Less damage from a wrong ZIP password.** The classic ZIP encryption lets
  a wrong password through its quick check about once in 256 tries; the file
  was then unpacked as garbage over an existing file and deleted after the
  checksum failed. Where the plugin now tries several forms of a password, it
  checks the content before it touches the target file.
- **The ZIP plugin no longer writes the password into the text of a crash
  report**, and removes passwords from memory when it is done with them.
- **A very long SFTP password or key passphrase is sent as typed.** From 512
  bytes on (256 accented letters, for example) it was sent garbled. The
  password fields now take up to 511 characters, all of them sent correctly.
- **7z and RAR archives with a non-English letter in the password open, and
  the 7zip plugin encrypts with the password you type.** Since the first
  release the plugin garbled every password containing a character outside
  ASCII (for example `ř`) before using it. An archive encrypted in another
  program with such a password could not be opened; an archive created by
  the plugin was encrypted with the garbled password, so other programs
  could not open it with the password you had typed - and neither could the
  plugin on a computer with another system code page. The password is now
  used exactly as typed, with any characters. **Archives made by earlier
  versions still open with the password you remember**: when the typed
  password is refused, the plugin tries the form the earlier version used,
  file by file, without asking again. Files you add to such an archive keep
  the archive's existing password form, so it stays openable as a whole;
  to get an archive every program opens with the password as typed, unpack
  it and pack it again. (This replaces the note under *Added* that passwords
  could contain only code-page characters - they did not work correctly
  either.)
- **A wrong password for a 7z archive is reported.** With a wrong password
  for an archive whose file names are not encrypted, unpacking produced
  nothing and showed no message. It now says that the data could not be
  unpacked and that the password may be wrong, once per operation, and goes
  on with the files that can be unpacked.
- **Find Files accepts any text.** Characters outside the system code page
  typed into *Named*, *Look in* or *Containing* became `?`, and *Look in*
  showed `?` even for a folder it was opened from - so a search in a folder
  named, say, in Cyrillic on a Czech Windows found nothing. The fields now
  keep what you type and the search uses it.
- **Configuration keeps such text when typed**: hot paths, User Menu
  commands, arguments and directories, viewer and editor commands, and the
  items edited in place in the lists.
- **The command line keeps such text**: typed, pasted, dropped, or inserted
  with Ctrl+Enter - a file named `日本.txt` was inserted as `??.txt`. The
  command runs with the real name and the history stores it.
- **Alt+letter with an accented letter in the main window** no longer does
  the wrong thing: the letter was compared as a different character (`ř` as
  `Y`), and menu shortcuts on accented letters never worked.
- Text too long for a field's storage is cut at a whole character instead of
  being stored with `?` in place of the characters outside the code page.

- **The cursor stays on a file whose name differs only in the case of an
  accented letter.** After a refresh, after returning from a subfolder, or
  when another program renamed `Č.txt` to `č.txt`, the cursor jumped to
  another file. And in a folder holding names that the old comparison
  confused (`ĥ` and `Ĺ` on a Central European system) the cursor could land on
  the wrong one of them - Enter then opened the other folder, F3 showed the
  other file.
- **Renaming a file or folder only in the case of an accented letter** is
  treated as a rename of that one item - as it always was for `a.txt` to
  `A.txt` - in Quick Rename, in the Rename and Move dialogs, and in a move or
  copy onto the same folder. Two different files whose names the old
  comparison confused now get the usual overwrite question instead of a bare
  error.
- **Paths are recognised as the same place regardless of the case of accented
  letters**: a folder typed as `c:\článek` is the folder `C:\Článek` for the
  directory history (one entry, not two), for the remembered cursor position
  when you return to the parent folder, for the refresh after another program
  changed the folder, for stepping to the next file in a viewer, and for an
  archive open in both panels.
- **Selections and hidden names survive a refresh for such names too.** The
  lists the program keeps of selected, hidden or dragged names were ordered
  and searched by the old comparison.

- **PictView and the Database Viewer no longer write past a buffer in a deep
  folder.** When the full path of the next or previous file was 260 bytes or
  longer, stepping to it (Space, Backspace) - or just the viewer refreshing
  its toolbar - wrote the name into a buffer of 260 bytes. Depending on what
  lay behind it the viewer misbehaved or the program crashed. Both viewers
  now take names of any length.
- **An anonymous FTP login no longer sends an address at somebody's
  domain.** When you connect anonymously and never set an e-mail address in
  the FTP plugin's configuration, the plugin sends a placeholder as the
  password, as anonymous servers expect. It was `name@someserver.com` - an
  ordinary domain that belongs to somebody else. It is now `anonymous@example.com`; `example.com`
  is reserved for examples and belongs to nobody. A stored old placeholder is
  replaced; an address you entered yourself is kept (feature 090).
- **File names with an unpaired surrogate work in plugins.** A file name may
  contain half of a UTF-16 surrogate pair (NTFS allows it, some tools produce
  it). The program itself has handled such names since 0.1.5; the helpers
  plugins use to convert names did not, so a plugin could fail to open such a
  file, and the 7zip plugin replaced the character in 7z archives. Names now
  pass through plugins unchanged in both directions.
- **Moving files into a 7z archive no longer deletes a file that was not
  packed.** When a file met a folder of the same name in the archive, it was
  left out of the archive but deleted from the disk as if it had been moved.
- **Adding a folder that already exists in a 7z archive keeps its entry.**
  The folder's own entry (its time and attributes; for an empty folder the
  folder itself) was dropped from the archive.
- **Adding a file into a 7z folder whose name had to be made safe** (see
  *Unpacking a 7z archive can no longer write outside the target folder*)
  replaces the existing file after the usual question, instead of storing a
  second copy.
- **A password typed as part of an address is no longer kept in history.**
  Typing `ftp://user:password@server` into FTP Quick Connect, Change Directory
  (Shift+F7), a Copy or Move target (also the FTP plugin's download target),
  Find's *Look in* field or the command line still uses the password for that
  operation, but the drop-down list and the saved history now hold
  `ftp://user@server`. Until now the password was saved in the registry as
  plain text, even without *Save password*, and was included in an exported
  configuration. Histories saved by 0.1.8 and older are cleaned when this
  version next saves its configuration (the FTP Quick Connect history once the
  FTP plugin has been used in that session). On the command line every address in
  the command is cleaned, so a recalled command such as
  `curl ftp://user@server/file` needs the password again. Not recognised: a
  password containing `/`, and on the command line a password containing a
  space, a quote, `<` or `>` outside a quoted address — use the password field.
- **A Markdown document can no longer open a web page or another window by
  itself.** A document could make the Markdown Viewer open the default browser
  at an address of its choosing without any click (for example with an
  automatic page refresh), or open further viewer windows and messages. Links
  now open only when you click them or activate them with the keyboard. Both
  viewers share this rule; the Code Viewer opens no links at all.
- **Remote images in the Markdown Viewer** (after *View ▸ Load Remote Images*)
  no longer identify themselves as `OpenSalamander-mdview` but as
  `TandemCommander-mdview`; they neither store nor send cookies; and the
  viewer no longer signs in automatically when a server asks for Windows
  authentication — a server on your local network could make it answer with
  your Windows account. An error page from the server is shown as a broken
  image instead of being handed to the viewer as image data. On a network
  whose proxy server requires signing in with your Windows account, remote
  images therefore no longer load.
- **Cancelling the Master Password prompt no longer saves an SFTP password or
  passphrase in the weaker scrambled form.** When a Master Password is in use
  but not yet entered, saving the bookmark asks for it; cancelling used to save the
  secret anyway, only scrambled. It is now not saved and *Save password* is
  turned off, as the FTP plugin always did; the connection still uses it.
- **Stronger protection of saved passwords.** The random values behind the
  encryption of saved passwords (with a Master Password) now come from
  Windows' cryptographic random generator instead of a generator seeded with
  the time and the process number. Passwords saved by older versions are read
  as before.

- **External archivers start.** The program runs the archiver itself instead
  of the missing `salspawn.exe` helper. If the archiver's program cannot be
  found, the message names it and points to *External Archivers Locations* or
  *Archivers Autoconfiguration*; any other launch error names the program and
  the reason instead of suggesting a step that cannot help.
- **Encrypted ZIP archives get unpredictable salts.** When the ZIP plugin
  encrypts a file with AES, the salt that, together with the password,
  determines the file's key now comes from Windows' cryptographic random
  generator; so do the random bytes of the classic ZIP 2.0 encryption header.
  Until now both came from a generator seeded with the time and the process
  number, so the salts of an archive could be reproduced by guessing when it
  was made, which helps an attacker prepare a password search in advance; two
  program runs that started with the same seed would even produce the same
  salts. Archives made by earlier versions open as before but keep the salts
  they were made with — re-create sensitive ones to get new salts. ZIP 2.0
  encryption itself remains weak by design; use AES for anything that matters
  (feature 086).
- **Unpacking a 7z archive can no longer write outside the target folder.**
  The 7zip plugin used each name stored in the archive as it was, so a
  crafted archive could place files outside the target folder (`..\`), at an
  absolute path or on another drive, or into a hidden NTFS stream of a file
  (`name:stream`). Names are now made safe before anything is written: such
  parts are removed or replaced, the same way for 7z and RAR, and the panel
  shows each item under the name it will be unpacked with. This affected all
  earlier versions.
- **7-Zip security fixes.** The new engine fixes, among others, a 7z PPMd
  decoding defect (CVE-2023-31102) and an endless loop on crafted data
  (CVE-2024-11612), and the RAR decoder defects that matter now that RAR is
  read (CVE-2018-5996, CVE-2018-10115, CVE-2025-53816).
- **Encrypted 7z archives get unpredictable random values.** The value that
  starts the encryption of each encrypted 7z archive (its initialisation
  vector, now 16 bytes instead of 8) comes from a generator seeded by Windows'
  cryptographic random source; the old engine seeded it only with the time and
  the process number, like the ZIP plugin's salts before feature 086. Archives
  made earlier open as before — re-create sensitive ones to get new values.
- **Unpack and delete keeps a 7z archive that did not unpack completely.**
  When a file could not be unpacked (a damaged file, a CRC error, or a name
  too long to unpack), the archive was deleted anyway. It is now kept; so is
  an archive with links that were left out (see *RAR archives* under *Added*).
- **Cancelling while unpacking a 7z archive no longer deletes the wrong
  file.** After choosing *Skip* for a file that already existed and then
  pressing Cancel, the plugin could delete that existing file; in an archive
  compressed as one block it could delete the last file it had unpacked
  completely. Only the file being written at that moment is removed now.
- **A damaged file in a 7z archive is always offered for keeping or
  deleting.** This was asked only for one kind of error; after a CRC error
  the damaged file was kept without a word beyond the error message.
- **A wrong 7z password is asked for again.** After an unpacking error in an
  encrypted archive the plugin kept using the same password for the rest of
  the session; it now asks again at the next operation.
- A very long archive path could crash the 7zip plugin while it showed an
  error message.
- **The 7zip plugin removes the remembered password from memory completely**
  when the archive is closed; until now part of a long password stayed
  there.
- **The *Word size* chosen for 7z packing is used.** The setting in the 7zip
  plugin's compression options was never passed on correctly, so every 7z
  archive was made with the compression level's default instead. Archives
  made now follow the setting; they may come out somewhat smaller or larger
  than before, and every 7-Zip version reads them.

### Removed

- The MS-DOS archivers (ARJ 2.60, LHA 2.55, UC2, JAR, RAR 2.50, PKZIP/PKUNZIP
  2.04g, ACE). 64-bit Windows cannot run 16-bit programs.
- JAR, ARJ, ACE and PKZIP for Windows, and the *1.44MB volumes* presets.
  These programs are discontinued, and ACE's extractor had a widely exploited
  security defect. ZIP is handled by the ZIP plugin as before. ARJ and LZH
  archives can still be opened with 7-Zip installed.
- **Your configuration is cleaned up once** (configuration version 106).
  Removed are the packer and unpacker entries that call one of the removed
  archivers, including ones you edited, the floppy-volume presets, and the
  archive associations of the removed archivers. None of them could run.
  The old default RAR packer becomes *RAR (WinRAR)*. Entries that call a
  program by its own path are kept unchanged, unless their arguments are
  exactly one of the old *1.44MB volumes* presets. The archiver settings saved by
  this version are not meant to be read by 0.1.8.
- **`7zwrapper.dll`**, a helper of the 7zip plugin that nothing used. An
  update removes it from the installation.

## [0.1.8] — 2026-09-20

**Build 192.** Feature release. Each panel can now keep several directories
open in **tabs**, the way a web browser does: a strip of tabs sits above the
panel's Directory Line, every tab remembers its own directory, view, sort
order, filter, cursor, selection and Back/Forward history, and the whole set
of tabs comes back at the next start. Tabs are on by default; one checkbox in
Configuration turns them off and restores the previous look and behaviour
exactly. The program also starts on a computer without the Microsoft Visual
C++ runtime, and two things antivirus engines objected to are gone: the
in-memory patch of a Windows function at start-up and the crash-reporting
helper process. When an update is installed while the program is open and
idle, it now closes without asking anything and is started again afterwards.

### Added

- **Panel tabs.** Above the Directory Line of each panel there is now a tab
  strip. The `+` button (or Ctrl+Shift+T) opens a new tab with the current
  directory; clicking a tab shows it; the active tab carries a close button
  (Ctrl+Shift+W closes it too, the last tab of a panel never closes). Tabs are
  titled by the directory they show — the folder name, the archive name for an
  archive, or the drive letter for a drive root. Middle-clicking a folder in the
  panel opens it in a new tab in the background (in archives and on plugin
  file systems as well), middle-clicking a tab closes it, and tabs can be
  dragged into a new order. The right-click menu of a tab offers *New Tab*,
  *Duplicate Tab*, *Close Tab*, *Close Other Tabs* and *Close Tabs to the
  Right*; the same commands, plus *Next Tab* (Ctrl+Shift+Page Down) and
  *Previous Tab* (Ctrl+Shift+Page Up), live in a new *Tabs* submenu of the
  *Left* and *Right* menus. When more tabs are open than fit into the strip,
  they shrink and a list button at the right end names them all. Clicking a
  tab of the inactive panel activates that panel and shows the tab in one
  step; the keyboard focus never leaves the file list.

  Returning to a tab reads its directory again, so what you see is always
  current; the cursor, the selection and the scroll position are put back. A
  tab whose directory has disappeared falls back to the nearest existing parent
  and keeps following the panel. Leaving a tab is the same as leaving its
  directory any other way: an archive offers to update files you edited inside
  it, a plugin file system (FTP, SFTP) applies its own rules for keeping or
  closing the connection, and cancelling such a question leaves the tab where
  it was. Two tabs on the same connection share it.

  The tabs of both panels are saved with the configuration (on exit, or with
  *Save Configuration*) and restored at the next start; an archive or plugin
  file system tab is opened only when you click it, a plugin asks for its login
  as usual, and no password is ever stored with a tab. A panel whose active
  tab was a plugin file system at exit starts in its last disk directory, as
  before.

  *Show tabs in panels* in Configuration ▸ Appearance turns the feature off:
  the strips disappear at once, each panel keeps the tab it was showing (the
  dialog says how many tabs will be closed and asks first), the *Tabs*
  submenus vanish and the four shortcuts do exactly what they did in 0.1.7.
  With the option off the program is, pixel for pixel, the previous version.

- **Manual.** A new *Tab Strip* page under Panel Components, the four
  shortcuts in the keyboard shortcuts table, and the new option on the
  Appearance page.

### Changed

- **The Markdown viewer renders on the same hardened surface as the Code
  viewer.** Both viewers now share one rendering host inside the program, so
  they apply one and the same security lockdown. For an ordinary Markdown
  document nothing changes — text, tables, code, images, colour schemes, zoom,
  search, View Source, links and the instant second open all behave exactly as
  in 0.1.7. For a document that tries something it should not, the viewer is
  stricter: a file download started by the document is refused (previously the
  browser engine's own handling applied), and the document is delivered with a
  content policy, so an element the viewer already refused to fetch — a remote
  image without your consent, an embedded frame, a web font — is now refused
  one step earlier. Scripts remain switched off and the viewer still makes no
  network connection of its own.

- **Ctrl+Shift+Page Up / Page Down switch tabs while tabs are on.** Until now
  these two combinations were undocumented duplicates of Shift+Page Up /
  Page Down (page-and-select). With tabs turned off they keep that behaviour.

- **After a crash the program itself tells you where the report is.** The
  text report is written as before (exception details, registers, call
  stacks, loaded modules — no memory dump, nothing is sent anywhere), now
  under the name `TC<version>-<date>-<time>.TXT` in
  `%LOCALAPPDATA%\Tandem Commander`, and a message names the full path so
  you can attach the file to an issue on GitHub. The folder is created when
  it is needed; previously the report was silently lost on a machine where
  that folder did not exist yet. Old reports left in the folder are never
  touched. The Task List *Break* command ends in the same report and message.

- **Starting the program no longer rewrites Windows system code in memory.**
  Since its Open Salamander days the program patched a Windows function
  (`SetUnhandledExceptionFilter`) inside its own process at every start so
  that no add-on could take over crash reporting. Behaviour-based antivirus
  engines treat exactly this pattern as suspicious, and it is one likely
  reason for false alarms such as the reported Avast detection. The patch is
  gone; crash reports are produced exactly as before, and the reporter simply
  re-registers itself periodically instead.

- **Updating while the program is open.** When an installer has to replace the
  program's files — `winget upgrade`, or Setup run by hand — Windows asks the
  running program to close. Tandem Commander now treats that request for what
  it is: nobody may be sitting at the computer. If it is idle it closes without
  asking anything — not even *Confirm on program exit* — saves the configuration
  exactly as a normal exit does (and leaves it alone when *Save configuration on
  exit* is off), and **is started again when the update is finished**, with the
  same directories, tabs and active tab; an instance started with its own title
  prefix or icon (`-t`, `-i`) comes back with them. Setup's
  `/NORESTARTAPPLICATIONS` switch keeps it closed. Nothing else restarts the
  program: not a crash, not a sign-out, not a reboot.

  If closing would need a decision or would interrupt something, the program
  **declines at once** and the update fails the way it always did (exit
  code 5, the installation is rolled back, nothing is changed): while a file
  operation or a search is running, while a dialog is open, while files edited
  from an archive wait to be packed back, while a panel shows an FTP or SFTP
  connection — and also **while a window of a plug-in is open, including a
  viewer window such as the Code Viewer's**. Close those windows before
  updating. (The program's own viewer and idle Find windows close by
  themselves.) Closing plug-in viewers automatically needs a change to the
  plug-in interface and is planned separately.

  Until now the program answered such a request with its ordinary exit and
  all of its questions. With a copy running or a plug-in viewer open, the
  installer gave up after five seconds, a question stayed on the screen, and
  when somebody answered it later the program exited on its own with no
  installer left to start it again. Signing out, shutting down and the normal
  exit are unchanged. The restart works for updates *from* this version on: a
  0.1.7 that is closed for the update to 0.1.8 stays closed.

### Fixed

- **An update no longer leaves `salmon.exe` behind.** The crash-reporting
  helper was removed from the product in this version, but Setup never deletes
  a file merely because a new version stopped shipping it, so every
  installation upgraded from 0.1.7 or older would have kept the file in its
  `utils` folder — the very file antivirus products flag. The installer now
  removes it after the new files are in place. (It was also this helper, not
  the program, that made every update over a running 0.1.7 fail: Windows
  cannot close a program that has no window, and gives up on the whole request
  when it finds one. Updating a running 0.1.7 to this version works.)

- **The program starts on a computer that has no Microsoft Visual C++
  runtime installed.** Every version from 0.1.0 to 0.1.7 depended on the
  "Microsoft Visual C++ 2015-2022 Redistributable (x64)" being present, but
  neither installed it nor said so: on a computer without it the installer
  finished normally and Tandem Commander then refused to start with
  *"The code execution cannot proceed because VCRUNTIME140.dll was not
  found"*. The runtime files now ship inside the program folder, so no
  separate installation is needed. Nothing changes on computers that already
  had the runtime.

- **The viewer's title bar is readable for files under very long paths.**
  Opening a file whose full path is longer than about 260 bytes showed the
  title — the file name, the word *Viewer* and the coding — with garbled
  accented characters. The name was being cut in the middle of a character,
  which made the whole title fall back to the legacy code page. Paths at or
  below that length were never affected.

- **Hardening, with no known way to trigger it.** Three internal copies that
  could write past their storage were bounded: the viewer's lookup of a
  conversion name, the File Comparator's file header, and the argument check of
  the conversion service offered to plugins. No shipped configuration reaches
  any of them — the longest conversion name in `convert.cfg` is 33 bytes and
  every path shown in the comparator is already length-limited — so nothing
  users have seen is being repaired here.

### Removed

- **The crash-reporting helper `salmon.exe`.** Since the first release the
  program started a second process alongside itself whose job was to capture
  a memory dump when the program crashed and upload it. Neither has been true
  for a long time: uploading was switched off in 0.1.0, and no memory dump was
  ever produced because the helper needed a debugging library the product
  does not ship. What remained was a background process that waits to read
  the program's memory — the exact pattern behaviour-based antivirus engines
  flag, and users reported their antivirus blocking Tandem Commander because
  of it. The helper, its start-up question about "older bug reports" (which
  used to hold the main window unresponsive until answered) and its registry
  key are gone; the `utils` folder keeps its other files.

## [0.1.7] — 2026-08-29

**Build 191.** Installer fix. Unattended installation — `/VERYSILENT` and
`/SILENT` — works for the first time; it had been failing outright since
version 0.1.0. Nothing in the application itself changed from 0.1.6: the source
code is identical, only the installer script and the build number differ.

### Fixed

- **Unattended installation works.** Running the installer with `/VERYSILENT`
  or `/SILENT` aborted immediately without installing anything, reporting exit
  code 1 and, in an installation log, "Failed to proceed to next wizard page".
  Every published version from 0.1.0 to 0.1.6 was affected, so scripted and
  managed deployment was impossible — the installer could only ever be run by
  hand. Cause: the AI disclaimer page keeps the *Next* button disabled until
  the checkbox is ticked, and a silent installation still walks through the
  wizard's pages even though it shows none of them, so it met a button it
  could not press. The page is now skipped in a silent installation, exactly
  as the licence page always was. Interactive installation is unchanged — the
  disclaimer still has to be accepted before *Next* becomes available.

  This is also what stopped Tandem Commander from being accepted into the
  Windows Package Manager catalogue: its validation installs every submitted
  package unattended.

## [0.1.6] — 2026-08-29

**Build 190.** Feature release. Pressing F3 on a source or configuration file
now opens a new **Code Viewer** with syntax highlighting in a choice of twelve
colour schemes, covering over 200 languages and formats. The **Command Shell**
command (`Num /`) is no longer tied to Command Prompt — it can open Windows
PowerShell, PowerShell 7, Windows Terminal, Git Bash or any program you name.
This is also the first release published to the Windows Package Manager
catalogue, so Tandem Commander can be installed and updated with `winget`.
Existing behaviour is unchanged for anyone who touches neither setting.

### Added

- **Code Viewer: F3 shows source and configuration files with syntax
  highlighting.** A new plugin takes over F3 for source code, markup and
  configuration formats — `.cpp`, `.c`, `.h`, `.cs`, `.java`, `.js`, `.ts`,
  `.py`, `.php`, `.rb`, `.go`, `.rs`, `.sql`, `.xml`, `.json`, `.yaml`,
  `.toml`, `.ini`, `.sh`, `.ps1`, `Dockerfile`, `Makefile` and some two
  hundred more, `.txt` and `.log` included (those open as plain text with line
  numbers). Comments, strings, keywords and numbers are coloured, lines are
  numbered, and the detected format is named in the title and the status bar.
  The window is read-only in the strict sense: the file on disk is never
  modified. Twelve colour schemes ship — five light (GitHub Light, Light Plus,
  One Light, Solarized Light, Catppuccin Latte) and seven dark (GitHub Dark,
  Dark Plus, One Dark Pro, Solarized Dark, Catppuccin Mocha, Gruvbox Dark
  Medium, Nord) — plus a "follow the application theme" option; switching
  recolours the open file without reloading it and keeps the scroll position.
  Ctrl+PgDn / Ctrl+PgUp move to the next and previous file of the panel, and
  the usual Find, word wrap, whitespace display and font size controls are on
  the menu. Like the Markdown viewer, the Code Viewer renders through the
  Windows WebView2 engine and shares the same warm engine, so only the first
  view of a session pays the start-up wait. Nothing from a viewed file is ever
  executed and no network request is made, whatever the file contains.

- **The Command Shell command opens the program you choose.** *Commands →
  Command Shell*, `Num /`, `Ctrl+/` and the toolbar button used to open the
  system Command Prompt with no way to change it. A new **Command Shell** page
  in the Configuration dialog (after *Hot Paths*) offers Command Prompt (the
  default, and exactly today's behaviour), Windows PowerShell, PowerShell 7,
  Windows Terminal and Git Bash — each located automatically wherever it is
  installed — or a *Custom* program with your own arguments, which may use
  `$(FullPath)` for the panel directory and `$[NAME]` for environment
  variables. A preset that is not installed is marked in the list and refused
  on OK. The command line box at the bottom of the window is unaffected and
  keeps running typed commands through the system interpreter.

- **Installation and updates through winget.** Tandem Commander is published
  in the Windows Package Manager catalogue as `PavelStupka.TandemCommander`,
  so it can be installed with `winget install tandemcommander` and updated
  with `winget upgrade`. It installs for all users, exactly as the installer
  does on its own. Availability follows Microsoft's
  acceptance of the submission; the download on the website and on GitHub is
  unchanged and stays the primary channel.

### Changed

- **Source and configuration files no longer open in the built-in text
  viewer** on F3, because the Code Viewer claims them. The built-in viewer is
  still available on **Alt+F3**, and the Code Viewer declines files it cannot
  handle (very large or binary content) and offers to open them there. Which
  file types each viewer takes can be changed in Plugins Manager as for any
  viewer plugin.

- The default build now ships **20 plugins** instead of 19; `codeview.spl`
  carries its own highlighting data, so the installed program and the
  installer download are noticeably larger than 0.1.5.

- The remembered *last used page* of the Configuration dialog shifts by one
  for pages after *Hot Paths*, once, because the new page is inserted there.

### Fixed

- **Environment variables in user-menu arguments expand correctly when their
  value falls outside the Windows code page.** `$[USERPROFILE]` and the like
  used to lose accented characters — on an account named, for example, *Jiří
  Novák* the expanded path did not exist and the command failed.

## [0.1.5] — 2026-08-25

**Build 189.** Bug-fix release built on a product-wide review of how the
application handles accented and non-Latin text: files and folders with such
names now work in Compare Directories, on the command line, with the external
archivers, in the cloud entries of the drive bar, in shortcuts and Explorer
drag-and-drop, in volume information and in the remaining dialogs and lists —
and the crash that a long or non-Latin name on the command line could cause is
gone. Files whose name contains a broken (unpaired-surrogate) character can be
deleted, copied, moved, renamed and viewed at last, byte counts no longer show
a stray `Â` in accented languages, and Markdown files open instantly after the
first view of a session. Full Debug and Release builds and the unit test suite
(1301/0) pass.

### Added

- **Markdown files open instantly after the first view in a session.** The
  Markdown viewer (F3) renders through the Windows WebView2 engine, and the
  engine used to shut down whenever the last viewer window closed — so almost
  every open paid the engine's start-up wait as a visibly empty window before
  content appeared. The engine is now kept ready in the background from the
  first Markdown view until the application exits: only the first view of a
  session (at most) shows the start-up wait; following links between documents
  and every later F3 render immediately. Sessions that never view a Markdown
  file are completely unaffected — nothing is started ahead of time. A new
  option in Plugins Manager → Markdown Viewer → Configure ("Keep the rendering
  engine ready for instant viewing", enabled by default) trades the instant
  opening back for the lower memory use of the old behavior when disabled.

### Changed

- The Markdown viewer's browser cache moved to a product-wide location
  (`%LOCALAPPDATA%\Tandem Commander\WebView2`); the old `mdview.WebView2`
  cache folder is removed automatically on first use. The cache holds no
  user data.

### Fixed

- **Files and folders with accented names work in the places that still refused
  them.** Comparing two folders by content no longer reports an error for every
  accented file, and no longer asks "cannot read directory" once per accented
  subfolder. Editing a file inside an archive and then using *Copy To…* actually
  copies it — before, nothing was copied and nothing was said, so the edit was
  left in a temporary file. Dragging a file from Explorer onto the command line,
  the status bar, the toolbar or an open viewer window is accepted instead of
  silently refused. Pressing Enter on a shortcut whose path — or whose target —
  contains an accent now follows it into the folder instead of treating it as a
  file. Creating a self-extracting archive, creating a link, listing a typed
  file mask, and running a user-menu item "through a batch file" or with a
  `$(DOSFullName)`/`$(DOSPath)` variable all act on the right files.

- **The command line inserts the name you see.** Ctrl+Enter and Ctrl+Space /
  Ctrl+[ / Ctrl+] used to fill the command line with unreadable characters for
  any accented name, so pressing Enter ran the command against a file that does
  not exist. One limitation remains: a name containing characters your Windows
  code page has no room for (Cyrillic on a Central-European system, say) is now
  inserted with `?` in their place — wrong, but visibly wrong instead of
  silently wrong. Making those work needs the command line to become a Unicode
  control, which is a separate change.

- **The program finds its own files when the account name or install folder is
  accented.** F1 opens help instead of reporting that help cannot be found; a
  `config.reg` placed next to the program or in `%APPDATA%\Tandem Commander` is
  imported again; a user-menu item using `$(SalDir)` or `$(SalPath)` launches;
  `-C <path>` accepts an accented configuration path; and the "My Documents"
  entry in the drive bar works. Starting an external archiver no longer fails
  with a message blaming the archiver for what was the program's own path.

- **Cloud folders open.** Choosing OneDrive — personal or Business — Dropbox or
  Google Drive from the drive bar or the Change Drive menu now opens that
  folder. Before, whenever the folder's path contained an accent, the panel
  silently went to a parent folder instead, so the entry looked as if clicking
  it did nothing. Google Drive was affected even without an accented account
  name.

- **External archivers handle accented names.** Packing a file whose name has
  accents into a RAR/ARJ/LHA/UC2/ACE archive used to fail with the archiver
  reporting it could not find the file; unpacking into an accented folder, or
  working with a temporary folder whose path is accented, failed with "cannot
  create the file list" or a MoveFile error and left the temporary folder
  behind. How an archive's contents are *displayed* is unchanged — that half
  needs the whole listing to move at once and is still to come.

- **Volume information, `subst` drives and shared folders.** Ctrl+F1 on a
  network drive or a junction shows the share or link target readably; a volume
  mounted into an accented folder, or a UNC share with an accented name, reports
  its file system, label and flags instead of nothing; deleting a junction or
  symlink on a `subst` drive is confirmed as a link, not as a plain folder; a
  drive labelled with characters outside your code page shows its label instead
  of question marks; and a shared folder with an accented share name gets its
  shared-folder marker.

- **The internal viewer keeps its default character set.** Choosing one of the
  Central-European conversions (Kameničtí, KOI-8 ČS2) as the default no longer
  loses it on the next start. The viewer's window title shows accented file
  names correctly — in Czech, Slovak and Hungarian it was unreadable for every
  accented name, with or without a conversion selected.

- **Readable text in the remaining dialogs and lists.** The "Reading path…"
  wait window, the Location column and the *Keyboard Shortcuts* list in the
  Plugins Manager, the *Save Configuration* overwrite prompt, the directory-line
  tooltip when the path is very long, the archiver names in the Pack/Unpack
  dialog, and the ZIP overwrite prompt (which showed a stray `Â` for every file
  of 1000 bytes or more on a Czech system) all show their text correctly.

- **User-menu icons.** An item whose icon comes from a program stored under an
  accented path shows that icon instead of the default one — the icon picker had
  been showing it correctly all along.

- **Markdown Viewer keeps "instant view" after being reloaded.** Unloading and
  reloading the plugin in the Plugins Manager left the fast-start engine
  permanently disarmed, so every later view paid the slow first-time start.

- **File Comparator: the window title and the path bar.** A binary comparison
  showed the uncorrected title, and the path bar could come up empty.

- Environment variables such as `%USERPROFILE%` expand correctly on an accented
  account name — typing `%USERPROFILE%\Desktop` into Change Directory or the
  command line no longer reports that the path does not exist, file types whose
  icon is registered under such a path show their real icon, and programs
  started from Tandem Commander inherit correctly encoded per-drive folders.

- **A crash when putting a long or non-Latin file name on the command line.**
  Ctrl+Enter (insert the focused name) and Ctrl+Space / Ctrl+[ / Ctrl+] (insert
  the panel path) copied the text into a fixed 260-byte buffer. A name of about
  87 Chinese/Japanese characters, or 130 accented ones, or any long path,
  overflowed it and Windows terminated the program on the spot — losing the
  panel state and selection. Found by review, not from a report.

- **The Windows taskbar jump list now works for hot paths with accented names.**
  Right-clicking the taskbar icon showed such entries as mojibake, and clicking
  one did nothing at all, because the entry was built with the legacy text API
  while the launched program reads its arguments as Unicode.

- **A remembered directory with accented characters survives a restart.** The
  per-drive "return to this directory" value was saved correctly but read back
  through the legacy code page, so on the next start the panel silently fell
  back to an ancestor directory.

- **Leftover temporary files are cleaned up on profiles whose name or TEMP path
  contains accented characters.** Viewing files from archives or plugins left
  `SAL*.tmp` directories behind forever, a new one was created for every cached
  file instead of reusing the existing one, and the "delete leftover temporary
  directories?" prompt at startup either deleted nothing or never appeared. The
  same repair applies to the temporary-directory cleanup offered to plugins.

- **Rubber-band selection matches what is drawn.** Dragging a selection
  rectangle over files with accented names selected too many, because the
  panel measured the name's bytes rather than its characters.

- **Plugins Manager: the "Show in Change Drive menu" label is no longer
  mojibake** in Czech, Slovak, Hungarian, German and Spanish. This was a
  regression introduced by the 0.1.2 fix that repaired the plugin *name* on the
  same screen and left the label beside it unconverted.

- **ZIP: the overwrite confirmation shows the file name correctly**, and the
  **File Comparison window no longer loses its title** in Czech, French,
  Hungarian and Slovak (it was blank whenever a compared file had an accented
  name).

- **Byte counts no longer show a stray "Â" before every digit group** in
  languages whose word for "bytes" carries accents (Czech "bajtů", Hungarian
  "bájt"). The Drive Information dialog (Ctrl+F1) showed
  `967Â 709Â 523Â 968 bajtů` instead of `967 709 523 968 bajtů`; the same
  defect affected the directory-size and archive-size results dialogs and the
  "not enough space" message. Cause: the number carries the locale's
  no-break-space digit-group separator in UTF-8 while the localized word was
  composed in the legacy codepage, and the mixed text was then drawn through
  the legacy path. The internal viewer's file-offset tooltip had the same
  separator garble in every language with a non-ASCII separator and is fixed
  too. English and other languages whose formatting is pure ASCII are
  byte-for-byte unchanged, as is everything plugins display (several plugin
  dialogs have their own, pre-existing separator garble on such locales —
  those are recorded and will be fixed separately).

- **Files whose names contain a broken (unpaired-surrogate) character can now
  be deleted, copied, moved, renamed, viewed and modified.** Windows permits
  file names that are not valid Unicode text — they typically arrive from
  other tools or extracted archives, and the panel shows the unreadable
  character as a replacement glyph (Windows Explorer draws a box). Every
  operation on such a file failed with "file not found": the name lost its
  broken character the moment the folder was read, so all later operations
  asked Windows for a name that does not exist on disk. Names now keep their
  exact on-disk identity end to end — a copy or move reproduces the name
  character for character, two files differing only in the unreadable
  character stay distinct, "copy name/path" places the true name on the
  clipboard, and such names survive in the saved configuration (for example
  as a panel path) instead of being corrupted on exit. The panel and dialogs
  now render the unreadable character the same way Explorer does.

## [0.1.4] — 2026-08-19

**Build 188.** Bug-fix release: thumbnails in large photo folders start
appearing immediately and honor EXIF rotation; DEL deletes to the Recycle Bin
in folders with non-ASCII characters in the path; clipboard copies (Make File
List, copy name/path and every related text-copy command) keep accented
characters intact; TortoiseGit/TortoiseSVN status badges are back at display
scaling other than 100%. Full Debug and Release builds and the unit test
suite (1152/0) pass.

### Fixed

- **Thumbnails view (Alt+5) starts showing previews immediately, even in huge
  photo folders.** Two causes were fixed. The panel used to query sync/status
  badges for every file in the folder before attempting the first thumbnail,
  so in a folder with thousands of photos previews arrived only after minutes;
  that whole-folder pass now runs after the thumbnails of the visible screen.
  And every preview was produced by decoding the entire photo at full
  resolution (typically around a second per photo); the generator now uses the
  photo's embedded preview when present, or decodes at reduced resolution, and
  a background pass upgrades any lower-quality previews afterwards. Scrolling
  or jumping anywhere in the folder immediately redirects generation to the
  files on screen, and changing folders no longer waits for a running decode.
- **Photos taken in portrait orientation show correctly rotated thumbnails.**
  The panel ignored the EXIF orientation ever since the built-in Windows
  imaging engine replaced the proprietary one, so rotated photos appeared
  lying on their side in Thumbnails view.
- **Make File List (Ctrl+M) no longer garbles accented names.** The generated
  list reached the clipboard through a legacy code-page conversion, so Czech
  (and any non-ASCII) file names pasted as mojibake. The clipboard now carries
  true Unicode; applications that can only take legacy text get the best
  representation the system code page allows. The same wrong conversion sat
  behind every other text-copy command — Ctrl+C copy name/path, Copy UNC path,
  copies from the Find window, the directory/status line, message boxes
  (Ctrl+C) and the internal viewer's Copy on UTF-8 files — all fixed the same
  way. ASCII-only copies are byte-identical to before.
- **Make File List works with a non-ASCII list file name and %TEMP%.** Saving
  the list to a file like `seznam-příloh.txt` created a garbled file name on
  disk, and a Windows profile whose TEMP path contains accented characters made
  Ctrl+M fail outright with "error creating temporary file".
- **Make File List `:N`/`:max` columns align for accented names.** Width
  modifiers counted bytes, not characters, so accented names misaligned the
  columns — and a numeric width could even cut a name in the middle of a
  character. Widths now count displayed characters and cuts land on character
  boundaries. The viewer destination also renders the list correctly even when
  the first ten thousand bytes are plain ASCII.
- **Hint tooltips show correct diacritics in localized UIs.** The line-syntax
  help in Make File List — and every other hint of this kind (file-mask hints,
  hot-path hints, plugin-supplied hints) — was drawn through a font-charset
  dependent legacy path and rendered Czech text as mojibake. The tooltip text
  is now converted explicitly and always drawn wide.
- **Dialog labels are no longer clipped in translated UIs.** The "File:" radio
  label in Make File List was cut short in every non-English language
  ("Soubor:" showed as "Sou…"), and the same sizing defect hid parts of other
  labels (German "Interner Dateibetrachter" among them). The automatic layout
  widener now accounts for radio/checkbox glyphs and no longer lets a
  drop-down box block the space scan, and the affected dialog got more room in
  the master template; all shipped languages were re-laid-out, translations
  untouched.
- **DEL no longer permanently deletes in folders with non-ASCII characters in the
  path.** In any folder whose path contains characters outside the system code page
  (Czech diacritics above all — OneDrive trees with localized folder names were the
  common victim), DEL showed the direct-delete confirmation and deleted permanently,
  exactly like SHIFT+DEL, instead of moving files to the Recycle Bin as configured.
  The drive-type check feeding the recycle decision still read the UTF-8 panel path
  (0.1.1) through the legacy code page, classified the folder as invalid, and
  silently disabled the Recycle Bin. The decision is also fail-safe now: when the
  location cannot be classified, deletion attempts the Recycle Bin route instead of
  silently escalating to a permanent delete. Locations that genuinely have no
  Recycle Bin (network, removable, optical) keep today's direct delete with
  confirmation.
- **OneDrive folders can be deleted on the direct route.** Cloud-synced folders are
  reparse points, and the permanent-delete path treated every reparse directory as a
  junction/symlink, then refused the unfamiliar cloud tag with a confusing "error
  deleting directory link". Genuine junctions and symlinks keep the protective
  "remove the link, not the target" behavior.
- **The "Recycle Bin only for specified files" mode handles non-ASCII names.** The
  per-file recycle route (masks mode, and SHIFT-inverted deletes in the "delete
  directly" mode) still used the ANSI shell operation on UTF-8 names; it now uses
  the wide API like the main route (same fix class as 0.1.1's Recycle Bin repair).
  Junction and symlink targets with non-ASCII names are also resolved correctly now
  (shared machinery).
- **Third-party icon overlay badges (e.g. TortoiseGit/TortoiseSVN) are back.**
  Overlay handlers that supply their badge as an `.ico` file — the Tortoise
  family above all — were silently dropped on any display scaling other than
  100%, so their badges never appeared in the panels. The cause was the icon
  extraction helper introduced when Salamander was open-sourced in 2023: it
  lost the small icon of `.ico`-file sources at DPI-scaled sizes, and the
  overlay loader then rejected the whole handler. Handlers whose badge lives in
  a DLL (OneDrive, Google Drive) were unaffected, which is why only the cloud
  badges appeared to work. The same fix also repairs panel file icons taken
  from `.ico` files and the shortcut-arrow overlay at scaled DPI. Note the
  platform limits that remain: Windows caps concurrently usable overlay
  handlers, and on machines crowded with cloud providers the Tortoise
  components themselves refuse their rarer states (Locked, Ignored, ReadOnly,
  Unversioned) system-wide — File Explorer shows those nowhere either.
- **Overlay badges now refresh on paths with non-ASCII characters.** The
  change-notification path from Windows was still read through the legacy
  code page, so it never matched the UTF-8 panel path introduced in 0.1.1 and
  asynchronous providers (Tortoise status cache) were never re-asked; badge
  changes (modify, revert, commit) now show up automatically in folders like
  `D:\Zkouška` just as they do in ASCII paths.
- **Profiles migrated from Altap Salamander no longer start with icon overlays
  silently disabled.** Missing overlay settings now mean the factory default
  (overlays enabled); an explicitly stored "disabled" choice is still
  respected.
- **The "sync in progress" badge (0.1.3) survives a full overlay table.** The
  synthetic cloud-sync-pending entry now reserves its slot before third-party
  handlers are loaded; previously it silently disabled itself on machines with
  15 or more loadable handlers — which the TortoiseGit fix above would have
  made the common case.

## [0.1.3] — 2026-08-18

**Build 187.** Feature release: a standalone utility migrates settings from an
existing Altap Salamander installation, and cloud sync-status badges now
display as in Windows Explorer — in folders with non-ASCII names and for
items whose sync is still in progress. Shipped after an independent
multi-perspective stabilization review of every change since 0.1.2 (see
`specs/060-prerelease-stabilization/review-report.md`), with the full Debug
and Release builds, the unit tests (1145/0) and the migration utility's test
harness (98/0) all passing.

### Added

- **Settings migration from Altap Salamander.** A standalone one-time utility,
  `utils/migrate-altap-settings.cmd` in the source repository (a single
  downloadable file, not part of the installer), copies selected settings from
  an existing Altap/Servant Salamander configuration into Tandem Commander:
  directory hot paths, FTP bookmarks including stored passwords, user menu,
  viewer/editor associations, colors, confirmations, view templates and the
  configurations of shipped plugins. It backs up the current Tandem Commander
  settings first and generates a double-click restore script; the Altap
  Salamander configuration is read-only to the tool and never modified.
  Archiver settings and window/session state are deliberately not carried
  over; the closing summary names everything skipped and why. See
  `utils/README.md`.

### Fixed

- **Settings migration: the restore script now works for backup paths with
  non-ASCII characters.** `utils/migrate-altap-settings.cmd`'s generated
  "undo" script wrote itself in a fixed encoding that mangled non-ASCII
  characters in the embedded backup file path (e.g. a user profile name with
  diacritics) — the restore then deleted the current Tandem Commander
  settings and failed to find the backup to bring them back, losing both the
  new and the old configuration. The restore script now verifies the backup
  file exists before deleting anything, and is written in a way that reads
  correctly regardless of the launching command prompt's codepage. The
  wizard's backup screen also now notes that the backup file carries any FTP
  passwords already saved in Tandem Commander, and should be kept private
  and deleted once no longer needed.
- **A rare freeze on window activation over an unresponsive network share is
  closed.** The sync-status badge check added for cloud-synced folders could,
  in the narrow case of a hung/unresponsive network path, block the whole
  window from responding until the underlying network call gave up. Found
  and fixed during a stability review, not from a user report.

- **The sync-in-progress badge (blue arrows) now displays as in Explorer.**
  Items that Windows Explorer marks as "sync pending" — most visibly folders
  whose contents are still uploading or downloading in OneDrive — showed no
  status badge at all, a gap present even before the Open Salamander fork:
  the sync provider reports this state only through the Windows per-item
  state property, a channel the panels never consulted, not through the icon
  overlay handlers the panels read. Panels now fall back to that property
  (exactly the source Explorer documents for its state icon) for items no
  overlay handler claims inside a cloud-synced folder, and show a
  sync-pending badge that clears when the provider finishes. The badge obeys
  the existing icon-overlay configuration (it can be disabled under the name
  `TandemCloudSyncPending`); behavior everywhere else, including Google
  Drive letter drives, is unchanged.

- **Folders with non-ASCII names misbehaved three ways** — most visibly on
  cloud drives such as Google Drive's `G:\Můj disk`, where the folder name is
  not the user's choice: cloud sync-status badges (synced / online-only /
  syncing / error) never appeared even though Windows Explorer showed them;
  files like Word documents or PDFs fell back to a generic blank icon; and
  the window flashed a busy cursor on every activation without any visible
  result, because automatic change monitoring was silently broken and the
  panel re-listed the folder on each return to the application (changes made
  by other programs also stopped appearing automatically in such folders).
  All three were one regression from the Unicode/long-path rework: three
  places still interpreted the now-UTF-8 panel path in the legacy 8-bit
  encoding, so any path with characters like "ů" was garbled before reaching
  Windows. ASCII-only paths — including typical OneDrive folders — were never
  affected, which made the defect look Google Drive-specific.

## [0.1.2] — 2026-08-07

**Build 186.** Maintenance release: the SFTP plugin's dialogs and connection
handling are reworked for reliability, plugin names render correctly in every
language, and all machine-translated UI text was re-done with context. Shipped
after an independent multi-perspective stability and security review of every
change since 0.1.1 (see `specs/056-prerelease-review/review-report.md`), with
the full build, the SFTP behavioural harness, the unit tests and the
translation checks all passing.

### Changed

- **Better wording across all 8 non-English languages.** Every UI string that
  had been machine-translated word-by-word (without knowing where in the
  program it appears) was re-translated with its context: which dialog or menu
  it lives in, what kind of control it labels, what its neighbours say, and
  what the module does. This fixes the class of errors where a correct word
  for the wrong meaning was chosen — e.g. Czech "Host:" rendered as a
  talk-show presenter instead of a server address. About 3,300 strings across
  the file manager and 18 plugins were refreshed; human-made translations were
  not touched. The SFTP plugin received the same treatment earlier.

### Fixed

- **SFTP: the plugin's settings could not be opened at all.** Pressing
  Configure in Plugins Manager left the application unresponsive, with nothing
  on screen to close — it had to be killed, and no SFTP setting could be
  changed by any means. The settings window existed but had no title bar or
  frame and was positioned outside the window it belonged to, so it was clipped
  away entirely. It is now an ordinary window with a title and OK/Cancel, like
  every other plugin's settings.
- **SFTP: connecting to a host whose first address is unreachable now works.**
  When a host name offered several addresses and the first silently dropped
  traffic, the whole connect time was spent waiting on it and the remaining
  addresses were never tried — typically `localhost` on a machine whose IPv6
  loopback is filtered, which failed after the full timeout while `127.0.0.1`
  connected instantly. Addresses are now attempted with a slight overlap and
  the first to answer wins, so such a host connects in about a second. A host
  that really is unreachable still fails within the configured timeout, never a
  multiple of it.

- **SFTP: text was cut off in the plugin's dialogs in every non-English
  language.** Controls were sized for English, so longer translations were
  truncated mid-word — in Czech the key-file label read "Soubor s" and the
  passphrase label "Heslo ke". It was not just the connect dialog: 26 controls
  across six dialogs were too narrow, worst a settings checkbox with room for
  about 60% of its text. The dialogs are now sized for the longest translation
  that ships. **No wording changed** — the translations were always correct,
  only their display was not.
- **SFTP: the password prompt could not fit its own message.** The text asking
  for a passphrase again after a wrong one, with the key file's path in it,
  needed more room than the two lines it had.
- **SFTP: two controls in the plugin's settings overlapped each other** — the
  "show octal mode" option sat on top of the permissions-column choices. It is
  now its own row.

- **Plugins Manager showed garbled plugin names in non-English UI.** With the
  UI in Czech, names of plugins that were not currently loaded rendered as
  mojibake ("HromadnĂ© pĹ™ejmenovĂˇnĂ­" instead of "Hromadné přejmenování");
  loading a plugin "healed" its row until the next start. The cause: the name
  cached in the configuration and the name obtained from a loaded plugin
  carried two different text encodings, and the list drew the raw bytes.
  Plugin metadata now has one defined encoding everywhere — the same fix
  covers every message composed with a plugin name (add/remove/test plugin
  prompts, hotkey-conflict warnings, packer/unpacker errors, the
  "show in bar" label). Existing configurations display correctly as they
  are; nothing is migrated or rewritten.
- **The display-encoding guard can no longer be skipped silently.** The build
  used to print "Encoding guard: SKIPPED" when Python was missing — the exact
  hole this defect shipped through. A missing Python now fails the build, and
  the guard knows plugin metadata by contract, so this class of defect fails
  the build instead of reaching users.

### Changed

- **SFTP: the connect dialog is sized for the language in use.** Its labels
  used to be given room for the longest translation of every shipped language
  at once, which left a wide empty band between the labels and the input fields
  in most languages. The dialog now measures the labels it is actually showing
  and sits them next to their fields; the fields keep their width and the
  window itself is narrower or wider depending on the language.
- **SFTP: Quick Connect no longer remembers anything, and can no longer store a
  password.** It exists for one-off connections, so every field starts empty
  each time you open the dialog and nothing about it is written to your
  settings. The "save password" and "save passphrase" options are unavailable
  while Quick Connect is selected, as is "Save" — those belong to bookmarks. A
  Quick Connect password saved by an earlier version is **deleted** the first
  time this version loads the plugin. Bookmarks are unaffected: they keep their
  values and their saved passwords exactly as before.
- **SFTP: a bookmark can now be created and saved empty.** Previously a server
  address was demanded the moment you created one, so you could not name an
  entry and fill in the details later. The address and port are now required
  only when you actually connect, with the same message as before.
- **The ZIP plugin is named "ZIP" in every language.** Machine translation had
  turned the name into the postal code: "PSČ" (Czech, Slovak), "Code postal"
  (French), "Código postal" (Spanish), "邮编" (Simplified Chinese), and
  Germany had "ZIP-Archiv". The name is now pinned as untranslatable, so a
  future re-translation cannot undo it.

## [0.1.1] — 2026-08-05

**Build 185.** Bug-fix release: private-key authentication in the SFTP plugin,
plugin stability, and contextual UI translations.

### Fixed

- **SFTP: connecting with a private key froze the whole application.** With a
  key in the OpenSSH format — what `ssh-keygen` has produced by default since
  OpenSSH 7.8 — the application became unresponsive and had to be killed. Three
  defects compounded: the bundled libssh2 could not stop scanning for a PEM
  header that was never there (its line reader could not report the end of the
  buffer), the Windows CNG key loader only understood classic RSA/DSA PEM while
  the plugin's format check accepted OpenSSH keys anyway, and the whole connect
  sequence ran on the user-interface thread, so the resulting spin took the
  application down with it.
- **SFTP: OpenSSH-format RSA and ECDSA keys now work**, both for authentication
  and for signing, and so do classic PEM keys protected by a passphrase — the
  passphrase used to be discarded before it reached the decryption step, so even
  a correct one failed.
- **SFTP: a key the application cannot use is now refused up front** with the
  reason and the remedy, instead of failing later with a low-level error:
  PKCS#8 keys, PuTTY `.ppk` files, and ed25519 keys (unsupported by the Windows
  CNG backend this build uses).
- **SFTP: a wrong or missing passphrase now re-prompts** instead of ending the
  attempt, and a key the *server* rejects now offers password authentication
  when the server permits it.
- **SFTP: authentication failures are reported accurately.** Failures were
  classified by matching words in the underlying library's message, which never
  matched its actual wording, so a key that could not be read was reported as
  "server rejected the key".
- **SFTP: a lost connection is noticed.** After a network drop or a server
  restart the session still looked alive, so every following operation failed
  with a raw error and the only way out was to close the panel. The session is
  now marked dead and the next operation reconnects.
- **SFTP: no operation can hang the application any more.** Connecting runs on
  a worker thread with a wait window that cancels within about a second; every
  network wait is bounded (the session timeout was silently not enforced
  before); viewing a remote file with F3 can be aborted; keepalive and
  disconnect no longer stall on a server that went silent; the connect timeout
  is now a budget for all of a host's addresses instead of per address.
- **SFTP: a memory leak on every connection.** The key exchange leaked a small
  block per session, which the Debug build reported as "Detected memory leaks!"
  on exit. This one predates the release and affected password logins too.
- **Translations: UI labels are translated for the place they appear in.**
  Short labels were machine-translated from the word alone, so the Czech SFTP
  connect dialog labelled the server address field "Moderátor" (a talk-show
  host), the key file field "Klíčový" (a dangling adjective) and the New
  bookmark button "Novinka" (a news item), and both the password and the
  passphrase field read "Heslo:". The translation pipeline now sends the
  engine a description of each string's location and role, hand-curated texts
  override it where wording still needs a human, and duplicate keyboard
  accelerators within a dialog are resolved automatically (Windows cycles
  between controls that share one instead of activating either). **Scope**: the
  SFTP plugin's texts were re-translated this way in all eight shipped
  languages; the other modules keep the translations they had and will improve
  when they are next re-translated.

### Changed

- The SFTP plugin's test harness exercises the code path the product actually
  uses, runs its scenarios under a watchdog that fails on a hang, and fails on
  a memory leak. The defect above escaped precisely because the harness tested
  a different, safe code path.

## [0.1.0] — 2026-08-05

**Build 184.** First public release: Tandem Commander's own identity, a
reproducible build, Unicode and long-path support throughout, and two new
plugins.

### Added

- **Own product identity.** Binary `tandemcommander.exe`, its own registry root
  (`HKCU\Software\Tandem Commander\0.1`), inter-process and shell-extension
  names, website and installer. Configuration is never read from or written to
  an Open Salamander installation, so the two can coexist. Icons and About/
  splash artwork are generated from hand-swappable sources in `tools/brand/`.
- **SFTP plugin** — connect to SSH servers, browse, transfer, rename, delete,
  change permissions and ownership, create symbolic links, bookmarks with
  optionally stored credentials, host-key verification on first connect,
  per-session logs. Built on a bundled libssh2 using Windows CNG for
  cryptography, so no OpenSSL is required.
- **Markdown viewer plugin (mdview)** — renders Markdown files in the viewer.
- **Visual themes, including a dark mode** across the application, its
  dialogs, toolbars and file panels, extended to plugin dialogs through six new
  plugin-interface methods (interface version 106).
- **Reproducible one-command build.** `build.cmd` drives the whole build from
  the repository root; which plugins ship is a committed policy
  (`plugins.cfg`, 18 of 28 enabled), and so is which languages ship
  (`translations/languages.cfg`).
- **Translations built from committed source.** Eight languages ship (English,
  Czech, German, French, Dutch, Hungarian, Romanian, Slovak, Spanish); the
  translation text lives in the repository and language modules are produced by
  the build. Simplified Chinese, Russian and Ukrainian are held back pending a
  menu rendering defect; their translation source is retained.
- **On-demand code signing** for release builds and the installer
  (`build.cmd full release sign setup`).

### Changed

- **UTF-8 file names and long paths throughout.** File names are handled as
  UTF-8 and paths beyond `MAX_PATH` work across browsing, file operations, the
  viewer, Find, rename, archives and the information line. This was an ABI
  break for plugins (interface version 104), so third-party plugins built for
  older versions are refused at load; a migration guide is in
  `doc/plugin-vnext-migration.md`.
- **Copyright attribution.** Work up to 2026 stays credited to the Open
  Salamander Authors; 2026 onward to Pavel Stupka. The SFTP and mdview plugins
  are solely his.
- **Eight obsolete plugins removed** (pak, unarj, unlha, unfat, wmobile,
  ieviewer, splitcbn, winscp); the PictView plugin now uses the Windows
  imaging engine and no longer needs an external converter DLL.

### Known limitations

- The HTML help is not yet rebranded.
- Two plugins have unresolved external dependencies: unrar needs `unrar.dll`,
  the FTP plugin needs OpenSSL.
