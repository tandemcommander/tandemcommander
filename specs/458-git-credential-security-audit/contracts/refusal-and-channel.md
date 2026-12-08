# Contract - refusals, the channel and the store after 458

Amends `specs/457-git-sign-in-credentials/contracts/askpass-channel.md` and
`credential-store.md` (those files carry "Corrected by feature 458" notes where they changed).

## C1 No empty SSH password

1. A run that is not a pure read and was given no sign-in session runs ssh with
   `-o BatchMode=yes` unless the user chose the ssh command (`GIT_SSH`, `GIT_SSH_COMMAND`,
   `core.sshCommand`); the sshCommand / askPass queries are one `git config` call.
2. Every refusal of a question (Cancel, abandoned, background, untrusted, no owner, window
   closing, unload, a client that disconnected) goes through one function that applies the rule
   of `data-model.md` before the answer "no" is written.
3. A run that may reach a remote and whose job could not be created is not started (G2, leftover
   L2: the ssh command the user chose would run with an askpass that answers nothing); a run whose
   process could not be assigned to its job is ended while suspended and reported as not started.

## C2 Channel

1. Every instance: owner-only DACL + `S:(ML;;NWNR;;;<own integrity SID>)`.
2. After its answer the server waits at most 10 s for the client to close (a 1-byte read), never
   `FlushFileBuffers`.
3. A failed next instance is retried 5 x 200 ms (watching stop); a dead accept thread means "no
   server" and `GcCredServerEnsure` starts a new one with a new name.
4. While a question is shown the server watches the client's pipe; a disconnect withdraws the
   question (the dialog closes) and refuses through C1.2, whose rule ends nothing for a client that
   went away (G2: no answer can reach it; ssh ends a FIDO key's notice itself once the key is touched
   and its sign-in goes on).
5. The askpass protocol is unchanged. `GetNamedPipeServerProcessId` identifies the pipe name's
   creator; the label keeps lower integrity levels out; same-level processes are outside the
   threat model.

## C3 Store

1. On a volume without persistent ACLs every left copy counts as this account's; DPAPI decides.
2. Only a copy read successfully is ever deleted.
3. A lock file that answers access-denied with a known NT status other than
   `STATUS_DELETE_PENDING` fails at once with the reason.
4. A *Remember* that cannot be stored is reported ("not remembered: <reason>"); no *Remember* box
   when the store is unreadable or the host is not a remote.
5. The portable store is per account and computer (Q3).
6. A write above the read limit is refused.
