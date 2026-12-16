# Contract - the excerpt bound (internal rule, `src/common/salgitcred.h`)

Not a plug-in interface; a pure rule shared by the Git Client and saltests.

`size_t SalGitExcerptEnd(const std::string& text, size_t limit)` returns `end` (`end <= text.size()`):

| Text | `end` |
|---|---|
| `text.size() <= limit + SALGIT_EXCERPT_AHEAD` | `text.size()` |
| a CR or LF at `i` in `[limit + AHEAD, min(size, limit + AHEAD + SALGIT_EXCERPT_LINE_MAX))` | the first such `i` |
| none, and `text.size() <= limit + AHEAD + LINE_MAX` | `text.size()` |
| none, the text goes on past `limit + AHEAD + LINE_MAX` | one past the last CR / LF before `limit + AHEAD`, or 0 |

Invariants: `end <= limit + AHEAD + LINE_MAX`; the first three rows are what `SalGitLogExcerpt` read
before 504; the fourth never ends inside a line.

`SalGitLogExcerpt(text, limit, cut)` = the 458 rule applied to `text.substr(0, end)`, cut when
`cut || end < text.size()`.

`SalGitRunMessage(err, out, secret, errCut, outCut)`: `err` and `out` are each first taken through
`SalGitExcerptEnd(.., 64 KiB)`; a shortened one counts as cut.
