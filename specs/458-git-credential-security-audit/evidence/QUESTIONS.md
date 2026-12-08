# Open design questions of the audit run (feature 458)

The maintainer is AFK and asked that a separate agent analyse each question and decide by best
judgment for them. Their instruction: maximum stability and security of the Git Client; every defect
found that concerns the Git Client is FIXED in this run (none left in the backlog); no new
functionality, no extension of the project - only defects and logic errors of the design and
their fixes. Findings: FINDINGS.md in this folder (ids R1-1 .. R8-8).

Q1. R3-5 (redirect target's 401 makes Git send `erase` for the redirecting remote, the plug-in marks
    the stored entry refused). Reviewer: Git's own behaviour, refused is gentler than wincred's delete;
    no fix recommended. Fix it, or record as "not a defect"?

Q2. R1-2 pipe-instance squatting. Options: (A) mandatory integrity label at the server's own level
    (closes the lower-IL / elevated-TC case) + correct the F2 claim in contract and research;
    (B) A + a mutual proof before any secret byte: the askpass sends a random nonce first, the server
    answers HMAC-SHA256(token, nonce) and only then the askpass sends its token and request (closes
    same-IL squatting too; protocol change in tcgitaskpass.exe and gccred.cpp, which ship together).
    Which? (Same-IL malware is outside the stated threat model, but the maintainer wants maximum
    security; B is a protocol change - is it "new functionality"?)

Q3. R2-2 portable edition, a domain/Entra account used on two computers: the SID-only file name
    makes the computers set each other's store aside. Options: (A) per-computer file name
    `credentials-<SID>-<machine hash>.dat` with a one-time adoption of the old SID-only file when it
    decrypts here; (B) keep the name, but never set aside / replace a store that fails to decrypt
    with a DPAPI "wrong key / other machine" error - show it as "made on another computer" and keep
    a separate per-computer file only when the user starts a new one; (C) only document it.
    Which? (PRIVACY.md must be updated in the same change in A/B.)

Q4. R3-4 a server answering 403 to the stored password: the background fetch sends it again every
    interval (lock-out risk). Fix: after a background run whose failure is "refused", stop background
    fetches of that tab until a foreground network run or a sign-in succeeds. Accept that behaviour
    change? Alternative: mark the stored entry refused on a 403 in the background.

Q5. R8-2 vs R5-2: a cancelled / refused SSH question must end ssh (else empty passwords = lock-outs),
    but killing the whole job in a write step (one-command pull, LFS smudge during checkout) leaves
    index.lock and a half checkout. Proposed: for a write-class run end only the asking ssh process
    (the askpass client's parent process, verified to be in the run's job); for https in a write run
    answer "no" and let Git fail cleanly; for network-class runs keep terminating the job. Accept?

Q6. R7-2 the sign-in question is modal only to its owner; proposal: make it thread-modal (disable
    every enabled top-level window of the Git window's thread during the question, re-enable after).
    Accept, or only disable the Git window in addition to the owner?

Q7. Existing open Git Client backlog items that are security/stability defects and were NOT found
    by this audit (already in the backlog before this run):
    `git-client-trust-value-is-a-32-bit-hash-and-a-hook-is` (severity 4, security: trust value
    forgeable, hook compared by size+time), `git-client-a-held-question-dropped-at-a-tab-close-leaves-a`,
    `git-client-ownership-question-and-unload-still-wait-on-git`,
    `git-client-review-round-4-leftovers-cut-output-temp-copies`,
    `git-client-undo-of-a-discard-or-a-reset-during-a-conflict`.
    The maintainer said "no defects end up in the backlog, all will be fixed if they concern the Git
    client" - does that pull these existing items into this run, or does it cover only what this
    audit finds? (Read their desc.md files under D:\Projects\tandemcommander\backlog\items\.)

Q8. R6-1 GcU8/GcW conversion buffers: wipe always (tiny cost for every conversion in the plug-in) or
    add secret-only variants used for the secret fields? And R2-9 / R1-2: the 457 contracts and
    research claims that are wrong - correct the 457 documents in place, or record the correction
    only in 458's documents?

Q9. Anything in FINDINGS.md you consider NOT a defect (should be recorded as refuted / by design
    rather than changed), or whose proposed fix is wrong / too large / is new functionality?
