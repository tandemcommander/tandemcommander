# Research - 467 Master Password letters

## R1 Refuse, or take the password whole in a new scheme

- Decision: refuse a new password that the system code page cannot keep exactly.
- Rationale: the key and the 42-byte verifier are derived from the code-page bytes since Open
  Salamander. Taking UTF-8 bytes needs a stored scheme version, a migration on the first correct entry
  and a rule for older Tandem Commander versions reading a newer configuration - a change of what is
  stored and how credentials are protected (stop-rules §1 *Stored data*, maintainer-owned). The item's
  *Expected* names the refusal as an accepted outcome.
- Alternatives: UTF-8 with a verifier version (maintainer-owned, not done); a silent warning only (the
  weak password would still be stored - rejected).

## R2 What "kept" means

- Decision: `WideCharToMultiByte(cp, 0, …)` (the same call `SalWToCpBuf` and every entry read use),
  then `MultiByteToWideChar(cp, 0, …)`; kept = the result equals the typed text unit for unit.
- Rationale: catches both the default character `?` and best-fit replacements (`ā` -> `a` under 1250)
  in one rule, works for single-byte, double-byte (932) and UTF-8 (65001: a lone surrogate becomes
  U+FFFD and is refused). `WC_NO_BEST_FIT_CHARS` + `lpUsedDefaultChar` is not allowed with CP_UTF8 and
  would need two code paths.
- Alternatives: `lpUsedDefaultChar` only (misses best fit); a per-character table (code-page specific).

## R3 Entered passwords

- Decision: unchanged (`ReadMasterPasswordField`, 465). A Master Password stored by an earlier version
  from `Пароль1` holds the bytes of `??????1`; typing `Пароль1` still gives those bytes and matches.
- Consequence: an existing lossy password stays as weak as it was (spec *Assumptions*).

## R4 Confirmation compare

- Decision: compare the two fields' wide texts (`SalWindowTextWAlloc`), wiped after use.
- Rationale: the code-page forms of `Пароль1` and `Парель1` are equal; the wide texts are not.

## R5 String id

- Decision: `IDS_MASTERPASSWORD_NOTKEPT` = 13912, a free slot of the bundle 869 (13904-13919) that
  already holds `IDS_MASTERPASSWORD_TOOLONG` (rule 084: free slots of an existing bundle).
