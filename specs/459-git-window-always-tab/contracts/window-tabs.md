# Contract: the pure rules (src/common/salgitpage.h) — changes of feature 459

Amends `specs/452-git-client-new-tab-panel/contracts/page-rules.md`. Plug-in internal; no plug-in
API.

```text
// where the repository of a request goes
//   tabs: the repository tabs now; pageHasFolder: the page shows a folder line
// new: a page that is the only tab (pageExists && tabs == 0) is the window's empty state -
//   an interactive request takes its place; a restore takes it only when it has no folder line
CSalGitPlace SalGitPagePlace(int openIndex, unsigned requestSerial, bool pageExists, unsigned pageSerial,
                             bool interactive, bool somethingActive, int tabs, bool pageHasFolder);

// "+", File > New Tab and Ctrl+T: on unless the page is the active tab
bool SalGitNewTabOn(bool pageActive);

// unchanged; -1 now means: no tab remains - the window closes (no empty window)
int SalGitPageCloseTarget(int prevTabIndex, int pagePos, int tabs);
```

Every 452 case with `tabs >= 1` keeps its result.
