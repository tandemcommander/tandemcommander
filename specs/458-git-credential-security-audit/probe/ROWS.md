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
