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
4. (Review round 4, V3-1.) A run that may reach a remote, whose user chose the ssh command (rule 1:
   never put in batch mode) and has no SSH_ASKPASS of their own kept (a trusted foreground run keeps
   it), is not started when it has no sign-in session - the askpass program `tcgitaskpass.exe` is
   missing next to the plug-in, or the sign-in channel's server could not start: its askpass would
   answer nothing and ssh would send empty passwords. The result says why (`IDS_SI_E_NOASKPASS` /
   `IDS_SI_E_NOCHANNEL`). A server start that failed is tried again by a later run (at most once a
   second), never given up for the rest of the process. A run with Git's own ssh and no session keeps
   batch mode (rule 1).
5. (Review round 5, V4-4.) An askpass that has a channel (`TC_GITCLIENT_ASKPASS`) but gets no usable
   answer from it - no server, the pipe busy beyond its wait, a server failing the F2 check, an answer
   it cannot read or use; not the Git Client's own refusal (`ok=0`) - ends the ssh that asked before it
   exits 1, for ssh's password, passphrase and keyboard-interactive questions
   (`SalGitAskpassEndsSshUnreached`): its own verified ssh parents by `SalGitSshAncestorsToEnd`, the
   outermost first. Never for a notice or confirmation (`SSH_ASKPASS_PROMPT` set), a host-key question or
   Git's own user name / password (Git stops when its askpass fails).
   (Review round 8.) The Git Client's refusal is exactly the reply `ok=0\n` (`SalGitAskpassReplyRefused`);
   any other reply that is not an answer (`ok=1`) - empty, no `ok` line, another value, a refusal with more
   after it - is no usable answer and ends the asking ssh as above. `SSH_ASKPASS_PROMPT` is only ssh's own:
   no run of the Git Client but the merge tool's (which gets no askpass of the Git Client) inherits it from
   the user's environment (`SalGitEnvSshHintDropped`); an inherited one had made every question look like a
   notice and switched this rule off.

## C2 Channel

1. Every instance: owner-only DACL + `S:(ML;;NWNR;;;<own integrity SID>)`.
2. After its answer the server waits at most 10 s for the client to close (a 1-byte read), never
   `FlushFileBuffers`.
3. A failed next instance is retried 5 x 200 ms (watching stop); a dead accept thread means "no
   server" and `GcCredServerEnsure` starts a new one with a new name.
4. While a question is shown the server watches the client's pipe; a disconnect withdraws the
   question (the dialog closes) and refuses through C1.2 as a refusal nobody chose (review round 1,
   V1-5 - decisions Q5 amended): an https kind answers no, an SSH kind of a network-class or
   background run ends the job, of a write-class run the asking ssh (OpenSSH reads an askpass that
   died as an empty answer: ssh is ended before it can send one). Only a notice (`gapOther`) ends
   nothing - ssh ends a FIDO key's notice itself once the key is touched and its sign-in goes on.
   (G2 had ended nothing for every kind.)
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
5. The portable store is per account and computer (Q3). Its adoption of 457's file is tried at
   every read and update while it is owed (review round 1, V1-2): settled only by the move, by a
   new file that exists, by no old file, or by an old file that does not decrypt here; while the old
   file cannot be read now (held by another program, its lock taken) the store reports "unreadable"
   with the reason and no write creates the new file. After the move, the old store's left copies
   that read here and are older than it are deleted (N5); others are kept. Review round 2: an old
   store's lock refused without a holder (a read-only or another account's lock file left behind)
   is "not now" too - the reason names that lock file (V2-2); a folder that refuses the new store's
   lock (read-only media) reads the old store in place of the missing new one, as 457 did, and
   writes nothing (V2-3).
6. A write above the read limit is refused.
