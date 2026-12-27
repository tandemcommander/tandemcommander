# Privacy Statement

## Summary

Tandem Commander is a file manager that runs entirely on your computer. It has
no user accounts, no telemetry, no analytics and no advertising, and it sends
nothing to the project or to its author. With one exception it uses the
network only as a result of something you do — for example connecting to an
FTP or SFTP server, loading the images of a Markdown document, or clicking a
web link. The exception is the check for a new version: unless you turn it
off, the program asks GitHub about once a day, when it starts, which version
of Tandem Commander is the latest, and when there is a newer one it downloads
that version's installer from GitHub, so that you can install it with one click,
or installs it right away if you choose so (see *Checking for a new version*). If you turn
it on, the Git Client also fetches from your repositories' remotes in the background (off by
default, see *Git Client*). What it
stores — settings, history and, if you choose, saved passwords — stays in
your Windows user profile; the portable edition keeps it in its own folder
instead and downloads no update (see *Portable edition*).

This statement covers the program, its installer and its portable ZIP as
distributed by the Tandem Commander project, including the plugins that come
with it. It does not cover the website tandemcommander.org, the GitHub
repository, the Windows Package Manager catalogue, or plugins obtained from
anywhere else.

The locations below can be opened by typing them into the address bar of
Windows File Explorer (for example `%LOCALAPPDATA%\Tandem Commander`); the
registry key can be opened with the Registry Editor (`regedit`).

## What the program stores on your computer

### Settings and history

Settings are stored in the Windows registry under
`HKEY_CURRENT_USER\Software\Tandem Commander`. They include the window layout,
the folders open in the panels and in their tabs (which can be locations
inside archives or on FTP and SFTP servers, including the server name and your
user name there), your hot paths and user menu, the programs you configured as
viewers, editors and archivers, and the settings of each plugin. They are
saved when you close the program (*Save configuration on exit*, on by default)
or when you save the configuration yourself. They are kept in the subkey
`Settings`. Versions 0.1.0 to 0.1.10 kept them in the subkey `0.1`; at its
first start a newer version copies that subkey to `Settings` on this computer
(nothing is sent anywhere) and leaves `0.1` unchanged as a backup, which it
never writes again — you may delete it once you no longer need to go back to
0.1.x. After the copy the program records in the key
`HKEY_CURRENT_USER\Software\Tandem Commander` the value `Moved To Settings`, so
that settings you delete or reset later are not filled again from `0.1`.

Recently used values are kept as history in the same place — for example file
masks and text you searched for, copy and move targets, folders you changed
to, commands typed on the command line, and in plugins recently compared
files, recently viewed pictures and FTP server addresses. History is saved by
default. You can control it under **Options → Configuration → History**:
*Save history*, *Save List of Working Directories* (off by default), the two
*Command line history* options, and *Clear History*, which removes the saved
entries the next time the configuration is saved.

Some recently used values are kept even when history is turned off and are
not removed by *Clear History* — for example the last text you searched for in
the built-in viewer or the Code Viewer and the last locations used by the Registry Editor and
PictView plugins. Deleting the registry key (see *Removing your data*) removes
them. The last folder you used on each drive is also kept when history is
off, but *Clear History* removes it.

The Tree view of a panel (Alt+1) keeps, for each panel and each tab, the
folders you expanded and the row that had the focus, for the last 10 folders
the tree was rooted at (their paths and the names of the expanded folders
below them). They are saved in the same place only with *Save history* and
*Remember expanded folders* (**Options → Configuration → Tree View**) on, and
*Clear History* removes them (the folders expanded on the screen at that moment
are remembered again as you keep working). The folder the tree is rooted at is the panel's
folder, stored as before; the settings of the Tree View page (indentation,
guides, the expansion limit, exclusion masks) are stored with the other
settings.

If you use **Options → Export Configuration**, everything above — including
saved passwords in their stored form, see below — is written to a file at the
location you choose.

**Importing settings from Altap Salamander or Open Salamander.** Only when
you start **Options → Import Settings from Salamander** (or answer *Import
now* to the offer the program shows once, at the first start of a new
configuration) the program reads the settings an older Altap Salamander (2.5
to 4.0) or Open Salamander 5.0 left under `HKEY_CURRENT_USER\Software\Altap`
or `HKEY_CURRENT_USER\Software\Open Salamander` — read-only: it never changes
or deletes them. To find them it also looks, read-only, at the older
`HKEY_CURRENT_USER\Software\Salamander` key. That first start checks only
*whether* such settings exist, which version wrote them and whether their last
save finished; it reads nothing else. What you choose to import is copied into
Tandem Commander's own settings described above. Before the first change the
import saves your settings as they are at that moment and then writes a
complete copy of them — including saved passwords in their stored form — to
a file in
`%APPDATA%\Tandem Commander\Settings backups` (`before-import-<date>.reg`);
the import tells you where it is and how to restore it. Nothing is sent
anywhere.

Windows keeps your hot paths in the program's taskbar jump list. Using
**Commands → Open Folder → Active Folder** (Shift+F3) in a Registry Editor
plugin panel sets the key at which the Windows Registry Editor opens.

To show the folders of OneDrive, Dropbox and Google Drive, the program reads
the settings those programs keep on your computer. Nothing is sent anywhere.

To show the names you (or your administrator) gave mapped network drives in
File Explorer, the program reads them where Explorer keeps them in your part
of the registry, and asks Windows — without contacting the server — whether
each network drive is connected. It stores and sends nothing of this.

### New version check

