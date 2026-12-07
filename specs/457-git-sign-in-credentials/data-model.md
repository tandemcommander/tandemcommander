# Data model - 457

## CSalGitCredHelper (pure, `src/common/salgitcred.h`)

| Field | Type | Meaning |
|---|---|---|
| `Value` | string | the configured value, as Git reads it |
| `Kind` | enum | `gchManager`, `gchWincred`, `gchStore`, `gchCache`, `gchTandem`, `gchOther` |
| `Scope` | string | `system`, `global`, `local`, `worktree`, `command` (from `--show-scope`) |
| `Origin` | string | the file (`file:` stripped) or `command line` |
| `Url` | string | the URL pattern of `credential.<url>.helper`, empty for `credential.helper` |
| `File` | string | `store --file <f>`: that file; `store` without it: `~/.git-credentials` |

Rules:

- The list for a remote is built in Git's reading order. An empty value clears what came before.
- `CanAsk` is true for the manager only.
- `IsLocal` is true for wincred, store, cache and the Git Client's store.

## CSalGitAuthFailure (pure)

| Field | Meaning |
|---|---|
| `Kind` | `gafNone`, `gafMissing`, `gafRefused`, `gafCancelled`, `gafSshHostKey`, `gafSshHostChanged`, `gafSshKeyRefused`, `gafSshPassphrase` |
| `Url` | the URL Git named (`for '<url>'`), without user and password |
| `Host` | the host (with the port) of `Url` |

## CSalGitPrompt (pure: one askpass question)

| Field | Meaning |
|---|---|
| `Kind` | `gapUsername`, `gapPassword`, `gapSshPassphrase`, `gapSshPassword`, `gapSshHostKey`, `gapOther` |
| `Url` / `Host` / `User` | from `Username for '<url>'` / `Password for '<scheme>://<user>@<host>'` |
| `KeyFile` | the passphrase's key file |
| `Text` | the whole prompt, shown for `gapSshHostKey` and `gapOther` |

## CGcCredEntry (the store)

| Field | Type | Rule |
|---|---|---|
| `Protocol` | string | `https` / `http`, not empty |
| `Host` | string | lower case, with the port when Git sent one, not empty |
| `Path` | string | only when Git sent one (`credential.useHttpPath`) |
| `User` | string | may be empty (a token-only host) |
| `Secret` | wiped string | not empty, no CR / LF / NUL |
| `LastUsed` | FILETIME (u64) | updated at most once a day |
| `Refused` | bool | set by a matching `erase`, cleared by Replace / Confirm |
| `Created` | FILETIME (u64) | set when the entry is added |

Identity: (`Protocol`, `Host`, `Path`, `User`), compared ordinal; `Host` case-insensitive.

State: `stored` → (matching erase) → `refused` → (Replace / Confirm) → `stored`; Delete removes it
from any state.

## CGcCredStoreFile

- On disk: `TCGITCRED 1\r\n` + a DPAPI blob. The plaintext inside the blob is
  `version=1\n` + per entry a block of `key=value` lines ended by an empty line. Values are
  escaped: `%` → `%25`, CR → `%0D`, LF → `%0A`, NUL → `%00`.
- Read results:
  - `ok`
  - `missing` (no file: an empty store)
  - `header` (not this format)
  - `decrypt` (another user or computer: `CryptUnprotectData` fails)
  - `parse` (the blob opens but its content is damaged)
  - `io` (locked, denied)
- Only `ok` and `missing` allow a write; the others keep the file and are reported.

## CGcCredSession (one run that may ask)

| Field | Meaning |
|---|---|
| `Token` | 32 random bytes, hex |
| `Job` | a duplicate of the run's job object (query rights) |
| `Background` | set by the caller of the run; the helper's request cannot change it |
| `Owner` | the Git window, the tab id and title for the dialog |
| `Mode` | the store mode at the run's start |
| `Pending` | the "remember" answers of this run: protocol, host, user and a hash of the secret |
| `Cancelled` | the user cancelled a dialog of this run (the failure text says "cancelled") |
| `Asked` | the dialog was shown (the failure text then does not say "nobody could be asked") |

Lifetime: it is registered before the process resumes and unregistered when the run ends. After
that, a request with its token gets no answer.

## Options (registry, the plug-in's key through the core's interface)

| Value | Type | Default | Meaning |
|---|---|---|---|
| `CredentialMode` | DWORD | 0 | 0 = Git's own setup, 1 = the Git Client's store |

No secret is ever written into the registry.
