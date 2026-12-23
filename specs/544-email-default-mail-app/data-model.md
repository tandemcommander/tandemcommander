# Data model - 544

- **CSalMailApp** (the default mail app): `Found`, `Exe` (program file, may be empty for a Store app), `AppId` (may be empty), `Name` (for messages).
- **CSalMapiClient**: `Dll` (its own DLL, or empty = the system's `mapi32.dll`).
- **Route**: `mapi`, `draft`. `draft` also when a name does not fit `mapi` (research R3).
- **Message file**: `<32 lower-case hex digits>.eml`; states: being written (open, deleted on any error) → handed over → deleted when an hour old.
