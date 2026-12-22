# Contract: Batch Rename's long stored values (feature 529)

Key: the Renamer plug-in's configuration key (the one the core hands to `LoadConfiguration`, under the
product's root, as before), and its subkey `Last Used Options`.

| Value | Old name (unchanged) | Old limit (bytes incl. terminator) | Long name (new) |
|---|---|---|---|
| New name pattern | `NewName` | 520 | `NewName Long` |
| Search for | `SearchFor` | 520 | `SearchFor Long` |
| Replace with | `ReplaceWith` | 260 | `ReplaceWith Long` |
| New name history entry *i* | `New Name History i` | 520 | `New Name History Long i` |
| Search history entry *i* | `Search History i` | 520 | `Search History Long i` |
| Replace history entry *i* | `Replace History i` | 260 | `Replace History Long i` |

Writing (REG_SZ, UTF-8 through the core's registry service as before):

- the value fits the old limit -> written under the old name; the long name is deleted;
- longer -> written under the long name; the old name is deleted.

Reading: the old name first (a value an older build wrote after this one wins); when it is
missing, the long name. A value longer than `REN_MAX_PATTERN` bytes is not read (the history ends
there, as a missing entry does).

Older builds: they read only the old names. For a long option they find no value and keep their
default; for the history they stop at the first long entry (their loader ends at a missing
index). They never receive a cut or a failed value in place of their own. Clearing the histories
(the core's "save history" off) deletes both names.
