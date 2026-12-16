# Research - 507 push tags (lightweight too)

All measurements with Git 2.51.1.windows.1 on scratch repositories `C:\tcx_m` (a bare remote and a
clone), 2026-12-16, at `d0e6fec0`.

## R1 Which tags does `--follow-tags` push

- Decision: drop `--follow-tags` for a push with a local branch; name the tags explicitly.
- Rationale: measured - a lightweight tag `lw1` and an annotated `an1` on `main`, branch up to date:
  `git push --progress --follow-tags --end-of-options origin refs/heads/main:refs/heads/main` pushed
  only `an1` (`* [new tag] an1 -> an1`, exit 0); `lw1` stayed local. Git's documentation: only
  annotated tags missing on the remote and pointing at commits reachable from the pushed refs.
- Alternatives: `--tags` (pushes every local tag, unrelated ones leak - the item forbids it);
  `push.followTags` config (same rule as the option).

## R2 Choosing the tags

- Decision: `git for-each-ref --merged=refs/heads/<branch> --format=%(refname) refs/tags/`, read on the
  worker right before the push (the push step's `Prepare`).
- Rationale: measured - it lists the lightweight and annotated tags on `main` and a nested tag of a
  tag (`nested` -> `an1` -> commit), not a tag of a commit of another branch (`other1`) and not a tag
  of a tree (`treetag`). Reading it in `Prepare` uses the repository as it is when the push starts
  (a tag made while the dialog was open counts).
- Alternatives: reading on the UI thread when the dialog closes (stale by the start of the job;
  a window-thread Git call - rule 455 P7).

## R3 What the remote already has

- Decision: let the same push decide - every chosen tag is named; no `ls-remote`, no dry run.
- Rationale: measured - an explicit `refs/tags/an1` the remote has with the same object is neither
  sent nor listed (exit 0); one the remote has for another object gives
  ` ! [rejected]        clash2 -> clash2 (already exists)`, `hint: Updates were rejected because the
  tag already exists in the remote.`, exit 1, while the other refs of the push are updated. One
  connection: one sign-in, one progress, one cancel.
- Alternatives: `git ls-remote --tags <remote>` first (a second connection and a second sign-in in
  the Prepare, which has no sign-in session); `git push --dry-run` (the same, twice the time).

## R4 The command-line limit

- Decision: the explicit refspecs when their length fits a budget of 24,000 characters; otherwise
  the glob `refs/tags/*:refs/tags/*` with a negative refspec `^refs/tags/<name>` for every local tag
  not chosen, when that fits; otherwise refuse before sending with `IDS_E_PUSHTAGSTOOMANY`.
- Rationale: `CreateProcessW` takes at most 32,767 characters; the rest of a Git Client command line
  (the program path, `GcFullArgs`' `-c` options, the remote and the branch) stays well under 8,000.
  A refspec's cost is counted conservatively from its UTF-8 bytes (>= its UTF-16 length) + 1 for the
  space + the quoting `SalGitQuoteArg` would add (a tag name cannot hold a space or a tab; a `"`
  is allowed and escaped). Measured: `git push ... origin refs/heads/main:refs/heads/main
  'refs/tags/*:refs/tags/*' '^refs/tags/other1' '^refs/tags/treetag' '^refs/tags/clash2'` pushed
  exactly `clash` and `lw2` (exit 0). Negative refspecs exist since Git 2.29 (plug-in floor 2.41).
  The exclusion form has a window of milliseconds between the listing and the push in which a new
  unrelated tag would be pushed along (spec Assumptions); the explicit form has none.
- Alternatives: several pushes (several connections, sign-ins and steps); refusing at once (a
  regression for a repository with many release tags that `--follow-tags` served).

## R5 Naming the pushed tags

- Decision: the push's own status lines ` * [new tag]         <src> -> <dst>` (Git's form at a
  line's start on stderr) give the names; a run that pushed any keeps its progress window
  (`SalGitSuccessKept` with "has something to read") and the note `IDS_PW_TAGSPUSHED` names up to ten,
  `IDS_PW_TAGSMORE` counts the rest.
- Rationale: the window is where a success with something to read stays (461 FR-004 / FR-007); the
  generic "The remote or a hook sent a message" note would be wrong for it, so the note is its own.
- Alternatives: a message box (modal after every tag push); the status bar's 4-second note (gone
  before it is read).

## R6 The refused tag's headline

- Decision: `SalGitFailureHeadline` gets the kind `sgfTagExists` (Text = the tag) for a
  ` ! [rejected] ... (already exists)` line, used only when no other rejected line is there
  (a branch's non-fast-forward or stale lease keeps its headline and question - spec FR-007a).
  `SalGitPushRejectedBehind` is unchanged: a tag clash alone is not "behind" (no Pull / Force Push
  question) - checked by saltests.
- Alternatives: Git's line as the headline (already the case - technical; the item asks for user
  terms).
