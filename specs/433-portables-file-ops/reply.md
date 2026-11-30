state: not-sent

Thank you for the report. The Portable Devices plug-in came from Open Salamander as a browser only: it could
list a phone's folders but offered no file operation at all, which is why copying and deleting did nothing in
either direction and copying from a Windows folder ended with that error box.

Feature 433 adds the operations:

- **Copy and Move** from the phone to a disk folder (F5 / F6 in the phone's panel), files and whole folders;
- **Copy and Move** from a disk folder to the phone (F5 / F6 with the phone in the other panel, or a typed
  `pd:` path), files and folders - an existing folder is merged;
- **Delete** (F8), **Create Directory** (F7) and **Rename** on the phone.

Your files are protected: a file that exists at the target is replaced only after the usual overwrite question,
and it keeps its content until the new one has arrived whole (on the phone the old file is set aside and removed
only when the new one is confirmed); the source of a move is removed only after its copy is confirmed complete;
a folder on the phone is deleted only when everything in it is gone. A name that Windows cannot use (for
example with a `:` or a trailing dot) is refused with a message instead of being changed.

Limits: copying between two places on the phone itself, viewing a file on the phone (F3) and its properties are
not part of this change. A USB stick that Windows also shows as a portable device is handled cautiously: a move
never replaces or removes a file or folder that may be the same one seen through the drive letter - use the
drive letter for such work.

The change will be in the next release.
