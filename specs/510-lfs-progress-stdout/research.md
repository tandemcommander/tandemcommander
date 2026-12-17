# Research - 510

## R1 Which streams carry Git LFS's meter (measured at 6e655f1c)

Git 2.51.1.windows.1, git-lfs 3.7.1, `GIT_LFS_FORCE_PROGRESS=1`, a local bare remote with three
5 MB LFS files, stdout and stderr redirected to separate files:

| Command | stdout | stderr |
|---|---|---|
| `git lfs fetch` | `Downloading LFS objects:   0% (0/1), 0 B \| 0 B/s<pad>\r ... 100% (3/3), 0 B \| 0 B/s<pad>\r` | `Fetching reference refs/heads/main` |
| `git lfs checkout` | `Checking out LFS objects:   0% (0/1), 0 B \| 0 B/s<pad>\rChecking out LFS objects: 100% (3/3), 15 MB \| 0 B/s, done.\n` | empty |
| `git push` (LFS pre-push hook) | `Uploading LFS objects:   0% (0/1), 0 B \| 0 B/s<pad>\r ... 100% (3/3), 0 B \| 0 B/s, done.\n` | empty (with `-q`) |
| `git lfs prune` | `3 local objects, 3 retained, done.` (not a meter) | empty |
| `git clone` (smudge) | empty | `Cloning into 'dst2'...`, `done.` |

- Decision: the meter is read from stdout too.
- Rationale: every measured LFS meter is on stdout; the push route (pre-push hook) as well - so a
  rule limited to `git lfs ...` commands would miss the push.

## R2 Which stdout lines may become the status

- Decision: Git's exact progress form (`SalGitLineIsGitProgress`, 458 round 16) **and** an LFS meter
  phase (`Downloading LFS objects`, `Uploading LFS objects`, `Checking out LFS objects`) **and** no
  `remote: ` prefix.
- Rationale: stdout of other commands is free data (a commit subject "Fix: 12" has the exact form
  "<Name>: <n>"); limiting by phase keeps such data out of the status. The exact form keeps the
  458 guarantee (no free text, so no secret).
- Alternatives considered: (a) by command (`git lfs` steps only) - misses the push's upload meter;
  (b) any exact-form line on stdout - a command's own output could become a phase shown as printed.

## R3 The new phase

- Decision: `sgphLfsCheckout`, appended before `sgphCount` (no other phase's value moves), text
  `IDS_PW_PH_LFSCHECKOUT` = "Checking out Git LFS files" (id 2196, free slot of bundle 137 with
  2192 - 2195; rule 084). Not an ordered pack phase: the bar restarts at 0 % for it
  (`CSalGitBarPace`, 503) and fills by its percent.

## R4 The bar with an LFS phase from stdout

`GcRunPace` feeds `r.Bar.Feed(s.Current, s.Line.Phase, s.Line.Server, pct, ...)` from the snapshot
whatever stream set the line: an LFS phase is not ordered, so the step's first LFS line starts the
activity at 0 % and the percent drives it (whole bar). Covered by a saltests check.

## R5 Slowing the download for the probe

- Decision: a custom standalone transfer agent of Git LFS (`lfs.standalonetransferagent`,
  `lfs.customtransfer.<name>.path/args`, a Python script) in the fixture repository; it copies each
  object from the bare remote's `lfs/objects` with a delay and reports progress. Local only.
- Alternatives: a local HTTP LFS server (more code, a port); a big file on the file URL (too fast
  to be seen reliably).
