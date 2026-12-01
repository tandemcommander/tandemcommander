# Contract - `src/common/salenvdiff.h` (feature 445)

Header-only; needs `<windows.h>`, `<vector>`, `<string>`, `<algorithm>`. No side effects (no environment
API inside), so `saltests` checks it.

| Function | Contract |
|---|---|
| `int SalEnvNameCompare(const std::wstring& a, const std::wstring& b)` | <0 / 0 / >0 by `CompareStringOrdinal(..., TRUE)` - the system's rule for environment names; a total order |
| `void SalEnvParseBlock(const WCHAR* block, std::vector<SalEnvEntry>& out)` | `out` = the entries of a double-NUL-terminated block (`GetEnvironmentStringsW` form), skipping entries that start with `=`; name = text before the first `=` after unit 0, value = the rest (an entry without `=` has an empty value); exact UTF-16 copies; sorted by `SalEnvNameCompare` (stable). `block == NULL` -> empty |
| `int SalEnvFind(const std::vector<SalEnvEntry>& sorted, const std::wstring& name)` | index of an entry equal to `name` by `SalEnvNameCompare`, else -1; finds every present name |
| `void SalEnvLauncherOnly(const std::vector<SalEnvEntry>& before, const std::vector<SalEnvEntry>& after, std::vector<SalEnvEntry>& out)` | `out` = the entries of `before` whose name is absent from `after` (both sorted), with their exact names and values, in `before`'s order. A name present in both is not in `out` (the regenerated value wins); entries only in `after` are ignored (nothing is deleted) |

Callers: `src/salamdr7.cpp` (`CEnvVariables`, `InitEnvironmentVariablesDifferences`,
`RegenEnvironmentVariables`) only.
