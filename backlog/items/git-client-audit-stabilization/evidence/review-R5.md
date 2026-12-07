# R5 UI / text rules - report (verbatim essentials)

F1 sev8 CONFIRMED: follow-ups of a finished job act on the ACTIVE tab, not the job's tab.
Where: gccommands.cpp:1010-1061 GcPushAfter (Pull button, Force Push); 657-711 GcPullAfter (Merge/Rebase re-run pull; Cancel pops stash); 2206-2229 CM_DELETEBRANCH branch -D follow-up; 403-418 commit+push.
GcRunJob always starts in f->Repo() (gcops.h:74). After runs when worker ends (gcops.cpp:688-722) whatever tab is active. Follow-ups check only TabById(id)!=nullptr then: Pull posts WM_COMMAND CM_PULL (active tab); GcForcePush(f,rp,r) builds lease from tab A then GcSimpleJob->GcRunJob(f) runs push --force-with-lease=<rb>:<A oid> in tab B (confirmed: remote overwritten, c1 lost); GcPullAfter Merge/Rebase GcRunPull(f,rp) runs in B; Cancel stash pop in B (A's stash never popped; Active==-1 -> GcRunJob false silently, changes stay in stash); commit+push silently dropped if tab switched (repo==Repo() check). Only GcCheckoutJob After guards repo != f->Repo(). Diff window ApplySel activates own tab first (correct pattern).
Fix: GcRunJob takes target tab/id; or follow-ups ActivateTab(id) and refuse if f->Repo()->Id != id; Pull from rejection bound to id.
Test: probe two clones of one bare remote + slow transport; push in A, switch to B, Force Push / Pull -> B and remote unchanged.

F2 sev5: File Status selection kept by row index across list rebuild. gcwidgets.cpp:436-451 CGcList::Reset keeps Sel indices < count; gcframe.cpp:1037-1101 RebuildStatusLists (called each status refresh gcframe.cpp:729 and tab switch 1323); ActivateTab clears only History selection. Space/Stage/Stop Tracking (question shows only count IDS_Q_STOPTRACKING)/Ignore (re-reads Selected() after modal dialog) act on wrong files. Context menu: OnCommand re-reads Selected() after GcTrackMenu while refreshes dispatched in menu loop.
Fix: save selected+focused paths (kind, staged) before clearing, restore by path after sort; clear on ActivateTab.

F3 sev5 PLAUSIBLE: diff windows stay enabled while main window shows modal question (CGcForm::Show disables only main window); gcdiffwnd.cpp:739-745 ApplySel -> Frame->ActivateTab switches tab under a pending command (CM_DISCARD gccommands.cpp:2607-2708 and other ask-then-GcRunJob(this)). Then AbsPath resolves vs B, recycles B's same-named untracked files, git restore in B.
Fix: diff window refuses actions while GcModalDepth>0; commands keep acting on captured repo.

F4 sev3: CM_CHECKOUT -> CM_CHECKOUTREF (gccommands.cpp:1917-1949) handles only refs/heads|remotes|tags; typed SHA/name silently nothing (picker gcdialogs.cpp:976 accepts free text). CM_REBASE (2045-2051) enabled on detached HEAD, returns silently at HeadBranch.empty().
Fix: checkout else -> IDS_Q_DETACH question + switch --detach --end-of-options <text>; or message. Rebase: disable when HeadBranch empty or explain.

F5 sev2: ShellExecuteW without CGcModalScope: gccommands.cpp:1451 (CM_GITDOCS/CM_LFSDOCS), 1779 (CM_EXPLORER), gcdialogs.cpp:577 SHFileOperationW (cancelled clone removal). Frame can be destroyed inside; OnCommand CCtxReset touches F->CtxRef after. Fix: CGcModalScope like GcRecycle.

F6 sev1: gcdiffwnd.cpp:269 SetWindowTextW title -> SplSetWindowTitleW.

Sound: fixed buffers, no A APIs/CP_ACP, titles, New Tab page Active==-1 gating, accelerators/edit fields, CloseTab refuses busy tab, GcValidRefName + --end-of-options, commit message cases, Discard question+snapshot+recycle per volume, GDI balance, SalGitDiffTooLarge.