For the check for a new version (see *Checking for a new version*) the
program keeps, in the same registry key under `Settings\Update Check`: whether the
check at start-up is on, when it last tried and whether the server answered,
when it last succeeded, the number and release date of the latest version it
learned of, a version you chose to skip, what the program does with a new
version (*Update Level*), and, while an update waits to be installed, its
version number, the SHA-256 checksum of its installer, whether you or the
setting asked for it, how many times the installer was started and up to
which of those starts the planned installation still counts as confirmed (by
you or by the setting) (the *Install* values), and a version whose downloaded installer was refused because
it was not the project's (*Download Refused*), so that it is not downloaded
again. These values are written when
they change, not with the rest of the settings, and *Clear History* does not
remove them. Nothing from the server's answer is stored except that version
number and date and, while an update waits to be installed, the checksum of
its installer. An exported configuration contains these values too.
Importing a configuration, or removing a damaged one, replaces or removes
them; if the option is not part of what is imported, the check at start-up is
on again.

### Downloaded updates

The installer of a new version that the program downloaded is kept in
`%LOCALAPPDATA%\Tandem Commander\Updates` (named
`tandemcommander-<version>-x64-setup.exe`; while it is being downloaded, with
`.part` added), together with the installer's own log of the last
installation (`setup-<version>.log`, the list of files it installed). A
download that did not complete, and an installer of a version that is not
newer than the one you run, are deleted at the next start; an installer that
fails the checks described in *Checking for a new version* is deleted at once;
choosing *Skip This Version* deletes it too.

### Saved connections

FTP and SFTP bookmarks store the server address, port, user name, starting
folder and similar connection details. SFTP bookmarks also store the location
of your private key file — never the key itself — and SFTP remembers the key
fingerprints of servers you chose to trust. The FTP plugin keeps the e-mail
address it sends when you log in anonymously (by default the placeholder
`anonymous@example.com`, an address at a domain reserved for examples) as
plain text. Connection logs are kept in memory only
and disappear when the program closes, unless you save or copy a log
yourself.

### Git Client

The Git Client plugin keeps its options, the list of recently opened repositories (their path,
an identifier of the folder, when you last used them, the trust decision you made for each and
its per-repository settings such as the pull mode, the protected branches and which groups of
the sidebar - sections, branch folders and remotes, by name - you left collapsed) and the
repository tabs to reopen (their folders in the order of the tab strip and which of them was
active) with the other settings in the registry. The list and the tabs follow
*Save history* and are removed by *Clear History*.

In `%LOCALAPPDATA%\Tandem Commander\Git Client\repos` it keeps, in one folder per repository
(named by an identifier, not by the path): the commit message you have not committed yet
(`draft.txt`, deleted after the commit), the last 20 commit messages you used (`messages.txt`,
only with *Save history* on, deleted by *Clear History*) and a journal of the last 500
operations it ran there (`journal.log`: the operation, when, the commits, branches and file
counts it changed and, for a commit, the first line of its message), which *Undo* uses.

The Git Client keeps a password only when you ask for it: *Remember it in the Git Client's
store* in its sign-in question, an entry you add or edit on its **Options → Passwords** page, or
*Enter Password* in its **Sign In** dialog when Git uses no credential helper for that server or
*Use the Git Client's own store* is chosen; with
*Use the Git Client's own store* chosen on the Passwords page, also the passwords Git confirms
after a successful sign-in. It keeps them in
`%LOCALAPPDATA%\Tandem Commander\Git Client\credentials.dat`: for each, the server's protocol
and host (and the path, when Git sends one), the user name, the password or token, when it was
stored and last used, and whether the server refused it. The file is encrypted with Windows data
protection (DPAPI) for your Windows account: other Windows users and other accounts cannot read
it, not even a copy of the file, but programs that run under your own account can, as with
Windows Credential Manager (an account with a roaming domain profile can read a copy on its other
computers too). While it changes the file, the plugin keeps a lock file next to it
(`credentials.dat.lock`, removed when it is done) and writes the new content to a file named
`credentials.dat.new-` and a random number, readable only by your account, which then replaces
the store. When a write was interrupted before that, the newest such copy your account can read
that is not older than the store (or any, when the store file is missing) becomes the store at the
next use, so a later *Delete* also removes what it held; a copy older than the store that your
account can read is removed at the next change, and no other copy is ever deleted. When another
program holds the old store at that moment, Windows may leave it beside the new one as
`credentials.dat~RF` and a number `.TMP`; the next change removes such a file when it is not newer
than the store it replaced. A password the server
refused is marked, not deleted. A store file the plugin
cannot read is kept as it is; *Start a New Store* renames it (its name then ends
`.unreadable-` and the date and time) and never deletes it. The plugin keeps no password for a
server reached over unencrypted `http` (other than this computer). Entries are removed with
*Delete* or *Delete All* on the Passwords page or *Remove Password* in the Sign In dialog. On a
drive without file permissions (FAT, exFAT) the file is not limited to your account, but it stays
encrypted for it; in the portable edition the folder should be writable only by you, because
whoever can change it can also replace the program itself.

