# Research - 531

## R1 Form without a Master Password
- **Decision**: `CryptProtectData`, current user, fixed entropy text, `CRYPTPROTECT_UI_FORBIDDEN`; the length is padded to 32 bytes.
- **Rationale**: the maintainer's decision; the scheme is in use in the tree (`gccred.cpp`).
- **Alternatives**: Windows Credential Manager - another store, lost by export; machine scope - readable by every user.

## R2 Form with a Master Password
- **Decision**: PBKDF2-HMAC-SHA256, 600,000 rounds, AES-256-GCM, the header as authenticated data; not bound to the account.
- **Rationale**: both are in CNG. 600,000 is the current OWASP figure for this function. Binding would lose the passwords of a user who carries the settings.
- **Alternatives**: Argon2id / scrypt - a new dependency; more rounds in the old code (SHA-1, shared with ZIP) - ZIP must not change.

## R3 One derivation per unlock
- **Decision**: all values use the salt of the check record with a random nonce each; the derived key is cached per password, salt and rounds.
- **Rationale**: a derivation takes a noticeable part of a second; 50 bookmarks would block for long.

## R4 No change of the plug-in interface
- **Decision**: `EncryptPassword(..., encrypt)` and friends keep their signatures; the stored bytes are opaque to a plug-in.
- **Rationale**: the interface belongs to the maintainer. Plug-ins only ask "is this an old form?" through the shared header.

## R5 The portable edition without a Master Password
- **Decision**: stays scrambled, with the note of 428.

## R6 Which question is the password
- **Decision**: whole-text match against a short list, single hidden question, once per login.
- **Alternatives**: "contains password" - matches "One-time password"; "the first hidden question" - the present defect.

## R7 Asking from the connect worker
- **Decision**: the worker posts a request and waits; the UI thread, which already waits for the worker, shows the dialog.
- **Rationale**: all connects start on the UI thread; a dialog in the worker would have no owner and no theme.

## R8 The timeout while the user types
- **Decision**: libssh2 measures its timeout from the start of the authentication call, so the callback lengthens it by the time spent in the dialog and the caller restores it.

## R9 Partial success
- **Decision**: ask for the method list again after a step that did not finish the login. A method that disappeared from the list was accepted.
