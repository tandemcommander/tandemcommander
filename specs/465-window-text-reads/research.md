# Research - 465-window-text-reads

## R1 What the A window-text read does under each code page

Decision: take feature 464's measured table (`specs/464-shell-menu-utf8-labels/evidence/api-truth-table.md`,
section 4) as the truth: under 65001 a W window read with the A API into a buffer too small for the
UTF-8 form converts the first `cchMax-1` UTF-16 units, copies the whole characters that fit into
`cchMax` bytes, writes the NUL only if a byte is left, and returns the byte length of what it
converted (larger than the buffer). Under 1250 it gives `cchMax-1` bytes + NUL.
Rationale: measured on this machine with eleven manifests. Re-measured here only through the
product (probe rows) and through `saltests` against a real EDIT window.
Alternatives: none.

## R2 Wide read + conversion instead of terminating the A read afterwards

Decision: read the wide text and convert it (`WideCharToMultiByte(cp, 0, ...)`), cutting at a whole
character when it does not fit.
Rationale: forcing `buf[size-1] = 0` after an A read can split a UTF-8 or DBCS character and still
leaves a silently cut text; the return value of the A read is unusable. The wide read also tells
whether the text was whole, which the refusal needs.
Alternatives: `GetWindowTextLengthA` first (measured by 464: exact under 65001, but a race and still
an A read); rejected.

## R3 The same bytes as before for every text that fitted

Decision: flags 0 in `WideCharToMultiByte` (best-fit as the A thunk). Checked by `saltests` against a
real EDIT window under the process code page (1250 on the build machine, 65001 in a manifest copy).
Rationale: the Master Password and code-page settings must stay byte-identical (constitution II).

## R4 Master Password length

Decision: code-page bytes, at most 127 (the A read with `SAL_AES_MAX_PWD_LENGTH` = 128 gave at most
127; `VerifyForeignMasterPassword` / `DecryptWithMasterPassword` / the settings import already use
127). New passwords over 127 bytes are refused; entered ones are cut at a whole character to 127 bytes
(what the A read gave whenever it terminated), so no working password is lost.
Alternatives: UTF-8 bytes (breaks every verifier with a non-ASCII password under 1250); refuse
entered passwords too (locks out users whose earlier version cut the same text).

## R5 Out of scope

`selfextr` (not built here, no `.sfx` ships - feature 379), `src/setup` and `src/translator` (built only
in the *Utils* configuration, not shipped), plug-ins off in `plugins.cfg`, third-party code
(`7zip/7za`, `portables/wtl`): listed in `fix-log.md` only.
