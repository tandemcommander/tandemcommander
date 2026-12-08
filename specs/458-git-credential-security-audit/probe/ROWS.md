# GUI probe rows of feature 458 (run serially at the end, hidden desktop)

Each row: id, setup, action, expected before / after. Groups append their rows.

## G1 (pure rules; the plug-in's use of them)

- **G1-R3-1** setup: a repository whose remote names the default port explicitly,
  `http://127.0.0.1:80/x.git` (the R3 `srv.py` 401 server on port 80), the Git Client's store mode. action: Fetch, answer the password question with
  *Remember* ticked. before: the question shows the "not one of this repository's servers" warning
  and nothing is remembered; after: no warning, the store holds an entry for host `127.0.0.1:80`,
  the next fetch asks nothing.
- **G1-R3-2** setup: remote `https://User%40Corp.com@<host>/x.git`. action: Sign In dialog, select
  the remote. before: *Stored for* / *Enter Password* name the user `User%40Corp.com`; after:
  `User@Corp.com`, and *Remove* removes the entry Git's request finds.
- **G1-R4-10** setup: `git config remote.bad.url "https://example.com/a%0Ab.git"`. action: Sign In
  dialog, select `bad`. before: the details describe it as an http remote and *Enter Password*
  fails with "A user name cannot contain a line break..."; after: the details show
  `IDS_SI_BADURL` ("This remote's address contains a line break or another control character...")
  and the buttons are disabled.
- **G1-R5-5** setup: remote `ssh://git@127.0.0.1:2222/x.git` against `evidence/R5/sshsrv.py`
  (unknown host key). action: Fetch, look at the host key question. before: the question carries
  the "not one of this repository's servers" warning for `[127.0.0.1]:2222`; after: no warning.

## G4 (process, SSH, the one refusal)

The seam (`g4/`) measured these on the plug-in's own run code; the rows check the same in the
program with the real dialog. SSH rows use `evidence/R5/sshsrv.py` (127.0.0.1, password auth,
user `alice`) with its host key in the probe's private `known_hosts`.

- **G4-R8-2** setup: an LFS repository whose `lfs.url` is `ssh://alice@127.0.0.1:<port>/repo.git`
  and whose origin has a new LFS file (`g4/fixture.sh` t4). action: Pull, *Cancel* the password
  question. before: one question, the pull's job ended, `.git/index.lock` left behind; after: one
  question (not one per LFS object), no `index.lock`, the next switch works, the server logged no
  empty password.
- **G4-R5-1** setup: a blobless clone (`--filter=blob:none`) whose origin is the SSH server.
  action: Checkout of a branch whose blobs are missing, *Cancel* the question. before: no question
  shown (the step had no session), the server logged 6 empty passwords; after: one question with no
  "not one of this repository's servers" warning, 0 empty passwords, no `index.lock`.
- **G4-R5-2** setup: the blobless clone with `git config core.sshCommand ssh`. action: wait for a
  background fetch (or trigger it by focus). before: 6 empty passwords per background fetch; after:
  0, the band shows the background sign-in note.
- **G4-R5-5** setup: `~/.ssh/config` of the probe's private HOME with `Host g4alias` /
  `HostName 127.0.0.1` / `Port <port>`, origin `g4alias:repo.git`. action: Fetch, look at the
  question. before: the "not one of this repository's servers" warning; after: no warning.
- **G4-R5-6** setup: a merge conflict and a merge tool configured (`merge.tool`). action: start the
  merge tool from the Git window. before: the tool's Git ran with `SSH_ASKPASS_REQUIRE=force`,
  `LC_ALL=C`; after: the tool starts in the user's language environment (an editor tool shows its
  normal texts), nothing forced.
- **G4-https-bg** setup: an https remote on a local 401 server. action: wait for a background
  fetch. expected (regression of the one refusal): the band's note names the server (Git's "could
  not read Username for '...'" message is still there - an https refusal without the user is a
  "no" only).

## G2 (the askpass channel)

The channel itself was measured on the plug-in's own server code (`chan458/`, `results.log`); the
rows check what only the running program shows.

- **G2-R5-4** setup: a repository whose `core.sshCommand` is a script that starts
  `"$SSH_ASKPASS" "Confirm user presence for key ED25519-SK SHA256:probe"` in the background, sleeps 3 s,
  ends that askpass process (as ssh ends a FIDO key's notice once the key is touched), sleeps 2 s
  and exits 0. action: Fetch from the Git window. before: the question dialog (with an answer field)
  stays open after the askpass ended, until the fetch ends or the user closes it - and its Cancel
  then ended the fetch; after: the dialog closes by itself within about 0.5 s of the askpass's end,
  the fetch is not ended (exit 0), no failure band.
- **G2-R1-2 NEEDS PERSON** (an elevated program; the probe cannot elevate) setup: Tandem Commander
  started *as administrator*, a Git window open, a fetch with a question pending (an https remote on
  the R4 401 server). action: from a normal (not elevated) shell, list `\\.\pipe\` for
  `TandemGitClient-*` and run `r1.exe squat <that name>` (built from `evidence/R1/r1.cpp`) (an extra instance of the pipe).
  before: `squat: extra instance CREATED` (the askpass could then talk to the squatter: its F2 check
  names the pipe's creator, not the instance); after: `squat: extra instance REFUSED, error 5` (the
  pipe carries the elevated program's High label, NW). Also `r1.exe stall <name> 45 r` from that shell:
  refused, error 5.
- **G2-R7-3** (Debug build, DebugView or a debugger attached) setup: a fetch that asks (the 401
  server), the question queued while a menu of the Git window is open. action: close the Git
  window from the taskbar while the menu is open, then unload the plug-in (exit Tandem Commander).
  before / after: no "Git Client: sign-in requests still alive at unload" line in the debug output
  after (the seam `chan458 purge` measured the leak before: requests-alive=1).