To ask you for a user name, a password, an SSH key's passphrase or whether to trust an SSH
server's key, the plugin gives the Git processes it starts its own small program
(`tcgitaskpass.exe`, next to the plugin) as their askpass program and as one more credential
helper - through those processes' environment (`GIT_ASKPASS`, `SSH_ASKPASS`,
`TC_GITCLIENT_ASKPASS`) and command-line options; your Git configuration is not changed, and an
askpass program of your own keeps priority. Git's own protections against a server address or a
prompt that would mislead a credential helper (`credential.protectProtocol`,
`credential.sanitizePrompt`) are kept on for those commands. In a repository you opened safely,
the credential helpers are switched off, no askpass program of your own is run, and the plugin
neither asks for nor gives a password; a
repository's own `credential.*` settings (other than the helper, the user name and
`useHttpPath`) are among the settings that make the plugin open it safely. That program reaches the plugin over a local named
pipe that only your Windows account can open - and none of its programs that run with lower rights
(a lower integrity level, as in a sandbox) - and that refuses connections from other computers,
with a new random key for each Git command; nothing of it goes over the network. A password you
type there is held in memory only while Git needs it, and the plugin overwrites the copies it
makes of a password before it frees them. With *Use Git's own setup* (the default),
Git also offers a password that worked to the credential helpers of your Git configuration
(for example Git Credential Manager or Windows Credential Manager), which may keep it, as when
you run Git yourself. If you trust an SSH server's key, SSH adds it to its own `known_hosts` file
in your profile, as when you answer it in a terminal. To show whether a password is kept for a
remote, the **Sign In** dialog asks Git (`git credential fill`, which never asks you there) - only
when every credential helper Git uses for that server is one that answers from this computer
(Windows Credential Manager, `store`, `cache`) - and keeps only the user name of the answer.

Inside each repository, before an operation that throws away uncommitted changes (Discard,
Reset Hard, Skip, Abort and similar), it keeps a safety snapshot of those files as Git
references under `refs/tandem/safety/` (in the repository's own `.git` folder; Git never pushes
them unless you push them by name). Snapshots older than the days set in the options are
deleted, except the last ones the options keep.

Some commands write where you ask them to: *Identity* writes `user.name` and `user.email` into
the repository's Git configuration or, when you choose *for all repositories*, into your global
Git configuration (`.gitconfig` in your profile); *Trust this folder* adds a `safe.directory`
line to your global Git configuration; in the **Sign In** dialog, *Enter Password* and *Remove
Password* pass the password to Git (`git credential approve` / `reject`, with the remote's address;
Git passes its path on to the helpers when `credential.useHttpPath` applies to it), which stores or
removes it with the credential helpers of your Git configuration (for example Windows Credential
Manager, or a plain-text file for the `store` helper) - or, when Git uses no credential helper
for that server or *Use the Git Client's own store* is chosen, store or remove it in the Git
Client's store (see above) - and *Use Git Credential Manager* writes
`credential.helper = manager` into your global Git configuration (the file `GIT_CONFIG_GLOBAL`
names, when set) or the repository's, as you choose, after a confirmation that names the file it
writes, the lines it removes (from that level's own files, never from an included file or a
server's own section) and the helpers Git still asks before it (those of included files and of a
server's own section too); *Ignore* adds a line to `.gitignore` or
`.git\info\exclude`; *Git LFS: Install* runs `git lfs install`, which writes Git LFS's filter
settings into the configuration you choose. To view or compare a version of a file, the plugin
writes a temporary copy into `%TEMP%\TandemGitClient`.

### Crash reports

If the program crashes, it writes a text report to
`%LOCALAPPDATA%\Tandem Commander` and tells you where it is. **The program
never sends reports anywhere.** A report can contain the names of folders and
files that were open in the panels, the full command line the program was
started with, the names and locations of loaded program files, details about
Windows and your hardware, small excerpts of the program's memory (which can
include fragments of text it was handling), and for each drive its name,
serial number, size, free space and — for network or substituted drives — the
server, share or folder behind it. Your Windows user name usually appears as
part of folder paths. Please read a report before attaching it to a public
issue. The program never deletes crash reports; you can delete them at any
time.

### Viewer engine data

The Markdown Viewer and the Code Viewer display documents with Microsoft Edge
WebView2. WebView2 keeps its working data — caches, which can include
documents and images you viewed, and similar internal databases — in
`%LOCALAPPDATA%\Tandem Commander\WebView2`. Your file names are not part of
the addresses the viewers use internally. The program does not clear this
folder.

### Desktop wallpaper

PictView's **File → Set as Wallpaper → Center**, **Tile** and **Stretch** save
the picture you are viewing as
`%LOCALAPPDATA%\Tandem Commander\PictView_Wallpaper.bmp` and tell Windows to
use that file as your desktop background (Windows records it in its own
settings); for the chosen layout PictView sets the values `WallpaperStyle`
and `TileWallpaper` in `HKEY_CURRENT_USER\Control Panel\Desktop`. The
background you had before is remembered there too (the values
`PrevWallpaper`, `PrevWallpaperStyle` and `PrevTileWallpaper`; *Set as
Wallpaper* and **None** never remember a PictView picture there):
**Restore Previous** switches to the remembered background and remembers the
one it replaced, so using it again switches back (it does nothing when no
background is remembered); **None** removes the background. The file is replaced each time
you set a new picture; it is not deleted by the program.

### Temporary files

When you open a file from an archive or from an FTP or SFTP server, or run
some operations, working copies are placed in your temporary folder
(`%TEMP%`). They are removed when they are no longer needed or when the
program closes. If the program crashes, leftovers can remain; for its working
folders, the program offers to delete them the next time it starts.

**Files → Email** writes an unsent message with copies of the selected files
into the folder `TandemCommanderMail` in your temporary folder (32 letters and
digits and `.eml`) and opens it in your default mail app, unless that app takes
the files directly (through Simple MAPI). The program deletes such a file once
it is an hour old: while it runs, when it starts and when it closes. If you do
not start the program again, the file remains. What the mail app keeps of the
message is up to that app.

PictView's *Save As* first writes the image into a temporary file in the
folder you save to (named `pv`, four characters and `.tmp`), which takes the
chosen name only when it is complete; the wallpaper picture is written the
same way in `%LOCALAPPDATA%\Tandem Commander`. If the program crashes during the save,
that file can remain there.

