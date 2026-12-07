# Contract - the askpass program and its channel (457)

`tcgitaskpass.exe` lives in the Git Client plug-in's folder (`plugins\gitclient\`) and is built,
signed and shipped with it. It has no window and no console. It never opens the store file and
never writes anything to disk.

## Invocation

| Started by | Command line | Stdin | Stdout |
|---|---|---|---|
| Git / ssh as `GIT_ASKPASS` / `SSH_ASKPASS` | `tcgitaskpass.exe "<prompt>"` | - | the answer + `\n`, exit 0; nothing, exit 1 when refused or cancelled |
| Git as a credential helper (`!'<exe>' credential`) | `tcgitaskpass.exe credential get\|store\|erase` | Git's `key=value` lines up to an empty line or EOF (at most 64 KiB) | `get`: `username=` / `password=` lines, exit 0; nothing, exit 0 when there is no entry |

Any other command line → exit 2, no output.

## Environment

`TC_GITCLIENT_ASKPASS=<pipe name>|<64 hex token>`

When it is missing or malformed, the askpass exits 1 and a helper `get` prints nothing. Nothing
else of the environment is used.

## Pipe

- **Name**: `\\.\pipe\TandemGitClient-<pid>-<32 hex>[<instance scope suffix>]`.
- **Server**: the plug-in. `PIPE_ACCESS_DUPLEX | FILE_FLAG_FIRST_PIPE_INSTANCE`,
  `PIPE_TYPE_BYTE | PIPE_REJECT_REMOTE_CLIENTS`, and a DACL with one ACE that grants
  `GENERIC_READ|GENERIC_WRITE` to the current user's SID. The server also checks the client's
  user SID (`ImpersonateNamedPipeClient` is not used; `GetNamedPipeClientProcessId` → the
  process token's user equals ours).
- **Client**: `CreateFileW(..., SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION)`, so the server
  could never impersonate it beyond identification.

## Messages

- Each direction: `u32` little-endian length (at most 65536), then that many bytes of UTF-8.
- Request lines:
  - `token=<hex>`
  - `op=askpass|get|store|erase`
  - `prompt=<text>` for askpass
  - Git's own lines for the helper operations (`protocol=`, `host=`, `path=`, `username=`,
    `password=`), forwarded unchanged. Unknown keys are ignored.
- Response: `ok=1` plus `answer=<text>` for askpass, or Git's lines for `get`; or `ok=0`.
- `store` is two-phase (security round 1, F2): the first request carries no `password=` line; the
  server answers `want=1` only when it would keep the credential (an entry of that host and user,
  or a pending remember, or the store mode, inside the run's hosts); only then does the askpass
  send the second request with the password. `erase` is sent with the password (it must match).
- The askpass checks the server before the first byte: `GetNamedPipeServerProcessId` equals the
  process id in the pipe name, and that process's user SID equals its own; the pipe name must
  match `\\.\pipe\TandemGitClient-<digits>-<32 hex>[_P<16 hex>]` exactly.
- The connection ends after one response.

## Admission (all must hold; otherwise `ok=0` and the connection is closed)

1. The token is registered: a running Git run of this plug-in instance (compared in constant time).
2. The client process (`GetNamedPipeClientProcessId`) is inside that run's job object
   (`IsProcessInJob`).
3. The client's user SID is ours.
4. For a background run: `get` from entries that are not refused (never a plain-http entry),
   `store` only as a last-use touch, `erase` (mark refused); never `askpass`.
5. For `askpass`: a foreground run that has a Git window to show the dialog in.
6. A helper operation names a host of the run's allowed set (its remotes after URL rewriting, or
   the clone URL); `get` for another host gets an empty answer.
7. An untrusted run: no helper operation and no askpass is ever answered.

## Lifetime and cancel

- The server starts with the first Git window and stops when the plug-in unloads. A stopped
  server makes every waiting dialog close, and every connected client gets `ok=0`.
- A dialog waits as long as the user needs. When the run is cancelled, its Git window closes or
  the plug-in unloads, the dialog closes and the answer is `ok=0`. Git then fails with
  `could not read Password`, and the failure says "The sign-in was cancelled.".
- One dialog at a time per Git window; further requests wait in order.
