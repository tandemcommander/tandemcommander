# Research - 458

Facts the fixes rely on, measured by the reviewers (`evidence/`) or established while planning.

## OpenSSH and a failing askpass (R5-1, R5-2, R5-3)

- Decision: no run may leave ssh with an askpass that fails while ssh may still ask.
- Fact (measured, `evidence/R5/t3.out`): OpenSSH 10.2 (Git for Windows) and Windows OpenSSH 9.5
  turn an askpass that exits 1 with no output into an empty string (`read_passphrase`) and send
  it: 3 keyboard-interactive + 3 password attempts per connection with default settings.
  `BatchMode=yes` makes 0 attempts; ending ssh before the askpass answers makes 0 more attempts.
- Fact: an LFS smudge (`git-lfs-authenticate` over ssh) and a partial clone's lazy fetch reach
  the remote from local write commands (`checkout`, `reset`, `merge`, `switch`, `stash pop`):
  78 empty attempts in one LFS `reset --hard`.
- Alternatives: rewrite the user's ssh command with `-o BatchMode=yes` (rejected, Q9 R5-2: the
  user's own command is not rewritten); always BatchMode (rejected: removes the passphrase and
  host-key questions 457 added for fetch / pull / push).

## Ending only the asking ssh (Q5, R8-2)

- Decision: for a write-class run, resolve the askpass client's ancestors while it is connected
  (`GetNamedPipeClientProcessId`, then `NtQueryInformationProcess(ProcessBasicInformation)`
  `InheritedFromUniqueProcessId`), open each with `PROCESS_TERMINATE |
  PROCESS_QUERY_LIMITED_INFORMATION`, require `IsProcessInJob(run job)` and a creation time not
  later than its child's (PID reuse), end every `ssh.exe` in the chain, stop at the first
  non-ssh, never the run's top-level Git (pid recorded at attach).
- Fact to measure: Git for Windows' MSYS ssh may be started through an MSYS process chain; the
  walk ends every `ssh.exe` up the chain, measured against `evidence/R5/sshsrv.py`.
- Alternatives: terminate the job (rejected: `index.lock` left, measured `evidence/R8`).

## Pipe label (R1-1, R1-2)

- Decision: every pipe instance's security descriptor carries `S:(ML;;NWNR;;;<SID of the
  process token's integrity level>)` next to the owner-only DACL.
- Fact (measured, `evidence/R1`): without a label a Low-IL process opens the pipe read-only and
  pins a server thread through `FlushFileBuffers`; with `NWNR` at the server's level a Low-IL
  open fails (error 5) and a normal client still works. An elevated program's unlabelled pipe is
  Medium, so a Medium process could add an instance; the label at the High level stops it.
- Fact: `GetNamedPipeServerProcessId` returns the process that created the pipe name, for every
  instance (measured: the squatter's own handle reports the server's pid). The 457 F2 claim is
  corrected (Q8 b).
- Alternatives: a challenge in the askpass protocol (rejected, Q2: a same-level process reads
  the token from Git's environment).

## FAT and the store owner (R2-1)

- Fact (measured on CDFS, `evidence/R2`): on a volume without persistent ACLs
  `GetNamedSecurityInfoW` succeeds and reports the stand-in owner Everyone (S-1-1-0); FAT and
  exFAT behave the same (no security handler).
- Decision: `GcOwnedHere` is TRUE when the volume of the store lacks `FILE_PERSISTENT_ACLS`
  (`GetVolumeInformationByHandleW`); DPAPI still decides whether a copy is readable.

## Portable store per computer (R2-2)

- Decision (Q3): `credentials-<SID>-<16 hex of SHA-256(MachineGuid + SID)>.dat`; MachineGuid
  read-only from `HKLM\SOFTWARE\Microsoft\Cryptography` (`KEY_WOW64_64KEY`); missing -> the old
  SID-only name. One-time adoption of the SID-only file (after its own recovery, under its own
  lock) when the new file is missing and the old one decrypts here, by `MoveFileExW` without
  replace. An old file that does not decrypt is never touched.

## Git's request shapes (R3, R4)

- Facts (measured, Git 2.51.1, `evidence/R3/measure.log`, `evidence/R4/test2.ps1`):
  `credential_from_url` keeps an explicit port (`host=x:443`), percent-decodes user, password,
  host and path; the askpass prompt keeps the host's case; a scheme-less helper pattern matches
  by host (`match_partial_url`); every matching `credential.*.useHttpPath` applies in file order,
  last wins; `credential approve` without a path does not reach a path-scoped helper.
- R3-5 (Q1): after a cross-host redirect Git calls `reject` for the credential it filled -
  Git's behaviour, recorded, not changed.

## Helpers that hang (R7-1)

- Fact (measured): `git credential approve / reject` with an 8 s helper take 8.1 s; Git has no
  limit. Decision: pumped waits; 30 s limit for non-interactive calls; approve / reject end only
  on Cancel (a helper killed while storing may leave its lock file).

## 457 documents corrected (Q8 b)

`contracts/askpass-channel.md` (F2), `contracts/credential-store.md` (entropy UTF-16LE bytes of
the text, the description "Tandem Commander Git Client credentials", the lock file instead of the
SRW lock + mutex, the portable name), `research.md` F2 / R11 annotated.
