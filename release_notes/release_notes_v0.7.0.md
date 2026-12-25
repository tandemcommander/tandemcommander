# Tandem Commander 0.7.0

**Released 25 December 2026 · build 201 · Windows 11 or newer, 64-bit · feature release**

## New

- **Simplified Chinese, Russian and Ukrainian are back.** The program, its plug-ins and the installer are complete in these languages, 11 besides English in all, with the right plural forms in Russian and Ukrainian. The language list now shows every language by its own name.
- **Sharp on every monitor.** Moving the window to a monitor with another display scaling, changing the scaling in Settings or reconnecting a Remote Desktop session no longer leaves the main window, dialogs, Find and the internal viewer blurry. Windows that some plug-ins open on their own (File Comparator, PictView and others) keep the right size but may still be blurry there.
- **UTF-16 text in the internal viewer, and a search that knows all languages.** The viewer shows UTF-16 files as text by itself and finds, selects and copies whole letters in them. Find Files searches UTF-8, UTF-16 and code page files and ignores letter case in every language; the Database Viewer finds any letters in Unicode tables.
- **SFTP servers with a one-time code.** The program shows you each question of the server that is not the password prompt and saves nothing you type there. A key or a password followed by a second step works too.
- **Hashes and a security policy.** The text of every release lists the SHA-256 of both files, and `SECURITY.md` says which versions get security fixes and how to report a vulnerability privately.

## Changed

- **Saved FTP and SFTP passwords are encrypted by Windows for your account**, and with a Master Password by AES-256 with a much stronger key derivation. Passwords saved before still work and are converted when the configuration is next saved. Afterwards 0.6.1 and older cannot read them, and without a Master Password neither can another Windows account or another computer. The portable edition without a Master Password still only scrambles them.
- **Files → Email opens the message in your default mail app**, the new Outlook included, with all files attached and their names intact. If the app cannot take the files, the program says so and what to do. An app without the old Windows mail interface gets them in a temporary message file, at most 150 MB together. Nothing is sent until you send the message there.
- **A calmer Dark theme.** File names stand out, the other columns, the header and the information line step back, and the cursor, the selection and the icons are softer. More plug-in windows are dark, too.
- **Managed computers are only told about a new version**: an installation for all users used by someone who is not an administrator, and every installation on a Remote Desktop Session Host or Windows Enterprise multi-session. Nothing is downloaded there.
- **An installer no longer replaces a newer version with an older one**, also in a silent run (exit code 1). To go back, uninstall first. Installers up to 0.6.1 do not have this check.
- **Newer libraries**: zlib 1.4, SQLite 3.55.0, and the fixes libssh2 made since its release 1.11.1.

## Fixed

**Data loss**

- **Deleting to the Recycle Bin no longer destroys files without a word.** In a folder holding a path too long for the Recycle Bin, that item and the ones after it were deleted permanently. Such items are now set aside and named in one question, whose default answer is No, and a report lists what was not deleted.
- **Names ending with a dot or a space: always the file you chose.** With `twin.` beside `twin`, Properties, clipboard, move to SFTP, PictView's *Delete* and *Copy To*, the Git Client's *Discard* and other commands worked with the other file. They now act on exactly the selected one, and a command that Windows, Git or another program would run on the wrong file is refused with a message.
- **Moving a folder over a folder of the same name keeps the data streams** of the folder itself; they were left out and then deleted with the source.
- **The Registry Editor no longer deletes or renames another key** when the selected name does not fit, *Make File List* with *Append* no longer deletes your file when the disk is full, and 7-Zip keeps the old archive until the new one is in place.
- **Git Client: *Stash* with *Include untracked files*** now takes the files out of the working tree, so a later *Pop* no longer fails.

**Crashes**

- **Closing a window while its menu or a question is open** no longer crashes the program (Database Viewer, PictView, Batch Rename, Find, the internal viewer).
- **Files → Email with several files, Disk Map on millions of files, unusual pictures in PictView** and a file with a long name dropped onto the user menu bar no longer damage the program's memory, end the program or hang it.

**Long paths**

- **Folders deeper than 259 bytes work in archives, on SFTP and FTP servers and in the Registry Editor**: they open, copy, delete and rename like any other, up to Windows' own limit (Registry Editor 512 characters, CAB 255 bytes).
- **FTP transfers into and out of deep local folders, and Batch Rename with long names**, work up to Windows' limits and never shorten a name.
- **Path lengths are counted as Windows counts them.** Compare Directories, hot paths, the command line, Pack and Unpack with external archivers, the User Menu and other places no longer refuse a folder of about 87 Chinese letters as "too long". A deep folder refreshes by itself, and *Convert* and *Make File List* work in it. The target folder of an archive that a plug-in unpacks is still limited to 259 bytes.

**Names and text in any language**

- **Every letter of the program's texts on any Windows**: with Czech texts under a Western European code page the program showed `Zmenit atributy` or `?`.
- **Texts of the translations fit their windows.** All dialogs were measured and laid out again in every language, about 7,700 texts were corrected, among them questions that said the opposite, and every menu of the viewers has its own caption again.
- **Names outside the system code page** work when moving with *Copy security*, in *Calculate Occupied Space*, Drive Information, the drive bar, network shares and drives, alternate-stream questions, external packers and in what the plug-ins show.
- **Archives made on older systems show accented letters** also with Windows' *Beta: Use Unicode UTF-8* setting on.

**SFTP**

- **A hostile or broken server can no longer crash the program** or make it read foreign memory.
- **Slow operations no longer fail with a short keepalive interval, and dead ones end** at the operation time-out. Transfers over a connection whose keys are renewed no longer stop.

**Other**

- **A shell forbidden by the administrator's policy** can no longer be started from the command line when its path has a space.
- **`.ico` files opened by a Store app**, such as Photos, each show their own icon.
- **Change Directory** shows *Send path directly to plugin* only where it does something.

## Removed

- **Help buttons, Help commands and the F1 key that led to a manual which is not shipped.** They all ended in *Unable to find help file*. *About* and the check for a new version stay.

---

Install over the previous version — settings are preserved · Free software under the GNU GPL v2 or later · <https://tandemcommander.org> · full detail in `CHANGELOG.md`
