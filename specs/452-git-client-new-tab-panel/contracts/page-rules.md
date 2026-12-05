# Contract - src/common/salgitpage.h (452)

Header-only, no Windows types beyond `<vector>` / standard types; namespace-free `SalGit*`
functions like the other `salgit*.h`. Tested in `src/saltests/git452_tests.inc`.

```cpp
// strip <-> tabs (the page sits before tab index pagePos)
int  SalGitStripCount(int tabs, bool page);
int  SalGitStripToTab(int strip, int tabs, bool page, int pagePos);   // -1 = the page, -2 = out of range
int  SalGitTabToStrip(int tab, int tabs, bool page, int pagePos);     // -2 = out of range
int  SalGitPageStrip(int tabs, bool page, int pagePos);               // the page's strip index, -1 none
int  SalGitPagePosAfterClose(int pagePos, int closedTab);             // a tab before the page closed -> pos-1
int  SalGitClampPagePos(int pagePos, int tabs);                       // 0..tabs

// where a repository opened by a request goes
enum CSalGitPlace { sgplNone /* a restore of a repository open already */, sgplActivateOpen, sgplActivateOpenClosePage,
                    sgplReplacePage, sgplAppendActivate, sgplAppendQuiet };
CSalGitPlace SalGitPagePlace(int openIndex /* -1 none */, unsigned requestSerial, bool pageExists,
                             unsigned pageSerial, bool interactive, bool somethingActive);

// what a not-a-repository result does
enum CSalGitNotRepo { sgnrSilent, sgnrThisPage, sgnrShowPage };
CSalGitNotRepo SalGitNotRepoAction(bool restore, unsigned requestSerial, bool pageExists, unsigned pageSerial);

// the strip item active after the page closes: a tab index, or -1 = the empty window
int SalGitPageCloseTarget(int prevTabIndex /* -1 gone */, int pagePos, int tabs);

// Ctrl+Tab / Ctrl+Shift+Tab over the strip; returns the strip index to activate (-1: none)
int SalGitStripCycle(int activeStrip, int stripCount, bool back);

// the panel item focused after recent item 'index' (0-based among the recent items) is removed;
// returns a recent index, or -1 = focus the last action
int SalGitFocusAfterRemove(int index, int recentBefore);
```

## Cases the tests must cover

- mapping: no page; page at 0, middle, end; out of range both ways; round trip for every index
  of 0..5 tabs and every page position.
- close before / at / after the page; clamp.
- placement: open elsewhere from the page (same serial -> close page), from another route
  (serial 0 -> activate only), from a stale serial (page replaced since) -> activate only;
  replace for a matching serial; stale serial / no page -> append; restore (not interactive)
  with nothing active -> activate, with a repository active -> quiet, with the page active
  (somethingActive true) -> quiet.
- not a repository: restore -> silent; matching serial -> this page; serial 0 / stale /
  no page -> show page.
- close target: previous exists; previous gone -> the tab at pagePos; pagePos == tabs -> last;
  no tabs -> -1.
- cycle: forward / back wrap, single item, no items.
- focus after remove: middle, last of several, only one.
