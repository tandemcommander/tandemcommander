# Tandem Commander 0.6.0

**Released 12 December 2026 · build 199 · Windows 11 or newer, 64-bit · feature release**

## New

- **Git Client: repository tabs in your order, and drag and drop.** The tabs come back after a restart in the order you left them, with the one you worked in last active again (or the leftmost, when its repository is gone), and *New Tab* is always the last tab. Drag a tab along the strip to move it — it follows the pointer while its neighbours slide out of the way, and the tabs glide into place on release (at once with Windows *Animation effects* off); Esc cancels. Ctrl+Shift+PgUp / Ctrl+Shift+PgDn and *Move Tab Left* / *Move Tab Right* in the tab's menu do the same from the keyboard.

## Fixed

**Data loss**

- **A long folder path in Find's ignore list no longer crashes the program or is lost at the next start** — choosing *Ignore* for a deeply nested folder (or one with a long Asian name) corrupted memory and was not saved, and such a path already in the settings caused "Error Loading Configuration" and made every later search skip all subfolders. The path is now kept and searched whole; the list shows it shortened at a whole letter, and editing it in place opens an empty edit (Enter or Esc keep the path). The same for long names of saved searches.
- **Long names typed into a list or a dialog field are no longer stored shortened** — a name renamed in place (User Menu, Find options, file masks, …) or typed into the title bar prefix, the Command Shell, a network user name or password, the Pack archive name or the Copy/Move mask lost its end when it held many Asian or other multi-byte letters. Such a text is now refused with "The text is too long. Please shorten it." and stays in the field to be shortened.

**Privacy and security**

- **A Master Password in another script is no longer the same as one of question marks** — on a Western or Central European system, `Пароль1` was stored as `??????1`, so anyone typing that could open, change or remove it and the passwords it protects. A new Master Password is now set only when every letter of it is kept, and the confirmation must be exactly the same text. A Master Password set earlier keeps working; if it has such a letter, the program says once that it is weaker than it looks and should be replaced.

**Names and text in any language**

- **Menus whole and with the right letters when Windows uses UTF-8** (#40) — with *Beta: Use Unicode UTF-8 for worldwide language support* on, context-menu labels were cut ("Otev" instead of "Otevřít"), and the main menu and the *About* boxes showed replacement characters instead of accented letters and ©. Labels are now whole and the letters right with the setting on or off, also after switching it while the program runs.
- **Long texts in dialogs are read whole or refused** — with Windows' UTF-8 setting on, a long Czech Master Password closed the program with an error report and a Japanese one was silently shortened; on any system a long info line template or external archiver program was cut (the archiver lost its `.exe`), and an archiver path with letters outside the system code page was stored as `????`. Every text is now read whole or refused with a message while the dialog keeps what you typed; archiver settings keep any letters.

**Git Client**

- **Headers shown whole, Git terms in every language** — at 125 % display scaling and more the *File Status* headers were cut although there was room; all eight translations now use the Git terms developers of each language use, and every menu and dialog has distinct access keys.

---

Install over the previous version — settings are preserved · Free software under the GNU GPL v2 or later · <https://tandemcommander.org> · full detail in `CHANGELOG.md`
