# Feature 452 - inventory of the Git Client's offered items

Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of `probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; the results are in `result_light.txt` / `result_dark.txt`.

**Result: PASS** - 142 offered commands, 54 shown shortcuts, 1 hint references, 2 help checks, 3 Plugins menu items.

## 1. Every offered command has a handler

| Command | Id | Offered by | First place | Handler | Result |
|---|---|---|---|---|---|
| `CM_NEWTAB` | 40001 | accelerator, menu bar | gcchrome.cpp:643 | gccommands.cpp:1298 case | PASS |
| `CM_OPENREPO` | 40002 | accelerator, menu bar | gcchrome.cpp:644 | gccommands.cpp:1304 case | PASS |
| `CM_CLONE` | 40003 | menu bar | gcchrome.cpp:648 | gccommands.cpp:1323 case | PASS |
| `CM_INIT` | 40004 | menu bar | gcchrome.cpp:649 | gccommands.cpp:1327 case | PASS |
| `CM_CLOSETAB` | 40005 | accelerator, context / popup menu, menu bar | gcchrome.cpp:651 | gccommands.cpp:1335 case | PASS |
| `CM_CLOSEWND` | 40006 | menu bar | gcchrome.cpp:652 | gccommands.cpp:1341 case | PASS |
| `CM_RECENT0` | 40100 | id range menu (Recent / remotes / ...) | gcchrome.cpp:810 | gccommands.cpp:1268 range | PASS |
| `CM_W_RECENT0` | 40120 | start panel recent item (range) | gcchrome.cpp:1133 | gcchrome.cpp:898 range | PASS |
| `CM_UNDO` | 40200 | accelerator, menu bar | gcchrome.cpp:655 | gccommands.cpp:1346 case | PASS |
| `CM_COPY` | 40201 | accelerator, context / popup menu, menu bar | gcchrome.cpp:657 | gccommands.cpp:1349 case | PASS |
| `CM_SELECTALL` | 40202 | menu bar | gcchrome.cpp:658 | gccommands.cpp:1383 case | PASS |
| `CM_FIND` | 40203 | accelerator, band / bar control, menu bar | gcchrome.cpp:660 | gccommands.cpp:1400 case | PASS |
| `CM_OPTIONS` | 40204 | menu bar | gcchrome.cpp:662 | gccommands.cpp:1407 case | PASS |
| `CM_FILESTATUS` | 40300 | accelerator, band / bar control, context / popup menu, menu bar | gcchrome.cpp:665 | gcchrome.cpp:426 case | PASS |
| `CM_HISTORY` | 40301 | accelerator, band / bar control, menu bar | gcchrome.cpp:666 | gcchrome.cpp:428 case | PASS |
| `CM_REFRESH` | 40302 | accelerator, context / popup menu, menu bar, message banner button, toolbar button | gcchrome.cpp:668 | gcchrome.cpp:149 case | PASS |
| `CM_SHOWREMOTES` | 40303 | band / bar control, context / popup menu, menu bar | gcchrome.cpp:672 | gcchrome.cpp:430 case | PASS |
| `CM_DATEORDER` | 40304 | context / popup menu, menu bar | gcchrome.cpp:675 | gcchrome.cpp:434 case | PASS |
| `CM_ANCESTORORDER` | 40305 | context / popup menu, menu bar | gcchrome.cpp:676 | gcchrome.cpp:436 case | PASS |
| `CM_FIRSTPARENT` | 40306 | context / popup menu, menu bar | gcchrome.cpp:677 | gcchrome.cpp:438 case | PASS |
| `CM_SHOWTAGS` | 40307 | context / popup menu, menu bar | gcchrome.cpp:673 | gcchrome.cpp:432 case | PASS |
| `CM_SIDEBAR` | 40308 | menu bar | gcchrome.cpp:679 | gcchrome.cpp:417 case | PASS |
| `CM_TBLABELS` | 40309 | context / popup menu, menu bar | gcchrome.cpp:680 | gcchrome.cpp:419 case | PASS |
| `CM_COMMANDLOG` | 40310 | menu bar | gcchrome.cpp:682 | gccommands.cpp:1486 case | PASS |
| `CM_ALLBRANCHES` | 40311 | context / popup menu, menu bar | gcchrome.cpp:670 | gcchrome.cpp:440 case | PASS |
| `CM_CURRENTBRANCH` | 40312 | context / popup menu, menu bar | gcchrome.cpp:671 | gcchrome.cpp:442 case | PASS |
| `CM_REMOTESTATUS` | 40400 | accelerator, menu bar | gcchrome.cpp:686 | gccommands.cpp:1969 case | PASS |
| `CM_FETCH` | 40401 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:687 | gcchrome.cpp:131 case | PASS |
| `CM_PULL` | 40402 | accelerator, menu bar, toolbar button | gcchrome.cpp:688 | gcchrome.cpp:125 case | PASS |
| `CM_PUSH` | 40403 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:689 | gcchrome.cpp:128 case | PASS |
| `CM_BRANCH` | 40404 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:692 | gcchrome.cpp:134 case | PASS |
| `CM_MERGE` | 40405 | accelerator, menu bar, toolbar button | gcchrome.cpp:693 | gcchrome.cpp:137 case | PASS |
| `CM_REBASE` | 40406 | menu bar | gcchrome.cpp:694 | gccommands.cpp:2256 case | PASS |
| `CM_TAG` | 40407 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:695 | gcchrome.cpp:146 case | PASS |
| `CM_STASH` | 40408 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:696 | gcchrome.cpp:140 case | PASS |
| `CM_RESET` | 40409 | menu bar | gcchrome.cpp:697 | gccommands.cpp:2563 case | PASS |
| `CM_OPTIMIZE` | 40410 | menu bar | gcchrome.cpp:712 | gccommands.cpp:1965 case | PASS |
| `CM_REPOSETTINGS` | 40411 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:714 | gcchrome.cpp:155 case | PASS |
| `CM_SHOWINPANEL` | 40412 | context / popup menu, menu bar, toolbar button | gcchrome.cpp:716 | gccommands.cpp:1932 case | PASS |
| `CM_EXPLORER` | 40413 | context / popup menu, menu bar | gcchrome.cpp:717 | gccommands.cpp:1935 case | PASS |
| `CM_TERMINAL` | 40414 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:718 | gcchrome.cpp:152 case | PASS |
| `CM_CHECKOUT` | 40415 | accelerator, menu bar | gcchrome.cpp:691 | gccommands.cpp:2094 case | PASS |
| `CM_LFS_TRACK` | 40416 | menu bar | gcchrome.cpp:700 | gccommands.cpp:3377 case | PASS |
| `CM_LFS_UNTRACK` | 40417 | menu bar | gcchrome.cpp:701 | gccommands.cpp:3378 case | PASS |
| `CM_LFS_FETCH` | 40418 | menu bar | gcchrome.cpp:703 | gccommands.cpp:3386 case | PASS |
| `CM_LFS_PULL` | 40419 | menu bar | gcchrome.cpp:704 | gccommands.cpp:3389 case | PASS |
| `CM_LFS_CHECKOUT` | 40420 | menu bar | gcchrome.cpp:705 | gccommands.cpp:3409 case | PASS |
| `CM_LFS_PRUNE` | 40421 | menu bar | gcchrome.cpp:706 | gccommands.cpp:3412 case | PASS |
| `CM_LFS_INSTALLREPO` | 40422 | menu bar | gcchrome.cpp:708 | gccommands.cpp:3416 case | PASS |
| `CM_LFS_INSTALLUSER` | 40423 | menu bar | gcchrome.cpp:709 | gccommands.cpp:3423 case | PASS |
| `CM_COMMIT` | 40500 | accelerator, band / bar control, menu bar, toolbar button | gcchrome.cpp:721 | gcchrome.cpp:122 case | PASS |
| `CM_STAGEALLCOMMIT` | 40501 | accelerator, menu bar | gcchrome.cpp:722 | gccommands.cpp:2769 case | PASS |
| `CM_STAGE` | 40502 | accelerator, context / popup menu, menu bar | gcchrome.cpp:724 | gccommands.cpp:2774 case | PASS |
| `CM_UNSTAGE` | 40503 | accelerator, context / popup menu, menu bar | gcchrome.cpp:725 | gccommands.cpp:2866 case | PASS |
| `CM_DISCARD` | 40504 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:728 | gcchrome.cpp:143 case | PASS |
| `CM_SHOWDIFF` | 40505 | accelerator, context / popup menu, menu bar | gcchrome.cpp:731 | gccommands.cpp:3100 case | PASS |
| `CM_VIEWFILE` | 40506 | accelerator, context / popup menu, menu bar | gcchrome.cpp:732 | gccommands.cpp:3110 case | PASS |
| `CM_EDITFILE` | 40507 | accelerator, context / popup menu, menu bar | gcchrome.cpp:733 | gccommands.cpp:3111 case | PASS |
| `CM_CONTINUE` | 40508 | menu bar, message banner button | gcchrome.cpp:745 | gccommands.cpp:3166 case | PASS |
| `CM_ABORT` | 40509 | menu bar, message banner button | gcchrome.cpp:747 | gccommands.cpp:3221 case | PASS |
| `CM_SKIP` | 40510 | menu bar, message banner button | gcchrome.cpp:746 | gccommands.cpp:3222 case | PASS |
| `CM_USEMINE` | 40511 | context / popup menu, menu bar | gcchrome.cpp:736 | gccommands.cpp:3247 case | PASS |
| `CM_USETHEIRS` | 40512 | context / popup menu, menu bar | gcchrome.cpp:737 | gccommands.cpp:3248 case | PASS |
| `CM_MERGETOOL` | 40513 | context / popup menu, menu bar | gcchrome.cpp:739 | gccommands.cpp:3283 case | PASS |
| `CM_RESOLVE_FC` | 40514 | context / popup menu, menu bar | gcchrome.cpp:740 | gccommands.cpp:3345 case | PASS |
| `CM_MARKRESOLVED` | 40515 | context / popup menu, menu bar | gcchrome.cpp:742 | gccommands.cpp:2776 case | PASS |
| `CM_MARKUNRESOLVED` | 40516 | menu bar | gcchrome.cpp:743 | gccommands.cpp:3270 case | PASS |
| `CM_REMOVE` | 40517 | accelerator, context / popup menu, menu bar | gcchrome.cpp:729 | gccommands.cpp:3028 case | PASS |
| `CM_IGNORE` | 40518 | context / popup menu, menu bar | gcchrome.cpp:749 | gccommands.cpp:3074 case | PASS |
| `CM_STOPTRACKING` | 40519 | context / popup menu, menu bar | gcchrome.cpp:750 | gccommands.cpp:3057 case | PASS |
| `CM_COPYPATH` | 40520 | context / popup menu, menu bar | gcchrome.cpp:751 | gccommands.cpp:3147 case | PASS |
| `CM_STAGEALL` | 40521 | menu bar | gcchrome.cpp:726 | gccommands.cpp:2881 case | PASS |
| `CM_UNSTAGEALL` | 40522 | menu bar | gcchrome.cpp:727 | gccommands.cpp:2892 case | PASS |
| `CM_LFS_TRACKFILE` | 40523 | context / popup menu | gcviews.cpp:1609 | gccommands.cpp:2775 case | PASS |
| `CM_DETECTGIT` | 40600 | menu bar | gcchrome.cpp:754 | gccommands.cpp:1491 case | PASS |
| `CM_GITDOCS` | 40602 | menu bar | gcchrome.cpp:760 | gccommands.cpp:1599 case | PASS |
| `CM_LFSDOCS` | 40603 | menu bar | gcchrome.cpp:761 | gccommands.cpp:1600 case | PASS |
| `CM_ABOUT` | 40604 | menu bar | gcchrome.cpp:763 | gccommands.cpp:1607 case | PASS |
| `CM_COPYSHA` | 40700 | context / popup menu | gcviews.cpp:1329 | gccommands.cpp:2733 case | PASS |
| `CM_COPYMESSAGE` | 40701 | context / popup menu | gcviews.cpp:1330 | gccommands.cpp:2734 case | PASS |
| `CM_CHECKOUTCOMMIT` | 40702 | context / popup menu | gcviews.cpp:1317 | gccommands.cpp:2160 case | PASS |
| `CM_BRANCHHERE` | 40703 | context / popup menu | gcviews.cpp:1319 | gccommands.cpp:2070 case | PASS |
| `CM_TAGHERE` | 40704 | context / popup menu | gcviews.cpp:1320 | gccommands.cpp:2285 case | PASS |
| `CM_MERGEINTO` | 40705 | context / popup menu | gcviews.cpp:833 | gccommands.cpp:2214 case | PASS |
| `CM_REBASEONTO` | 40706 | context / popup menu | gcviews.cpp:834 | gccommands.cpp:2257 case | PASS |
| `CM_CHERRYPICK` | 40707 | context / popup menu | gcviews.cpp:1325 | gccommands.cpp:2643 case | PASS |
| `CM_RESETTO` | 40708 | context / popup menu | gcviews.cpp:1327 | gccommands.cpp:2564 case | PASS |
| `CM_REVERT` | 40709 | context / popup menu | gcviews.cpp:1326 | gccommands.cpp:2684 case | PASS |
| `CM_RENAMEBRANCH` | 40710 | context / popup menu | gcviews.cpp:842 | gccommands.cpp:2408 case | PASS |
| `CM_DELETEBRANCH` | 40711 | context / popup menu | gcviews.cpp:843 | gccommands.cpp:2418 case | PASS |
| `CM_DELETETAG` | 40712 | context / popup menu | gcviews.cpp:872 | gccommands.cpp:2479 case | PASS |
| `CM_PUSHTAG` | 40713 | context / popup menu | gcviews.cpp:870 | gccommands.cpp:2517 case | PASS |
| `CM_STASHAPPLY` | 40714 | context / popup menu | gcviews.cpp:878 | gccommands.cpp:2356 case | PASS |
| `CM_STASHPOP` | 40715 | context / popup menu | gcviews.cpp:879 | gccommands.cpp:2357 case | PASS |
| `CM_STASHDROP` | 40716 | context / popup menu | gcviews.cpp:881 | gccommands.cpp:2377 case | PASS |
| `CM_TRACKREMOTE` | 40717 | context / popup menu | gcviews.cpp:840 | gccommands.cpp:2202 case | PASS |
| `CM_CHECKOUTREMOTE` | 40718 | context / popup menu | gcviews.cpp:857 | gccommands.cpp:2180 case | PASS |
| `CM_DELETEREMOTEBRANCH` | 40719 | context / popup menu | gcviews.cpp:861 | gccommands.cpp:2525 case | PASS |
| `CM_SHOWCHANGES` | 40720 | context / popup menu | gcviews.cpp:1314 | gccommands.cpp:2761 case | PASS |
| `CM_CHECKOUTREF` | 40721 | context / popup menu | gcviews.cpp:829 | gccommands.cpp:2106 case | PASS |
| `CM_OPENCONTAINING` | 40722 | message banner button | gcframe.cpp:2652 | gccommands.cpp:1946 case | PASS |
| `CM_NAV_PARENT` | 40800 | accelerator | gcframe.cpp:890 | gccommands.cpp:1876 case | PASS |
| `CM_NAV_CHILD` | 40801 | accelerator | gcframe.cpp:891 | gccommands.cpp:1877 case | PASS |
| `CM_NAV_BACK` | 40802 | accelerator | gcframe.cpp:892 | gccommands.cpp:1899 case | PASS |
| `CM_NAV_FORWARD` | 40803 | accelerator | gcframe.cpp:893 | gccommands.cpp:1909 case | PASS |
| `CM_NEXTTAB` | 40804 | accelerator | gcframe.cpp:888 | gccommands.cpp:1590 case | PASS |
| `CM_PREVTAB` | 40805 | accelerator | gcframe.cpp:889 | gccommands.cpp:1591 case | PASS |
| `CM_NEXTPANE` | 40806 | accelerator | gcframe.cpp:897 | gccommands.cpp:1919 case | PASS |
| `CM_PREVPANE` | 40807 | accelerator | gcframe.cpp:898 | gccommands.cpp:1920 case | PASS |
| `CM_ESCAPE` | 40808 | accelerator | gcframe.cpp:899 | gccommands.cpp:1575 case | PASS |
| `CM_FOCUSCOMMIT` | 40809 | accelerator | gcframe.cpp:862 | gccommands.cpp:1923 case | PASS |
| `CM_B_DISMISS` | 41000 | band / bar control | gcframe.cpp:2708 | gccommands.cpp:1619 case | PASS |
| `CM_B_CREATEBRANCH` | 41001 | message banner button | gcframe.cpp:2625 | gccommands.cpp:1668 case | PASS |
| `CM_B_OPTIMIZE` | 41002 | message banner button | gcframe.cpp:2671 | gccommands.cpp:1672 case | PASS |
| `CM_B_DETAILS` | 41003 | band / bar control | gcprogress.cpp:2490 | gccommands.cpp:1514 case | PASS |
| `CM_B_COPYERROR` | 41004 | band / bar control | gcprogress.cpp:2512 | gccommands.cpp:1551 case | PASS |
| `CM_B_CANCEL` | 41005 | band / bar control | gcprogress.cpp:2479 | gccommands.cpp:1557 case | PASS |
| `CM_B_CLOSEPANEL` | 41006 | band / bar control | gcprogress.cpp:2520 | gccommands.cpp:1574 case | PASS |
| `CM_B_SHOWONLY` | 41007 | band / bar control | gcchrome.cpp:280 | gccommands.cpp:1675 case | PASS |
| `CM_B_AMEND` | 41009 | band / bar control | gcchrome.cpp:313 | gccommands.cpp:1720 case | PASS |
| `CM_B_PUSHAFTER` | 41010 | band / bar control | gcchrome.cpp:320 | gccommands.cpp:1760 case | PASS |
| `CM_B_COMMITOPTS` | 41011 | band / bar control | gcchrome.cpp:328 | gccommands.cpp:1766 case | PASS |
| `CM_B_IDENTITY` | 41012 | band / bar control | gcchrome.cpp:298 | gccommands.cpp:1827 case | PASS |
| `CM_B_LOADMORE` | 41013 | band / bar control | gcframe.cpp:2526 | gccommands.cpp:1831 case | PASS |
| `CM_B_BRANCHSCOPE` | 41014 | band / bar control | gcviews.cpp:1358 | gccommands.cpp:1692 case | PASS |
| `CM_B_ORDER` | 41015 | band / bar control | gcviews.cpp:1369 | gccommands.cpp:1704 case | PASS |
| `CM_B_WELCOME_OPEN` | 41016 | start panel item | gcchrome.cpp:1115 | gccommands.cpp:1305 case | PASS |
| `CM_B_WELCOME_CLONE` | 41017 | start panel item | gcchrome.cpp:1116 | gccommands.cpp:1324 case | PASS |
| `CM_B_WELCOME_INIT` | 41018 | start panel item | gcchrome.cpp:1117 | gccommands.cpp:1328 case | PASS |
| `CM_B_STAGEALL_S` | 41019 | list header button | gcchrome.cpp:231 | gccommands.cpp:1834 case | PASS |
| `CM_B_STAGESEL_S` | 41020 | list header button | gcchrome.cpp:231 | gccommands.cpp:1840 case | PASS |
| `CM_B_UNSTAGEALL_S` | 41021 | list header button | gcchrome.cpp:230 | gccommands.cpp:1837 case | PASS |
| `CM_B_UNSTAGESEL_S` | 41022 | list header button | gcchrome.cpp:230 | gccommands.cpp:1847 case | PASS |
| `CM_B_STOPREADS` | 41025 | message banner button | gcframe.cpp:2591 | gccommands.cpp:1657 case | PASS |
| `CM_B_TRUST` | 41026 | message banner button | gcframe.cpp:2645 | gccommands.cpp:1624 case | PASS |
| `CM_TB_MORE` | 41027 | toolbar overflow button | gcchrome.cpp:82 | gccommands.cpp:1857 case | PASS |
| `CM_TB_HIDE` | 41029 | context / popup menu | gcchrome.cpp:942 | gcchrome.cpp:770 compare | PASS |
| `CM_TB_SHOWALL` | 41030 | context / popup menu | gcchrome.cpp:943 | gcchrome.cpp:781 compare | PASS |
| `CM_B_SHOWMSG` | 41031 | band / bar control | gcprogress.cpp:2499 | gccommands.cpp:1562 case | PASS |
| `CM_PROGRESS_SHOW` | 41032 | menu bar | gcchrome.cpp:683 | gccommands.cpp:1570 case | PASS |
| `CM_W_REMOVERECENT` | 41033 | context / popup menu | gcchrome.cpp:1318 | gcchrome.cpp:1143 compare | PASS |
| `CM_SIGNIN` | 41034 | menu bar, message banner button | gcchrome.cpp:713 | gccommands.cpp:1953 case | PASS |

## 2. Every shown shortcut is the command's key

| String | Shortcut | Command | Item | Result | How |
|---|---|---|---|---|---|
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | context / popup menu | PASS | accelerator gcframe.cpp:868 |
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | menu bar | PASS | accelerator gcframe.cpp:868 |
| `IDS_M_CHECKOUT` | Ctrl+Shift+U | `CM_CHECKOUT` | menu bar | PASS | accelerator gcframe.cpp:873 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:887 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:887 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | menu bar | PASS | accelerator gcframe.cpp:887 |
| `IDS_M_CLOSEWND` | Alt+F4 | `CM_CLOSEWND` | menu bar | PASS | Windows closes the window (WM_CLOSE); the item sends the same command |
| `IDS_M_COMMIT` | Ctrl+Shift+C | `CM_COMMIT` | menu bar | PASS | CM_FOCUSCOMMIT: the 449 contract (ui-layout.md keys: "Commit (focus the commit box)") |
| `IDS_M_COPY` | Ctrl+C | `CM_COPY` | menu bar | PASS | accelerator gcframe.cpp:895 |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:872 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:872 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | menu bar | PASS | accelerator gcframe.cpp:872 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | context / popup menu | PASS | accelerator gcframe.cpp:881 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | menu bar | PASS | accelerator gcframe.cpp:881 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:867 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:867 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | menu bar | PASS | accelerator gcframe.cpp:867 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | context / popup menu | PASS | accelerator gcframe.cpp:860 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | menu bar | PASS | accelerator gcframe.cpp:860 |
| `IDS_M_FIND` | Ctrl+J | `CM_FIND` | menu bar | PASS | accelerator gcframe.cpp:894 |
| `IDS_M_HISTORY` | Ctrl+2 | `CM_HISTORY` | menu bar | PASS | accelerator gcframe.cpp:861 |
| `IDS_M_MERGE` | Ctrl+Shift+M | `CM_MERGE` | menu bar | PASS | accelerator gcframe.cpp:869 |
| `IDS_M_NEWTAB` | Ctrl+T | `CM_NEWTAB` | menu bar | PASS | accelerator gcframe.cpp:886 |
| `IDS_M_OPENREPO` | Ctrl+Shift+O | `CM_OPENREPO` | menu bar | PASS | accelerator gcframe.cpp:885 |
| `IDS_M_PULL` | Ctrl+Shift+L | `CM_PULL` | menu bar | PASS | accelerator gcframe.cpp:865 |
| `IDS_M_PUSH` | Ctrl+Shift+P | `CM_PUSH` | menu bar | PASS | accelerator gcframe.cpp:866 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | context / popup menu | PASS | accelerator gcframe.cpp:859 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | menu bar | PASS | accelerator gcframe.cpp:859 |
| `IDS_M_REMOTESTATUS` | Shift+Alt+R | `CM_REMOTESTATUS` | menu bar | PASS | accelerator gcframe.cpp:884 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | context / popup menu | PASS | accelerator gcframe.cpp:882 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | menu bar | PASS | accelerator gcframe.cpp:882 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | menu bar | PASS | accelerator gcframe.cpp:874 |
| `IDS_M_SELECTALL` | Ctrl+A | `CM_SELECTALL` | menu bar | PASS | the lists' and edits' own key (gcviews.cpp list key handling) |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | context / popup menu | PASS | accelerator gcframe.cpp:879 |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | menu bar | PASS | accelerator gcframe.cpp:879 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | context / popup menu | PASS | accelerator gcframe.cpp:875 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | menu bar | PASS | accelerator gcframe.cpp:875 |
| `IDS_M_STAGEALLCOMMIT` | Ctrl+Shift+Enter | `CM_STAGEALLCOMMIT` | menu bar | PASS | accelerator gcframe.cpp:864 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:871 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:871 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | menu bar | PASS | accelerator gcframe.cpp:871 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | context / popup menu | PASS | accelerator gcframe.cpp:870 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | menu bar | PASS | accelerator gcframe.cpp:870 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | context / popup menu | PASS | accelerator gcframe.cpp:883 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | menu bar | PASS | accelerator gcframe.cpp:883 |
| `IDS_M_UNDO` | Ctrl+Z | `CM_UNDO` | menu bar | PASS | accelerator gcframe.cpp:896 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | context / popup menu | PASS | accelerator gcframe.cpp:877 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | menu bar | PASS | accelerator gcframe.cpp:877 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | context / popup menu | PASS | accelerator gcframe.cpp:880 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | menu bar | PASS | accelerator gcframe.cpp:880 |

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

`CM_COPYFILES`, `CM_HELP`, `CM_HELPF1`, `CM_B_FIRST`, `CM_B_SORT`, `CM_B_LFSINSTALL`, `CM_B_RELOAD`, `CM_TB_SETTINGS`