The SFTP client replaces an existing file the same way: a download over a
file you have goes first into a temporary file next to it (named `tcp`, four
characters and `.tmp`), and an upload over a file on the server goes
into a temporary file in the same directory on the server (named `.tcpart-`
and eight characters). Each takes the place of the old file only when the
transfer is complete and is removed otherwise; if the connection is lost or
the program crashes at that moment, the file can remain, and the program
tells you its name when it could not remove it.

PictView's *Update Thumbnail* writes the picture with its new thumbnail into
a file of the same kind next to the picture (named `pv`, up to four
characters and `.tmp`). It takes the picture's place only when it is complete
and differs from the original in the thumbnail alone; otherwise it is deleted
and the picture stays as it was. If the picture has disappeared meanwhile and
the new file cannot be given its name, the new file is kept under the
temporary name and the program tells you that name; if the program crashes
during the operation, the file can remain in that folder.

The Registry Editor plugin's *Export* writes the exported registry data into
a temporary file in the folder you export to (named `tcr`, four characters and
`.tmp`), which takes the chosen file name only when the export is complete
and not empty; otherwise it is deleted and an existing file of that name stays
as it was. If that file has disappeared meanwhile and the export cannot be
given its name, the export is kept under the temporary name and the program
tells you that name; if the program crashes during the export, the file can
remain in that folder.

While an external unpacker you added runs on an archive that has the mark
described in the next section, the program makes an empty hidden file in a
folder on a server where files are to get the mark, usually once before and
once after the run, and deletes it at once (named `~tc`, 16 digits and letters,
and `.tm0` or `.tmp`): it tells the clock of the server.

### Where an unpacked archive came from

Windows keeps with a file you downloaded that it came from the Internet, and
often the addresses of the page and of the file (the *Mark of the Web*, in the
alternate data stream `Zone.Identifier` of the file). When you unpack an
archive that has such a mark, or open a file inside it, the program stores the
same mark, addresses included, with each unpacked file and with the temporary
copy of the file you opened, so that Windows and Office treat them as
downloaded files. An archive without a mark gives files without one; when an
archive has a mark that cannot be read, its files are marked as coming from
the Internet, without addresses. A mark longer than 64 KB is stored without
them, and a file the unpacker has marked itself keeps its own mark unless that
is a weaker one.

An unpacker you added in the settings can write where it likes: the mark also
goes to the files written while it runs in the target folder, in the folder of
the archive, in the folders and to the files its command names, and in folders
that links in the target folder lead to - also to files written there by
another program meanwhile, sometimes also to files that were only renamed or
moved there, or of which only a property was changed; the window shown
meanwhile says so. A file written there or a new folder made there and then
moved to another folder of the same disk is followed, and gets the mark with
all that is written into that folder until the unpacking ends; only what is
moved out of a folder a link leads to is not followed. Nothing is followed into
the folders of Windows, of programs, of their data and of temporary files,
unless the target folder, the archive or a folder the command names is in the
same one, nor into the Recycle Bin, unless one of these folders is the whole
disk. On a server, and on a disk formatted with ReFS, it can be lost sight of
when it gets another name or something else changes at that moment, and
anywhere when Windows does not tell all changes clearly (very many at once, or
a file with a short name such as `ABCDEF~1.TMP`) or your account may not list
the root of the disk or share. A file that was written elsewhere in that time
and then comes to these folders, by itself or in a folder, gets the mark too.

