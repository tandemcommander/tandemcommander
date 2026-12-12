# Data model - 467

No stored data changes.

- **Master Password (in memory)**: the system code-page bytes of the typed text, at most 127, as before.
- **Verifier** (`Password Manager\Master Password Verifier`, 42 bytes: salt 16, dummy 16, MAC 10):
  unchanged, no version, no migration.
- **New-password check result** (in memory only): `kept and fits` -> set as before; `a letter not
  kept` -> refused with `IDS_MASTERPASSWORD_NOTKEPT`; `too long` -> refused with
  `IDS_MASTERPASSWORD_TOOLONG` (465). The letter check comes first.
