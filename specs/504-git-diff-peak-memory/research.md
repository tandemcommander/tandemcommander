# Research - 504

## R1 The cause (measured)

- Decision: the command log's excerpt (`SalGitLogExcerpt`, 458 review round 2, commit 1ffac1b9) reads
  a line without an end within the 32 MiB the diff window keeps whole and redacts it.
- Evidence: the plug-in of each commit built in a scratch worktree, swapped into a copy of the program,
  the P8 row of the 455 fixture (one line of 85 MB per version): f3e29b76 +63 MB, 665bd81c +70 MB,
  1ffac1b9 +198 MB, e95fa774 +230 MB, 4a437cd9 +262 MB, 249e9dcc +262 MB. The same change as 1.7 million
  short lines grows 86 MB at HEAD (the excerpt stops at the first line end after 1 MiB). One `git diff`
  run in both (wrapper log) - no repeated read.
- Alternatives considered: a repeated diff read (refuted: one run logged); the diff window's 32 MiB
  bound (unchanged since 455).

## R2 The bound

- Decision: `SalGitExcerptEnd(text, limit)`: the whole text when it is no longer than limit + 1 MiB
  (as before); else the first line end in [limit + 1 MiB, limit + 2 MiB) (as before when there is
  one); else, when the text ends before limit + 2 MiB, the whole text (as before); else the end of the
  last line that ends before limit + 1 MiB (0 when none) - the long line is left out whole.
- Rationale: identical output for every text with a line end in reach (every stderr: GcRun keeps at
  most 1 MiB); never a cut through a line (458 V2-4: a cut through an address leaves its token's start);
  security before readability (458): over-hiding one huge line of the log is the accepted cost.
- Alternatives: cut inside the long line at the bound (rejected - can leave a token's start);
  redact the long line in pieces (rejected - more code, an address may span the piece boundary).

## R3 The failed-run message

- Decision: `SalGitRunMessage` reads its stdout and stderr through the same bound with the message's
  64 KiB limit; its cut flags are set when the bound cut.
- Rationale: the same whole-text redaction - a failed run with hundreds of MB of output (OutLimit
  256 MiB) costs several times that; the message shows at most the start 64 KiB anyway. Finding of the
  same cause, severity 4 (rule 11: fixed here).

## R4 The copy in GcRunRaw

- Decision: the log reads `r.Out` itself unless the run is a configuration read (`SalGitClassifyConfigArgs`);
  only then the redacted listing is made (as before).
- Rationale: `GcConfigLogOut` returned a copy of the whole output (up to 256 MiB) for every other run.

## R5 Measuring the bound in saltests

- Decision: in Debug, the CRT debug heap's high-water mark (`_CrtMemCheckpoint`, `lHighWaterCount`)
  around the excerpt of a 32 MiB line; a positive control in the same test redacts the 32 MiB whole and
  must show a high growth (proves the measurement can fail).
- Alternatives: `PeakWorkingSetSize` (rejected: monotonic over the whole saltests run - a vacuous pass).