Less is marked in places every program writes to: a disk, a share, your
profile, and any folder that has your profile or one of the folders named next
in it. When the command names such a place only as a part of a longer path,
only what is made right in it and in new folders counts, and, when Windows does
not tell all changes clearly, what was changed in the other folders in it. The
same holds for the folders of Windows, of programs, of their data (such as
`%APPDATA%`) and of temporary files when the command names one of them itself
or the archive is right in it; they are left out when the command names a
folder above them, the archive is in such a folder, or a link in the target
folder leads there (a folder of temporary files that you moved out of the
programs' data is reached by such a link). Any other folder inside one of them
that the command names or the archive is in, and the target folder, count
whole.

While such an unpacker runs, Windows reports to the program the changes on the
whole disk or share those folders are on; the program uses them only for what
is described here and forgets them when the unpacking has ended. When one of
these folders is on a server, that server is asked for the files changed
there, as when you open the folder in a panel; so is a server that a path in
the command, or a link the unpacker made in the target folder, leads to.
Nothing is sent to anybody else.

When you press *Cancel* and files stay without the mark, or one of your files
cannot be marked, the program tells you. It says nothing about a disk that
cannot hold marks (FAT, exFAT), where no file gets one, nor about files of
another user that refuse the mark. The Windows setting *Do not preserve zone
information in file attachments* turns the marking off; in the *Properties* of
a file, *Unblock* removes its mark.

## Saved passwords

A password is saved only if you ask for it: *Save password* in an FTP or SFTP
bookmark, *Save passphrase* for an SFTP key, and *Save password* for an FTP
proxy server. How it is protected depends on the Master Password
(**Options → Configuration → Security → Use Master Password**):

- **With a Master Password**, saved passwords are encrypted with AES-256
  (AES-GCM) using a key derived from your Master Password (PBKDF2 with
  HMAC-SHA-256, 600,000 rounds). The Master Password itself is never stored,
  only an encrypted random value that tells whether the one you enter is
  right; after you enter it, it is kept in memory until the program closes. If
  you forget it, the passwords it protects cannot be recovered.
- **Without a Master Password**, saved passwords are encrypted with Windows
  data protection for your Windows account. Any program that runs under your
  account can have Windows decrypt them; a Master Password protects against
  that too. They cannot be read under another Windows account or on another
  computer, also not from an exported configuration: there the passwords must
  be entered again. To move saved passwords to another computer, set a
  Master Password before you export.
- **The portable edition without a Master Password** only scrambles saved
  passwords, so that they work on every computer you use it on. The
  scrambling method is published with the program's source code, so anyone
  who can read its `settings` folder can unscramble them. If you save
  passwords in the portable edition, please set a Master Password.

Version 0.6.1 and older only scrambled passwords saved without a Master
Password, and derived the key of a Master Password in a weaker way (PBKDF2
with HMAC-SHA-1, 1,000 rounds). Passwords saved by them still work. They are
changed to the forms above the next time the settings are saved in a session
that used the FTP or SFTP plugin (and in which you entered the Master Password,
if you use one); until then they stay in the old form, and so do the copies in
configurations you exported and in the import's `Settings backups`.

An SFTP server can ask further questions when you log in, for example for a
one-time code. The program shows you such a question; what you type is sent to
that server only, and is not saved, written to a log or used again.

Passwords typed as part of an address (`ftp://user:password@server`) — in
FTP Quick Connect, in Change Directory, as a copy or move target, in Find's
*Look in* field or on the command line — are used for that operation but are
not kept in history: the history entry reads `ftp://user@server`. Version
0.1.8 and older saved them there as plain text; such entries are cleaned the
next time the configuration is saved — for the FTP Quick Connect history, the
next time it is saved after the FTP plugin has been used — or remove them
with *Clear History*. A password that contains `/` — or, on the command line,
a space, a quote, `<` or `>`, unless the address is enclosed in quotes — is
not recognised as part of the address and stays in the entry; use the
password field instead.

Passwords the import from Altap Salamander or Open Salamander brings over
(saved FTP and FTP proxy passwords) are stored the way Tandem Commander stores
its own: encrypted under your Master Password if you use one (the import asks
for it once if you have not entered it yet), otherwise with Windows data
protection (the portable edition scrambles them). Passwords
the old program protected with its own Master Password are imported only if
you type that Master Password in the import; it is used for this import only
and not stored. If Tandem Commander has no Master Password, such passwords
are imported only if you explicitly agree to store them without one. The
import never changes your Tandem Commander Master Password.

If you cancel the Master Password prompt while saving a new FTP, FTP proxy or
SFTP password or an SFTP key passphrase, it is not saved at all (*Save
password* is turned off); the connection still uses it.

Passwords for network drives are entered in a Windows dialog and are saved
only if you choose so there, by Windows.

The Git Client's passwords are not protected by the Master Password: they are encrypted with
Windows data protection for your Windows account (see *Git Client*).

## When the program uses the network

Apart from the check for a new version and the download of the new version's
installer, the program does not contact the internet on its own: there is no
telemetry and there are no crash-report uploads.

### Checking for a new version

When the program starts, it asks GitHub — which hosts the project's releases —
which version of Tandem Commander is the latest, and tells you if it is newer
than yours. This is on by default. It happens at most once in 24 hours; if the
server could not be reached at all, the program tries again at a later start,
at most once an hour. The same question is asked when you choose
**Help → Check for New Version** or *Check now* in the About box.

The request goes to `api.github.com` over an encrypted connection. GitHub
receives what any web request reveals — your IP address and the time — and the
fixed identification `TandemCommander-updatecheck`, together with two fixed
lines saying which form of answer is expected. Nothing else is sent: not the
version you have installed, no identifier of you, your computer or the
installation, and nothing about your files or settings. No cookies are stored
or sent, and the program never signs in to a server or a proxy with your
Windows credentials. The request uses the proxy settings of Windows: if a
proxy server is set up — or Windows finds one automatically on your network —
the request goes through it. The request goes to GitHub, not to the project or its
author; GitHub's privacy statement describes what GitHub does with it.

From the answer the program uses the version number, the release date and,
for the new version's installer, the number GitHub gave the file, its size and
its SHA-256 checksum.

What happens with a newer version is chosen under **Options → Configuration →
General → When a new version is found**, or in the notification window itself:

- *Notify me only*: the program downloads and installs nothing on its own.
  *Download* — in the notification window and in the About box — hands the
  address of the new version's installer on github.com to your web browser,
  which downloads the file; *Release notes* opens the page of that release on
  github.com. *Download & Install* in the notification window makes the
  program download the installer itself (the download described below, also
  on a metered connection, because you asked for it), check it and install
  it. Each of these happens only when you choose it.
- *Download it and offer installation* (the default): the program downloads
  the installer itself and then offers *Install Now*. Nothing is installed
  until you choose it.
- *Install it automatically as soon as it is downloaded*: after the check at
  start-up, the program downloads the installer and installs it without
  asking right away, unless something could be lost - a file operation or
  search running or a Find window open, a modal dialog or menu open, something opened from an
  archive waiting to be packed back, a plug-in file system open, text typed
  in the command line, another copy of the program running; then it waits
  until that has ended. The program closes, the update is installed and the
  program starts again. An update not installed before you close the program
  is installed when it starts the next time. A check you start yourself
  (*Help → Check for New Version*, the About box) always shows the
  notification instead. If an installer started this way does not install
  the update (for example you cancel it or decline the administrator's
  permission), the update is only offered from then on and never started on
  its own again.

Nothing is ever installed when you close the program.

The download is one request to `api.github.com` for the installer file of that
release (an address the program builds from the release's number, not one
taken from the answer); GitHub answers with a redirection to its download
servers (`release-assets.githubusercontent.com` or
`objects.githubusercontent.com`), and the program follows no redirection to
any other server. The requests carry the fixed identification
`TandemCommander-update` and, in the request to `api.github.com`, two fixed
lines saying which form of answer is expected; nothing else is sent — no cookies, no Windows credentials, nothing
about you, your computer or your files. They use the proxy settings of Windows
like the check. On a connection that Windows reports as metered, the program
does not download in the background; the notification then offers the browser
download as with *Notify me only*.

Before the program offers or runs a downloaded installer, it checks on your
computer, without contacting anyone, that the file has exactly the SHA-256
checksum GitHub published for it, that it carries a valid digital signature
made with the Tandem Commander project's code-signing certificate, and that it
is the installer of the announced version; a file that fails any of these is
deleted and never run. The installer is the same one you would download from
the release page; it updates the installation the program runs from, in the
same way as when you run it yourself (for an installation for all users,
Windows asks for an administrator's permission). Only a copy installed by the
installer updates itself; a copy started from elsewhere only tells you about
new versions.

Where updates are left to the computer's administrator, the program also only
tells you about a new version, whatever is chosen above: in an installation for
all users when your Windows account is not an administrator, and in every
installation on a Windows that several users work on at the same time (a
Remote Desktop Session Host, Windows Enterprise multi-session). It then
downloads no installer and offers none; the notification window and the About
box open only the release notes, when you click them. To find this out, the
program asks Windows on your computer; nothing about it is stored or sent.

To turn the check off, clear **Options → Configuration → General → Check for
a new version of Tandem Commander at start-up**, or the same option in the
notification window. The program then asks only when you choose the command
yourself, and downloads or installs nothing on its own.

### Other network use

Everything else happens only in these situations, each started by something
you do:

- **FTP** — the program connects to the server you entered, or to a proxy you
  configured. FTP is not encrypted: your user name, password and files travel
  as readable text. Secure FTP (FTPS) is not available in this version; for
  anything sensitive use SFTP. An anonymous login sends `anonymous` and the
  configured e-mail address (the placeholder above unless you set your own).
- **SFTP** — the program connects to the server you entered over an encrypted
  SSH connection. It tells the server the name and version of its connection
  software (`SSH-2.0-libssh2_1.11.1` — no personal information). The first
  time you connect to a server, and whenever its key changes, you are asked
  whether to trust it.
- **Opening a Markdown document** — images from the internet are not loaded
  unless you choose **View → Load Remote Images**, and that choice applies to
  the open window only and is not remembered. The server hosting an image
  (and a proxy or redirect target on the way) then receives an ordinary web
  request: your IP address, the time, the image's address, and the
  identification `TandemCommander-mdview`. No cookies are stored or sent, and
  the viewer never signs in to a server with your Windows credentials. Nothing
  else from the document is sent. The viewer is designed to block anything
  else a document tries to load from the internet. Web and e-mail links in a
  document open in your browser or e-mail program only when you click them
  (or activate them with the keyboard), and lead wherever the document's
  author pointed them; the viewer is designed so that a document cannot open
  them without a click or key press of yours.
- **Network drives and shared folders** — when you open a network location,
  Windows connects to it. When you enter the name of a server without a shared
  folder (`\\server\`), the program asks that server, through Windows, for
  the list of its shared folders so that you can choose one. The list is not
  stored; the path you typed and the folder you open are remembered like any
  other path. The program handles no name or password for it.
- **Links in the program** — links in, for example, the About box, the Help
  menu, the Plugins Manager and the new-version notification open in your web
  browser or e-mail program when you click them. They point to
  tandemcommander.org or the project's GitHub pages, except the PictView
  plugin's home page and support address, which belong to a third party,
  pictview.com.
- **E-mail** — **Files → Email** passes the selected files to the default
  mail app of Windows, in some cases as a temporary message file (see
  *Temporary files*); nothing is sent until you send the message there.
- **Git Client** — the plugin runs Git (Git for Windows, installed separately) on your
  computer. Git connects to a repository's remote servers when you fetch, pull, push or clone,
  and Git LFS when you fetch, pull or push large files; they receive what Git and Git LFS send
  them, as when you run those commands yourself. A command that writes files into your working
  folder - for example switching branches, checking out, resetting, discarding changes, merging or
  applying a stash - can also download from the remote: in a repository that uses Git LFS, the
  large files it needs, and in a partial clone, the file contents not yet downloaded, as the same
  Git command does when you run it yourself. Names and passwords for those servers are
  sent to them by Git; where they are kept is described in *Git Client* above. The plugin
  refuses a remote address with a password written in it. With *Fetch the
  remotes in the background* turned on (off by default, **Options → Remotes** of the plugin), it
  runs `git fetch` every few minutes, as you set, for each open repository that has remotes and
  that you did not open safely; such a fetch never asks for a name or password (it uses one only if the Git Client's store
  or a credential helper of your Git configuration already keeps it; when it cannot sign in, the
  Git window says so) and changes
  only the remote branches (and adds the tags they bring), never your own branches or files. The plugin's help links open the
  documentation of Git (git-scm.com) and of Git LFS (git-lfs.com) in your web browser when you
  click them; both belong to third parties.

When you open a phone or camera in the program, the Portables plugin
identifies itself to the device as "Windows Portable Devices for Tandem
Commander" with the plugin's version number.

## Components governed by others

- **Windows** handles network drives and their credentials, the jump list,
  and crashes the program cannot handle itself (Windows Error Reporting,
  according to your Windows settings).
- **Shell extensions installed by other software** — context-menu entries,
  icon overlays such as cloud-storage status icons, thumbnails — run inside
  Tandem Commander when it shows your files, and behave as their vendors
  designed them.
- **Microsoft Edge WebView2**, used by the Markdown Viewer and the Code
  Viewer, is provided by Microsoft. Its diagnostic data and its updates are
  governed by Microsoft's privacy statement and your Windows diagnostic-data
  settings (see Microsoft's
  [Data and privacy in WebView2](https://learn.microsoft.com/en-us/microsoft-edge/webview2/concepts/data-privacy)).
  The program turns off some of its background features (background
  networking, sync, component updates and SmartScreen checks) and tells it not
  to send its crash reports to Microsoft, so they stay on your computer, but
  does not change Microsoft's other diagnostic-data collection.
- **External archivers** (7-Zip and WinRAR's console programs) run only when
  you work with an archive format handled by an external program installed on
  your computer; they are separate programs with their own behaviour. To find
  them, *Archivers Autoconfiguration* reads where they are installed (their
  registry entries and the Program Files folders); nothing is sent anywhere.
- **Git and Git LFS**, which the Git Client plugin runs, are separate programs installed
  separately, with their own configuration, credential helpers and behaviour (including hooks
  and filters a repository defines, which the plugin switches off for a repository you open
  safely).
- **Plugins from other sources** are not covered by this statement.

## Optional components

Some plugins exist in the project's source code but are not part of the
distributed program — among them an old update-checker plugin that would
contact the website of the original Open Salamander (it has nothing to do
with the check for a new version described above). They are not installed,
and loading such a plugin yourself is outside this statement.

## Portable edition

The portable edition (the ZIP `tandemcommander-<version>-x64-portable.zip`,
offered from the version after 0.3.0; its title bar says `[portable]`) is the
same program, with these differences in what it stores:

- **Nothing in the registry.** It writes no registry key or value of its
  own, and it reads no settings of an installed Tandem Commander (only the
  import of settings from Altap Salamander or Open Salamander, when you
  start it, reads theirs, as described above). While it
  runs, its settings are held in a private file in the session folder
  described below; they are saved into the folder `settings` next to
  `tandemcommander.exe`: the file `tandemcommander.reg` (a text file in the
  Registry Editor's format, with everything the sections above describe as
  stored in the registry key, the saved passwords in their stored form
  included) and the previous copy `tandemcommander.reg.bak`. Two commands
  still change a Windows setting because that is what you ask them to do:
  PictView's *Set as Wallpaper* (below) and, in a Registry Editor plugin
  panel, **Commands → Open Folder → Active Folder**, which sets the key the
  Windows Registry Editor opens at (see *Settings and history*).
- **Files go into `settings` too**, not into your profile: crash reports
  (`settings\BugReports`), the backups the settings import makes
  (`settings\Backups`), the default place for exported configurations, the
  PictView wallpaper picture (`settings\PictView_Wallpaper.bmp`) and the
  background PictView remembers (`settings\PictView wallpaper.ini`, instead
  of the three `Prev...` values), and the Git Client's commit drafts, recent messages,
  journals and password store (`settings\Git Client`; the store is one file for each Windows
  account and computer, `credentials-`, the account's security identifier, `-` and 16 hexadecimal
  digits of a SHA-256 hash of the computer's identifier (`MachineGuid`, only read) and the account,
  `.dat`, and can be read only by that account on that computer - under another account or on
  another computer the passwords must be entered again; a file of the older name without the
  computer part is renamed to the new name once when this computer can read it, and left as it is
  when it cannot). *Set as Wallpaper* still changes the
  Windows desktop background, as you asked; while the picture is on a drive
  that is removed, Windows cannot show it. *Options → Import Configuration*
  keeps a copy of the file you choose as `settings\import.reg` until the next
  start imports it (it can contain saved passwords in their stored form). A
  settings file the program could not read is kept beside it under a name
  ending `.damaged-` and the date and time, and is never deleted by the
  program.
- **The session folder.** While a portable copy runs, it keeps a folder
  `TandemCommander-portable-` and sixteen characters in your temporary
  folder (`%TEMP%`), with the settings being used and the viewer engine
  data (see *Viewer engine data*). The program deletes it when its last
  window closes; after a crash, the next start of a portable copy deletes
  it.
- **The check for a new version** sends the same single request as the
  installed program (see *Checking for a new version*) and keeps its values
  in the settings file. It tells you only about a release that offers the
  portable ZIP, and *Download* opens that release's page in your web
  browser: the portable edition never downloads or installs an update, and
  it keeps no `Updates` folder.
- **No Explorer integration and no jump list**: the program registers no
  shell extension and creates no taskbar jump list.
- **Git's own files are Git's**: the Git Client's safety snapshots stay inside each
  repository, and what Git writes (your global Git configuration, its credential helper and the
  passwords that helper keeps, SSH's `known_hosts`) is where Git keeps it, outside the portable
  folder.

Windows itself, as for any program you run, can record that the program ran
(for example its list of recently used programs and its prefetch files). When
the Markdown Viewer or the Code Viewer opens, the Microsoft Edge WebView2
runtime writes its own state under
`HKEY_CURRENT_USER\Software\Microsoft\EdgeWebView` and
`HKEY_CURRENT_USER\Software\Microsoft\EdgeUpdate` and keeps a taskbar jump
list of its own; that is the runtime's behaviour for every program that uses
it, outside the program's control.

To remove the portable edition and everything it stores, delete its folder
(and, after a crash, any `TandemCommander-portable-...` folder left in
`%TEMP%`, and the folder `TandemCommanderMail` there, if you used **Files →
Email**).

## Installing and uninstalling

The installer downloads nothing. It copies the program files and their
licence texts (`LICENSE.txt` and the `doc` folder in the installation
folder), creates shortcuts and registers the program with Windows so that it
can be uninstalled. When it updates an existing installation, it also deletes
program files that earlier versions installed and this version no longer
uses; it does not touch your settings or other data.

Uninstalling removes the program files, the licence texts and the uninstall
entry. It leaves in place:

- your settings, history and saved passwords
  (`HKEY_CURRENT_USER\Software\Tandem Commander`);
- crash reports, viewer engine data, a PictView wallpaper picture, a
  downloaded update and the Git Client's files, its password store included
  (`%LOCALAPPDATA%\Tandem Commander`);
- the three `Prev...` values PictView writes in
  `HKEY_CURRENT_USER\Control Panel\Desktop` (see *Desktop wallpaper*);
- the folder `%APPDATA%\Tandem Commander`, which the program uses as the
  default place for exported configurations, and its `Settings backups`
  folder with the backups the settings import made (they contain saved
  passwords in their stored form);
- any temporary files left behind by a crash.

## Removing your data

1. To remove history only, use **Options → Configuration → History → Clear
   History**, then save the configuration (or close the program). Values that
   are kept even with history off are not removed this way.
2. To remove everything, uninstall the program, then:
   - delete the registry key `HKEY_CURRENT_USER\Software\Tandem Commander`
     with the Registry Editor;
   - delete the folders `%LOCALAPPDATA%\Tandem Commander` and
     `%APPDATA%\Tandem Commander` (if a PictView picture is your desktop
     background, choose another background first);
   - delete the values `PrevWallpaper`, `PrevWallpaperStyle` and
     `PrevTileWallpaper` under `HKEY_CURRENT_USER\Control Panel\Desktop`, if
     they are there;
   - delete any configuration files you exported and any crash reports you
     copied elsewhere;
   - in your temporary folder (`%TEMP%`), delete leftover files and folders
     whose names start with `SAL`, `PACK` or `MFL` and end with `.tmp`, if
     there are any, and the folders `TandemGitClient` and
     `TandemCommanderMail`;
   - in a Git repository you used with the Git Client, its safety snapshots can be removed
     with `git for-each-ref --format="delete %(refname)" refs/tandem/ | git update-ref --stdin`;
     the settings the plugin wrote into your Git configuration at your request (identity,
     `safe.directory`) are removed with `git config`.

The taskbar jump list is kept by Windows and is not removed by these steps.

## Older versions

Versions 0.1.0 to 0.1.7 included a separate crash-reporting helper. Its upload
function was switched off in every release, and it saved reports on your
computer only. It was removed in version 0.1.8.

## Contact

Questions about privacy can be asked in the project's issue tracker:
<https://github.com/tandemcommander/tandemcommander/issues>. Issues there are
public, so please do not include passwords or other personal information.

To report a security vulnerability, or anything you would rather not discuss
in public, use the private report form:
<https://github.com/tandemcommander/tandemcommander/security/advisories/new>.
Only the project's maintainers see such a report (see `SECURITY.md`).

Changes to this statement can be followed in the history of this file in the
project's repository.

---

This statement describes Tandem Commander 0.7.0 (`CHANGELOG.md`). In 0.6.1,
the version before it, passwords saved without a Master Password are only
scrambled, also in the installed edition, and the key of a Master Password is
derived in the weaker way described above; the SFTP plugin does not show you
the questions of a server but answers them with the password; *Files → Email*
writes no message file and keeps no `TandemCommanderMail` folder, and passes
the files to the e-mail program registered for Simple MAPI; the program also
downloads the installer of a new version for a user who is not an
administrator in an installation for all users, and on a Windows that several
users work on at the same time; and SSH servers are told the version of the
connection software with `_DEV` at its end. In 0.6.0: the Registry Editor
plugin's *Export* deletes an existing file of the chosen name first and writes
the export under that name directly, with no temporary file. In 0.5.0: the Git
Client does not keep which of the repository tabs to reopen was active. In
0.4.0: there is no Git Client, so the program keeps none of its settings,
files, passwords or safety snapshots and runs no Git; a panel has no Tree view
and remembers no expanded folders; the Code Viewer remembers no search text;
the installer copies no licence texts; and while the viewer engine is kept
ready, the addresses the viewers use internally (which do not contain your
file names) are sent to Microsoft's SmartScreen service. In 0.3.0: there is no
portable edition: the program is offered only with its installer. In 0.2.0:
the program downloads and installs nothing: it keeps no *Update Level*,
*Install* and *Download Refused* values and no `Updates` folder, and
*Download* always hands the address to your web browser. In 0.1.10: the
settings are kept in the subkey `0.1` (the `Update Check` values under
`0.1\Update Check`) and no `Moved To Settings` value is written; the program
offers no import of settings from Altap Salamander or Open Salamander, keeps
no `Settings backups` folder, and does not read the names you gave mapped
network drives in File Explorer. In 0.1.9: the program does not ask a server
for the list of its shared folders. In 0.1.8: there is no check for a new
version, so the program never contacts the internet on its own and keeps no
`Update Check` values; a password typed as part of an address is saved in
history as plain text; a Markdown document can open a link without a click;
remote images identify as `OpenSalamander-mdview`, and the viewer may answer a
server's request for Windows sign-in with your Windows account; cancelling the
Master Password prompt saves an SFTP password or passphrase scrambled; the
viewer engine's crash reports follow your Windows diagnostic-data settings;
and the placeholder sent on an anonymous FTP login is `name@someserver.com`; a
crash that happens while the ZIP plugin is using a password can write that
password into the crash report; and PictView's wallpaper commands wrote no
picture file (*Restore Previous* and *None* did write the three `Prev...`
values).
Last updated 2026-12-25.
