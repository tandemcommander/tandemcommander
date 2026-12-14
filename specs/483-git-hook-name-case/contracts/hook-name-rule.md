# Contract - the hook-name rule (feature 483)

`bool SalGitIsHookFile(const std::string& name)` in `src/common/salgitrules.h`:

1. `n` = `name` with `A`-`Z` folded to `a`-`z` (`SalGitLower`; bytes >= 0x80 unchanged).
2. `n` ends with `.sample` → `false`.
3. `stem` = `n` up to its first `.` (whole `n` without a dot).
4. `true` exactly when `stem` is one of Git's hook names (the existing list, unchanged).

The callers keep pushing `"hook:" + name` with the name as given (on disk).

`SalGitIsProgramKey`: the exact key list additionally holds `merge.guitool`, `diff.guitool`,
`mergetool.guidefault` (keys are compared after `SalGitLower`).

| Name | Before | After |
|---|---|---|
| `post-checkout` | hook | hook |
| `Post-Checkout` | not | hook |
| `PRE-COMMIT.EXE`, `Pre-Commit.Exe` | not | hook |
| `pre-commit.exe` | hook | hook |
| `pre-commit.sample` | not | not |
| `pre-commit.SAMPLE`, `POST-CHECKOUT.Sample` | hook | not |
| `README`, `notes.txt` | not | not |
| `poſt-checkout` (U+017F), `commıt-msg` (U+0131) | not | not |
