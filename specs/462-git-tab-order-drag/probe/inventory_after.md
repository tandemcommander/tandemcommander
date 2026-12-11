# Feature 452 - inventory of the Git Client's offered items

Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of `probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; the results are in `result_light.txt` / `result_dark.txt`.

**Result: PASS** - 143 offered commands, 56 shown shortcuts, 1 hint references, 2 help checks, 3 Plugins menu items.

## 1. Every offered command has a handler

| Command | Id | Offered by | First place | Handler | Result |
|---|---|---|---|---|---|
| `CM_NEWTAB` | 40001 | accelerator, menu bar | gcchrome.cpp:653 | gccommands.cpp:1316 case | PASS |
| `CM_OPENREPO` | 40002 | accelerator, menu bar | gcchrome.cpp:654 | gccommands.cpp:1322 case | PASS |
| `CM_CLONE` | 40003 | menu bar | gcchrome.cpp:658 | gccommands.cpp:1341 case | PASS |
| `CM_INIT` | 40004 | menu bar | gcchrome.cpp:659 | gccommands.cpp:1345 case | PASS |
| `CM_CLOSETAB` | 40005 | accelerator, context / popup menu, menu bar | gcchrome.cpp:661 | gccommands.cpp:1353 case | PASS |
| `CM_CLOSEWND` | 40006 | menu bar | gcchrome.cpp:662 | gccommands.cpp:1359 case | PASS |
| `CM_RECENT0` | 40100 | id range menu (Recent / remotes / ...) | gcchrome.cpp:820 | gccommands.cpp:1278 range | PASS |
| `CM_W_RECENT0` | 40120 | start panel recent item (range) | gcchrome.cpp:1143 | gcchrome.cpp:898 range | PASS |
| `CM_UNDO` | 40200 | accelerator, menu bar | gcchrome.cpp:665 | gccommands.cpp:1364 case | PASS |
| `CM_COPY` | 40201 | accelerator, context / popup menu, menu bar | gcchrome.cpp:667 | gccommands.cpp:1367 case | PASS |
| `CM_SELECTALL` | 40202 | menu bar | gcchrome.cpp:668 | gccommands.cpp:1401 case | PASS |
| `CM_FIND` | 40203 | accelerator, band / bar control, menu bar | gcchrome.cpp:670 | gccommands.cpp:1418 case | PASS |
| `CM_OPTIONS` | 40204 | menu bar | gcchrome.cpp:672 | gccommands.cpp:1425 case | PASS |
| `CM_FILESTATUS` | 40300 | accelerator, band / bar control, context / popup menu, menu bar | gcchrome.cpp:675 | gcchrome.cpp:426 case | PASS |
| `CM_HISTORY` | 40301 | accelerator, band / bar control, menu bar | gcchrome.cpp:676 | gcchrome.cpp:428 case | PASS |
| `CM_REFRESH` | 40302 | accelerator, context / popup menu, menu bar, message banner button, toolbar button | gcchrome.cpp:678 | gcchrome.cpp:149 case | PASS |
| `CM_SHOWREMOTES` | 40303 | band / bar control, context / popup menu, menu bar | gcchrome.cpp:682 | gcchrome.cpp:430 case | PASS |
| `CM_DATEORDER` | 40304 | context / popup menu, menu bar | gcchrome.cpp:685 | gcchrome.cpp:434 case | PASS |
| `CM_ANCESTORORDER` | 40305 | context / popup menu, menu bar | gcchrome.cpp:686 | gcchrome.cpp:436 case | PASS |
| `CM_FIRSTPARENT` | 40306 | context / popup menu, menu bar | gcchrome.cpp:687 | gcchrome.cpp:438 case | PASS |
| `CM_SHOWTAGS` | 40307 | context / popup menu, menu bar | gcchrome.cpp:683 | gcchrome.cpp:432 case | PASS |
| `CM_SIDEBAR` | 40308 | menu bar | gcchrome.cpp:689 | gcchrome.cpp:417 case | PASS |
| `CM_TBLABELS` | 40309 | context / popup menu, menu bar | gcchrome.cpp:690 | gcchrome.cpp:419 case | PASS |
| `CM_COMMANDLOG` | 40310 | menu bar | gcchrome.cpp:692 | gccommands.cpp:1504 case | PASS |
| `CM_ALLBRANCHES` | 40311 | context / popup menu, menu bar | gcchrome.cpp:680 | gcchrome.cpp:440 case | PASS |
| `CM_CURRENTBRANCH` | 40312 | context / popup menu, menu bar | gcchrome.cpp:681 | gcchrome.cpp:442 case | PASS |
| `CM_REMOTESTATUS` | 40400 | accelerator, menu bar | gcchrome.cpp:696 | gccommands.cpp:1994 case | PASS |
| `CM_FETCH` | 40401 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:697 | gcchrome.cpp:131 case | PASS |
| `CM_PULL` | 40402 | accelerator, menu bar, toolbar button | gcchrome.cpp:698 | gcchrome.cpp:125 case | PASS |
| `CM_PUSH` | 40403 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:699 | gcchrome.cpp:128 case | PASS |
| `CM_BRANCH` | 40404 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:702 | gcchrome.cpp:134 case | PASS |
| `CM_MERGE` | 40405 | accelerator, menu bar, toolbar button | gcchrome.cpp:703 | gcchrome.cpp:137 case | PASS |
| `CM_REBASE` | 40406 | menu bar | gcchrome.cpp:704 | gccommands.cpp:2281 case | PASS |
| `CM_TAG` | 40407 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:705 | gcchrome.cpp:146 case | PASS |
| `CM_STASH` | 40408 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:706 | gcchrome.cpp:140 case | PASS |
| `CM_RESET` | 40409 | menu bar | gcchrome.cpp:707 | gccommands.cpp:2588 case | PASS |
| `CM_OPTIMIZE` | 40410 | menu bar | gcchrome.cpp:722 | gccommands.cpp:1990 case | PASS |
| `CM_REPOSETTINGS` | 40411 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:724 | gcchrome.cpp:155 case | PASS |
| `CM_SHOWINPANEL` | 40412 | context / popup menu, menu bar, toolbar button | gcchrome.cpp:726 | gccommands.cpp:1957 case | PASS |
| `CM_EXPLORER` | 40413 | context / popup menu, menu bar | gcchrome.cpp:727 | gccommands.cpp:1960 case | PASS |
| `CM_TERMINAL` | 40414 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:728 | gcchrome.cpp:152 case | PASS |
| `CM_CHECKOUT` | 40415 | accelerator, menu bar | gcchrome.cpp:701 | gccommands.cpp:2119 case | PASS |
| `CM_LFS_TRACK` | 40416 | menu bar | gcchrome.cpp:710 | gccommands.cpp:3402 case | PASS |
| `CM_LFS_UNTRACK` | 40417 | menu bar | gcchrome.cpp:711 | gccommands.cpp:3403 case | PASS |
| `CM_LFS_FETCH` | 40418 | menu bar | gcchrome.cpp:713 | gccommands.cpp:3411 case | PASS |
| `CM_LFS_PULL` | 40419 | menu bar | gcchrome.cpp:714 | gccommands.cpp:3414 case | PASS |
| `CM_LFS_CHECKOUT` | 40420 | menu bar | gcchrome.cpp:715 | gccommands.cpp:3434 case | PASS |
| `CM_LFS_PRUNE` | 40421 | menu bar | gcchrome.cpp:716 | gccommands.cpp:3437 case | PASS |
| `CM_LFS_INSTALLREPO` | 40422 | menu bar | gcchrome.cpp:718 | gccommands.cpp:3441 case | PASS |
| `CM_LFS_INSTALLUSER` | 40423 | menu bar | gcchrome.cpp:719 | gccommands.cpp:3448 case | PASS |
| `CM_COMMIT` | 40500 | accelerator, band / bar control, menu bar, toolbar button | gcchrome.cpp:731 | gcchrome.cpp:122 case | PASS |
| `CM_STAGEALLCOMMIT` | 40501 | accelerator, menu bar | gcchrome.cpp:732 | gccommands.cpp:2794 case | PASS |
| `CM_STAGE` | 40502 | accelerator, context / popup menu, menu bar | gcchrome.cpp:734 | gccommands.cpp:2799 case | PASS |
| `CM_UNSTAGE` | 40503 | accelerator, context / popup menu, menu bar | gcchrome.cpp:735 | gccommands.cpp:2891 case | PASS |
| `CM_DISCARD` | 40504 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:738 | gcchrome.cpp:143 case | PASS |
| `CM_SHOWDIFF` | 40505 | accelerator, context / popup menu, menu bar | gcchrome.cpp:741 | gccommands.cpp:3125 case | PASS |
| `CM_VIEWFILE` | 40506 | accelerator, context / popup menu, menu bar | gcchrome.cpp:742 | gccommands.cpp:3135 case | PASS |
| `CM_EDITFILE` | 40507 | accelerator, context / popup menu, menu bar | gcchrome.cpp:743 | gccommands.cpp:3136 case | PASS |
| `CM_CONTINUE` | 40508 | menu bar, message banner button | gcchrome.cpp:755 | gccommands.cpp:3191 case | PASS |
| `CM_ABORT` | 40509 | menu bar, message banner button | gcchrome.cpp:757 | gccommands.cpp:3246 case | PASS |
| `CM_SKIP` | 40510 | menu bar, message banner button | gcchrome.cpp:756 | gccommands.cpp:3247 case | PASS |
| `CM_USEMINE` | 40511 | context / popup menu, menu bar | gcchrome.cpp:746 | gccommands.cpp:3272 case | PASS |
| `CM_USETHEIRS` | 40512 | context / popup menu, menu bar | gcchrome.cpp:747 | gccommands.cpp:3273 case | PASS |
| `CM_MERGETOOL` | 40513 | context / popup menu, menu bar | gcchrome.cpp:749 | gccommands.cpp:3308 case | PASS |
| `CM_RESOLVE_FC` | 40514 | context / popup menu, menu bar | gcchrome.cpp:750 | gccommands.cpp:3370 case | PASS |
| `CM_MARKRESOLVED` | 40515 | context / popup menu, menu bar | gcchrome.cpp:752 | gccommands.cpp:2801 case | PASS |
| `CM_MARKUNRESOLVED` | 40516 | menu bar | gcchrome.cpp:753 | gccommands.cpp:3295 case | PASS |
| `CM_REMOVE` | 40517 | accelerator, context / popup menu, menu bar | gcchrome.cpp:739 | gccommands.cpp:3053 case | PASS |
| `CM_IGNORE` | 40518 | context / popup menu, menu bar | gcchrome.cpp:759 | gccommands.cpp:3099 case | PASS |
| `CM_STOPTRACKING` | 40519 | context / popup menu, menu bar | gcchrome.cpp:760 | gccommands.cpp:3082 case | PASS |
| `CM_COPYPATH` | 40520 | context / popup menu, menu bar | gcchrome.cpp:761 | gccommands.cpp:3172 case | PASS |
| `CM_STAGEALL` | 40521 | menu bar | gcchrome.cpp:736 | gccommands.cpp:2906 case | PASS |
| `CM_UNSTAGEALL` | 40522 | menu bar | gcchrome.cpp:737 | gccommands.cpp:2917 case | PASS |
| `CM_LFS_TRACKFILE` | 40523 | context / popup menu | gcviews.cpp:1670 | gccommands.cpp:2800 case | PASS |
| `CM_DETECTGIT` | 40600 | menu bar | gcchrome.cpp:764 | gccommands.cpp:1509 case | PASS |
| `CM_GITDOCS` | 40602 | menu bar | gcchrome.cpp:770 | gccommands.cpp:1624 case | PASS |
| `CM_LFSDOCS` | 40603 | menu bar | gcchrome.cpp:771 | gccommands.cpp:1625 case | PASS |
| `CM_ABOUT` | 40604 | menu bar | gcchrome.cpp:773 | gccommands.cpp:1632 case | PASS |
| `CM_COPYSHA` | 40700 | context / popup menu | gcviews.cpp:1390 | gccommands.cpp:2758 case | PASS |
| `CM_COPYMESSAGE` | 40701 | context / popup menu | gcviews.cpp:1391 | gccommands.cpp:2759 case | PASS |
| `CM_CHECKOUTCOMMIT` | 40702 | context / popup menu | gcviews.cpp:1378 | gccommands.cpp:2185 case | PASS |
| `CM_BRANCHHERE` | 40703 | context / popup menu | gcviews.cpp:1380 | gccommands.cpp:2095 case | PASS |
| `CM_TAGHERE` | 40704 | context / popup menu | gcviews.cpp:1381 | gccommands.cpp:2310 case | PASS |
| `CM_MERGEINTO` | 40705 | context / popup menu | gcviews.cpp:894 | gccommands.cpp:2239 case | PASS |
| `CM_REBASEONTO` | 40706 | context / popup menu | gcviews.cpp:895 | gccommands.cpp:2282 case | PASS |
| `CM_CHERRYPICK` | 40707 | context / popup menu | gcviews.cpp:1386 | gccommands.cpp:2668 case | PASS |
| `CM_RESETTO` | 40708 | context / popup menu | gcviews.cpp:1388 | gccommands.cpp:2589 case | PASS |
| `CM_REVERT` | 40709 | context / popup menu | gcviews.cpp:1387 | gccommands.cpp:2709 case | PASS |
| `CM_RENAMEBRANCH` | 40710 | context / popup menu | gcviews.cpp:903 | gccommands.cpp:2433 case | PASS |
| `CM_DELETEBRANCH` | 40711 | context / popup menu | gcviews.cpp:904 | gccommands.cpp:2443 case | PASS |
| `CM_DELETETAG` | 40712 | context / popup menu | gcviews.cpp:933 | gccommands.cpp:2504 case | PASS |
| `CM_PUSHTAG` | 40713 | context / popup menu | gcviews.cpp:931 | gccommands.cpp:2542 case | PASS |
| `CM_STASHAPPLY` | 40714 | context / popup menu | gcviews.cpp:939 | gccommands.cpp:2381 case | PASS |
| `CM_STASHPOP` | 40715 | context / popup menu | gcviews.cpp:940 | gccommands.cpp:2382 case | PASS |
| `CM_STASHDROP` | 40716 | context / popup menu | gcviews.cpp:942 | gccommands.cpp:2402 case | PASS |
| `CM_TRACKREMOTE` | 40717 | context / popup menu | gcviews.cpp:901 | gccommands.cpp:2227 case | PASS |
| `CM_CHECKOUTREMOTE` | 40718 | context / popup menu | gcviews.cpp:918 | gccommands.cpp:2205 case | PASS |
| `CM_DELETEREMOTEBRANCH` | 40719 | context / popup menu | gcviews.cpp:922 | gccommands.cpp:2550 case | PASS |
| `CM_SHOWCHANGES` | 40720 | context / popup menu | gcviews.cpp:1375 | gccommands.cpp:2786 case | PASS |
| `CM_CHECKOUTREF` | 40721 | context / popup menu | gcviews.cpp:890 | gccommands.cpp:2131 case | PASS |
| `CM_OPENCONTAINING` | 40722 | message banner button | gcframe.cpp:2828 | gccommands.cpp:1971 case | PASS |
| `CM_NAV_PARENT` | 40800 | accelerator | gcframe.cpp:894 | gccommands.cpp:1901 case | PASS |
| `CM_NAV_CHILD` | 40801 | accelerator | gcframe.cpp:895 | gccommands.cpp:1902 case | PASS |
| `CM_NAV_BACK` | 40802 | accelerator | gcframe.cpp:896 | gccommands.cpp:1924 case | PASS |
| `CM_NAV_FORWARD` | 40803 | accelerator | gcframe.cpp:897 | gccommands.cpp:1934 case | PASS |
| `CM_NEXTTAB` | 40804 | accelerator | gcframe.cpp:890 | gccommands.cpp:1615 case | PASS |
| `CM_PREVTAB` | 40805 | accelerator | gcframe.cpp:891 | gccommands.cpp:1616 case | PASS |
| `CM_NEXTPANE` | 40806 | accelerator | gcframe.cpp:901 | gccommands.cpp:1944 case | PASS |
| `CM_PREVPANE` | 40807 | accelerator | gcframe.cpp:902 | gccommands.cpp:1945 case | PASS |
| `CM_ESCAPE` | 40808 | accelerator | gcframe.cpp:903 | gccommands.cpp:1585 case | PASS |
| `CM_FOCUSCOMMIT` | 40809 | accelerator | gcframe.cpp:864 | gccommands.cpp:1948 case | PASS |
| `CM_MOVETABLEFT` | 40811 | accelerator, context / popup menu | gcframe.cpp:2345 | gccommands.cpp:1607 case | PASS |
| `CM_MOVETABRIGHT` | 40812 | accelerator, context / popup menu | gcframe.cpp:2346 | gccommands.cpp:1608 case | PASS |
| `CM_B_DISMISS` | 41000 | band / bar control | gcframe.cpp:2884 | gccommands.cpp:1644 case | PASS |
| `CM_B_CREATEBRANCH` | 41001 | message banner button | gcframe.cpp:2801 | gccommands.cpp:1693 case | PASS |
| `CM_B_OPTIMIZE` | 41002 | message banner button | gcframe.cpp:2847 | gccommands.cpp:1697 case | PASS |
| `CM_B_DETAILS` | 41003 | band / bar control | gcprogress.cpp:2492 | gccommands.cpp:1532 case | PASS |
| `CM_B_COPYERROR` | 41004 | band / bar control | gcprogress.cpp:2506 | gccommands.cpp:1569 case | PASS |
| `CM_B_CANCEL` | 41005 | band / bar control | gcprogress.cpp:2481 | gccommands.cpp:1575 case | PASS |
| `CM_B_CLOSEPANEL` | 41006 | band / bar control | gcprogress.cpp:2514 | gccommands.cpp:1584 case | PASS |
| `CM_B_SHOWONLY` | 41007 | band / bar control | gcchrome.cpp:280 | gccommands.cpp:1700 case | PASS |
| `CM_B_AMEND` | 41009 | band / bar control | gcchrome.cpp:313 | gccommands.cpp:1745 case | PASS |
| `CM_B_PUSHAFTER` | 41010 | band / bar control | gcchrome.cpp:320 | gccommands.cpp:1785 case | PASS |
| `CM_B_COMMITOPTS` | 41011 | band / bar control | gcchrome.cpp:328 | gccommands.cpp:1791 case | PASS |
| `CM_B_IDENTITY` | 41012 | band / bar control | gcchrome.cpp:298 | gccommands.cpp:1852 case | PASS |
| `CM_B_LOADMORE` | 41013 | band / bar control | gcframe.cpp:2685 | gccommands.cpp:1856 case | PASS |
| `CM_B_BRANCHSCOPE` | 41014 | band / bar control | gcviews.cpp:1419 | gccommands.cpp:1717 case | PASS |
| `CM_B_ORDER` | 41015 | band / bar control | gcviews.cpp:1430 | gccommands.cpp:1729 case | PASS |
| `CM_B_WELCOME_OPEN` | 41016 | start panel item | gcchrome.cpp:1125 | gccommands.cpp:1323 case | PASS |
| `CM_B_WELCOME_CLONE` | 41017 | start panel item | gcchrome.cpp:1126 | gccommands.cpp:1342 case | PASS |
| `CM_B_WELCOME_INIT` | 41018 | start panel item | gcchrome.cpp:1127 | gccommands.cpp:1346 case | PASS |
| `CM_B_STAGEALL_S` | 41019 | list header button | gcchrome.cpp:231 | gccommands.cpp:1859 case | PASS |
| `CM_B_STAGESEL_S` | 41020 | list header button | gcchrome.cpp:231 | gccommands.cpp:1865 case | PASS |
| `CM_B_UNSTAGEALL_S` | 41021 | list header button | gcchrome.cpp:230 | gccommands.cpp:1862 case | PASS |
| `CM_B_UNSTAGESEL_S` | 41022 | list header button | gcchrome.cpp:230 | gccommands.cpp:1872 case | PASS |
| `CM_B_STOPREADS` | 41025 | message banner button | gcframe.cpp:2767 | gccommands.cpp:1682 case | PASS |
| `CM_B_TRUST` | 41026 | message banner button | gcframe.cpp:2821 | gccommands.cpp:1649 case | PASS |
| `CM_TB_MORE` | 41027 | toolbar overflow button | gcchrome.cpp:82 | gccommands.cpp:1882 case | PASS |
| `CM_TB_HIDE` | 41029 | context / popup menu | gcchrome.cpp:952 | gcchrome.cpp:770 compare | PASS |
| `CM_TB_SHOWALL` | 41030 | context / popup menu | gcchrome.cpp:953 | gcchrome.cpp:781 compare | PASS |
| `CM_PROGRESS_SHOW` | 41032 | menu bar | gcchrome.cpp:693 | gccommands.cpp:1580 case | PASS |
| `CM_W_REMOVERECENT` | 41033 | context / popup menu | gcchrome.cpp:1328 | gcchrome.cpp:1143 compare | PASS |
| `CM_SIGNIN` | 41034 | menu bar, message banner button | gcchrome.cpp:723 | gccommands.cpp:1978 case | PASS |

## 2. Every shown shortcut is the command's key

| String | Shortcut | Command | Item | Result | How |
|---|---|---|---|---|---|
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | context / popup menu | PASS | accelerator gcframe.cpp:870 |
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | menu bar | PASS | accelerator gcframe.cpp:870 |
| `IDS_M_CHECKOUT` | Ctrl+Shift+U | `CM_CHECKOUT` | menu bar | PASS | accelerator gcframe.cpp:875 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:889 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:889 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | menu bar | PASS | accelerator gcframe.cpp:889 |
| `IDS_M_CLOSEWND` | Alt+F4 | `CM_CLOSEWND` | menu bar | PASS | Windows closes the window (WM_CLOSE); the item sends the same command |
| `IDS_M_COMMIT` | Ctrl+Shift+C | `CM_COMMIT` | menu bar | PASS | CM_FOCUSCOMMIT: the 449 contract (ui-layout.md keys: "Commit (focus the commit box)") |
| `IDS_M_COPY` | Ctrl+C | `CM_COPY` | menu bar | PASS | accelerator gcframe.cpp:899 |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | menu bar | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | context / popup menu | PASS | accelerator gcframe.cpp:883 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | menu bar | PASS | accelerator gcframe.cpp:883 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:869 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:869 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | menu bar | PASS | accelerator gcframe.cpp:869 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | context / popup menu | PASS | accelerator gcframe.cpp:862 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | menu bar | PASS | accelerator gcframe.cpp:862 |
| `IDS_M_FIND` | Ctrl+J | `CM_FIND` | menu bar | PASS | accelerator gcframe.cpp:898 |
| `IDS_M_HISTORY` | Ctrl+2 | `CM_HISTORY` | menu bar | PASS | accelerator gcframe.cpp:863 |
| `IDS_M_MERGE` | Ctrl+Shift+M | `CM_MERGE` | menu bar | PASS | accelerator gcframe.cpp:871 |
| `IDS_M_MOVETABLEFT` | Ctrl+Shift+PgUp | `CM_MOVETABLEFT` | context / popup menu | PASS | accelerator gcframe.cpp:892 |
| `IDS_M_MOVETABRIGHT` | Ctrl+Shift+PgDn | `CM_MOVETABRIGHT` | context / popup menu | PASS | accelerator gcframe.cpp:893 |
| `IDS_M_NEWTAB` | Ctrl+T | `CM_NEWTAB` | menu bar | PASS | accelerator gcframe.cpp:888 |
| `IDS_M_OPENREPO` | Ctrl+Shift+O | `CM_OPENREPO` | menu bar | PASS | accelerator gcframe.cpp:887 |
| `IDS_M_PULL` | Ctrl+Shift+L | `CM_PULL` | menu bar | PASS | accelerator gcframe.cpp:867 |
| `IDS_M_PUSH` | Ctrl+Shift+P | `CM_PUSH` | menu bar | PASS | accelerator gcframe.cpp:868 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | context / popup menu | PASS | accelerator gcframe.cpp:861 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | menu bar | PASS | accelerator gcframe.cpp:861 |
| `IDS_M_REMOTESTATUS` | Shift+Alt+R | `CM_REMOTESTATUS` | menu bar | PASS | accelerator gcframe.cpp:886 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | context / popup menu | PASS | accelerator gcframe.cpp:884 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | menu bar | PASS | accelerator gcframe.cpp:884 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:876 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:876 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | menu bar | PASS | accelerator gcframe.cpp:876 |
| `IDS_M_SELECTALL` | Ctrl+A | `CM_SELECTALL` | menu bar | PASS | the lists' and edits' own key (gcviews.cpp list key handling) |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | context / popup menu | PASS | accelerator gcframe.cpp:881 |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | menu bar | PASS | accelerator gcframe.cpp:881 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | context / popup menu | PASS | accelerator gcframe.cpp:877 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | menu bar | PASS | accelerator gcframe.cpp:877 |
| `IDS_M_STAGEALLCOMMIT` | Ctrl+Shift+Enter | `CM_STAGEALLCOMMIT` | menu bar | PASS | accelerator gcframe.cpp:866 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:873 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:873 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | menu bar | PASS | accelerator gcframe.cpp:873 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | context / popup menu | PASS | accelerator gcframe.cpp:872 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | menu bar | PASS | accelerator gcframe.cpp:872 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | context / popup menu | PASS | accelerator gcframe.cpp:885 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | menu bar | PASS | accelerator gcframe.cpp:885 |
| `IDS_M_UNDO` | Ctrl+Z | `CM_UNDO` | menu bar | PASS | accelerator gcframe.cpp:900 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | context / popup menu | PASS | accelerator gcframe.cpp:879 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | menu bar | PASS | accelerator gcframe.cpp:879 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | context / popup menu | PASS | accelerator gcframe.cpp:882 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | menu bar | PASS | accelerator gcframe.cpp:882 |

## 3. Hint texts name what exists

| String | Names | Exists as | Result |
|---|---|---|---|
| `IDS_L_NEWTAB_HINT` | Ctrl+Shift+G | the main window's hot key of Plugins > Git Client > Open Git Window (gitclient.cpp) | PASS |

## 4. No help of the Git Client

| Where | Text | Note | Result |
|---|---|---|---|
| `IDS_M_HELP` | &Help | not about a help file | PASS |
| `gitclient.cpp HelpForMenuItem` | returns FALSE (no help of its own) | Plugins > Git Client items in the help mode | PASS |

## 5. Plugins > Git Client (main window)

| Item | Hot key | Command | Handler | Result |
|---|---|---|---|---|
| Open &Repository... | 0 | `GC_MENUCMD_OPENNEW` | ExecuteMenuItem case | PASS |
| &Clone... | 0 | `GC_MENUCMD_CLONE` | ExecuteMenuItem case | PASS |
| &Initialize Repository... | 0 | `GC_MENUCMD_INIT` | ExecuteMenuItem case | PASS |

## Ids not offered by an item (sent by code, or reserved)

`CM_COPYFILES`, `CM_HELP`, `CM_HELPF1`, `CM_B_FIRST`, `CM_B_SORT`, `CM_B_LFSINSTALL`, `CM_B_RELOAD`, `CM_TB_SETTINGS`, `CM_B_SHOWMSG`
