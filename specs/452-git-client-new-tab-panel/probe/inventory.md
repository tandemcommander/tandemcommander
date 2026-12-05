# Feature 452 - inventory of the Git Client's offered items

Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of `probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; the results are in `result_light.txt` / `result_dark.txt`.

**Result: PASS** - 141 offered commands, 54 shown shortcuts, 4 hint references, 2 help checks, 3 Plugins menu items.

## 1. Every offered command has a handler

| Command | Id | Offered by | First place | Handler | Result |
|---|---|---|---|---|---|
| `CM_NEWTAB` | 40001 | accelerator, menu bar | gcchrome.cpp:638 | gccommands.cpp:1153 case | PASS |
| `CM_OPENREPO` | 40002 | accelerator, menu bar | gcchrome.cpp:639 | gccommands.cpp:1156 case | PASS |
| `CM_CLONE` | 40003 | menu bar | gcchrome.cpp:643 | gccommands.cpp:1175 case | PASS |
| `CM_INIT` | 40004 | menu bar | gcchrome.cpp:644 | gccommands.cpp:1179 case | PASS |
| `CM_CLOSETAB` | 40005 | accelerator, context / popup menu, menu bar | gcchrome.cpp:646 | gccommands.cpp:1187 case | PASS |
| `CM_CLOSEWND` | 40006 | menu bar | gcchrome.cpp:647 | gccommands.cpp:1193 case | PASS |
| `CM_RECENT0` | 40100 | id range menu (Recent / remotes / ...) | gcchrome.cpp:804 | gccommands.cpp:1123 range | PASS |
| `CM_W_RECENT0` | 40120 | start panel recent item (range) | gcchrome.cpp:1125 | gcchrome.cpp:895 range | PASS |
| `CM_UNDO` | 40200 | accelerator, menu bar | gcchrome.cpp:650 | gccommands.cpp:1198 case | PASS |
| `CM_COPY` | 40201 | accelerator, context / popup menu, menu bar | gcchrome.cpp:652 | gccommands.cpp:1201 case | PASS |
| `CM_SELECTALL` | 40202 | menu bar | gcchrome.cpp:653 | gccommands.cpp:1235 case | PASS |
| `CM_FIND` | 40203 | accelerator, band / bar control, menu bar | gcchrome.cpp:655 | gccommands.cpp:1252 case | PASS |
| `CM_OPTIONS` | 40204 | menu bar | gcchrome.cpp:657 | gccommands.cpp:1259 case | PASS |
| `CM_FILESTATUS` | 40300 | accelerator, band / bar control, context / popup menu, menu bar | gcchrome.cpp:660 | gcchrome.cpp:426 case | PASS |
| `CM_HISTORY` | 40301 | accelerator, band / bar control, menu bar | gcchrome.cpp:661 | gcchrome.cpp:428 case | PASS |
| `CM_REFRESH` | 40302 | accelerator, context / popup menu, menu bar, message banner button, toolbar button | gcchrome.cpp:663 | gcchrome.cpp:149 case | PASS |
| `CM_SHOWREMOTES` | 40303 | band / bar control, context / popup menu, menu bar | gcchrome.cpp:667 | gcchrome.cpp:430 case | PASS |
| `CM_DATEORDER` | 40304 | context / popup menu, menu bar | gcchrome.cpp:670 | gcchrome.cpp:434 case | PASS |
| `CM_ANCESTORORDER` | 40305 | context / popup menu, menu bar | gcchrome.cpp:671 | gcchrome.cpp:436 case | PASS |
| `CM_FIRSTPARENT` | 40306 | context / popup menu, menu bar | gcchrome.cpp:672 | gcchrome.cpp:438 case | PASS |
| `CM_SHOWTAGS` | 40307 | context / popup menu, menu bar | gcchrome.cpp:668 | gcchrome.cpp:432 case | PASS |
| `CM_SIDEBAR` | 40308 | menu bar | gcchrome.cpp:674 | gcchrome.cpp:417 case | PASS |
| `CM_TBLABELS` | 40309 | context / popup menu, menu bar | gcchrome.cpp:675 | gcchrome.cpp:419 case | PASS |
| `CM_COMMANDLOG` | 40310 | menu bar | gcchrome.cpp:677 | gccommands.cpp:1338 case | PASS |
| `CM_ALLBRANCHES` | 40311 | context / popup menu, menu bar | gcchrome.cpp:665 | gcchrome.cpp:440 case | PASS |
| `CM_CURRENTBRANCH` | 40312 | context / popup menu, menu bar | gcchrome.cpp:666 | gcchrome.cpp:442 case | PASS |
| `CM_REMOTESTATUS` | 40400 | accelerator, menu bar | gcchrome.cpp:681 | gccommands.cpp:1795 case | PASS |
| `CM_FETCH` | 40401 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:682 | gcchrome.cpp:131 case | PASS |
| `CM_PULL` | 40402 | accelerator, menu bar, toolbar button | gcchrome.cpp:683 | gcchrome.cpp:125 case | PASS |
| `CM_PUSH` | 40403 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:684 | gcchrome.cpp:128 case | PASS |
| `CM_BRANCH` | 40404 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:687 | gcchrome.cpp:134 case | PASS |
| `CM_MERGE` | 40405 | accelerator, menu bar, toolbar button | gcchrome.cpp:688 | gcchrome.cpp:137 case | PASS |
| `CM_REBASE` | 40406 | menu bar | gcchrome.cpp:689 | gccommands.cpp:2044 case | PASS |
| `CM_TAG` | 40407 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:690 | gcchrome.cpp:146 case | PASS |
| `CM_STASH` | 40408 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:691 | gcchrome.cpp:140 case | PASS |
| `CM_RESET` | 40409 | menu bar | gcchrome.cpp:692 | gccommands.cpp:2298 case | PASS |
| `CM_OPTIMIZE` | 40410 | menu bar | gcchrome.cpp:707 | gccommands.cpp:1791 case | PASS |
| `CM_REPOSETTINGS` | 40411 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:708 | gcchrome.cpp:155 case | PASS |
| `CM_SHOWINPANEL` | 40412 | context / popup menu, menu bar, toolbar button | gcchrome.cpp:710 | gccommands.cpp:1775 case | PASS |
| `CM_EXPLORER` | 40413 | context / popup menu, menu bar | gcchrome.cpp:711 | gccommands.cpp:1778 case | PASS |
| `CM_TERMINAL` | 40414 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:712 | gcchrome.cpp:152 case | PASS |
| `CM_CHECKOUT` | 40415 | accelerator, menu bar | gcchrome.cpp:686 | gccommands.cpp:1917 case | PASS |
| `CM_LFS_TRACK` | 40416 | menu bar | gcchrome.cpp:695 | gccommands.cpp:3011 case | PASS |
| `CM_LFS_UNTRACK` | 40417 | menu bar | gcchrome.cpp:696 | gccommands.cpp:3012 case | PASS |
| `CM_LFS_FETCH` | 40418 | menu bar | gcchrome.cpp:698 | gccommands.cpp:3020 case | PASS |
| `CM_LFS_PULL` | 40419 | menu bar | gcchrome.cpp:699 | gccommands.cpp:3023 case | PASS |
| `CM_LFS_CHECKOUT` | 40420 | menu bar | gcchrome.cpp:700 | gccommands.cpp:3043 case | PASS |
| `CM_LFS_PRUNE` | 40421 | menu bar | gcchrome.cpp:701 | gccommands.cpp:3046 case | PASS |
| `CM_LFS_INSTALLREPO` | 40422 | menu bar | gcchrome.cpp:703 | gccommands.cpp:3050 case | PASS |
| `CM_LFS_INSTALLUSER` | 40423 | menu bar | gcchrome.cpp:704 | gccommands.cpp:3057 case | PASS |
| `CM_COMMIT` | 40500 | accelerator, band / bar control, menu bar, toolbar button | gcchrome.cpp:715 | gcchrome.cpp:122 case | PASS |
| `CM_STAGEALLCOMMIT` | 40501 | accelerator, menu bar | gcchrome.cpp:716 | gccommands.cpp:2481 case | PASS |
| `CM_STAGE` | 40502 | accelerator, context / popup menu, menu bar | gcchrome.cpp:718 | gccommands.cpp:2486 case | PASS |
| `CM_UNSTAGE` | 40503 | accelerator, context / popup menu, menu bar | gcchrome.cpp:719 | gccommands.cpp:2567 case | PASS |
| `CM_DISCARD` | 40504 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:722 | gcchrome.cpp:143 case | PASS |
| `CM_SHOWDIFF` | 40505 | accelerator, context / popup menu, menu bar | gcchrome.cpp:725 | gccommands.cpp:2774 case | PASS |
| `CM_VIEWFILE` | 40506 | accelerator, context / popup menu, menu bar | gcchrome.cpp:726 | gccommands.cpp:2784 case | PASS |
| `CM_EDITFILE` | 40507 | accelerator, context / popup menu, menu bar | gcchrome.cpp:727 | gccommands.cpp:2785 case | PASS |
| `CM_CONTINUE` | 40508 | menu bar, message banner button | gcchrome.cpp:739 | gccommands.cpp:2834 case | PASS |
| `CM_ABORT` | 40509 | menu bar, message banner button | gcchrome.cpp:741 | gccommands.cpp:2889 case | PASS |
| `CM_SKIP` | 40510 | menu bar, message banner button | gcchrome.cpp:740 | gccommands.cpp:2890 case | PASS |
| `CM_USEMINE` | 40511 | context / popup menu, menu bar | gcchrome.cpp:730 | gccommands.cpp:2913 case | PASS |
| `CM_USETHEIRS` | 40512 | context / popup menu, menu bar | gcchrome.cpp:731 | gccommands.cpp:2914 case | PASS |
| `CM_MERGETOOL` | 40513 | context / popup menu, menu bar | gcchrome.cpp:733 | gccommands.cpp:2949 case | PASS |
| `CM_RESOLVE_FC` | 40514 | context / popup menu, menu bar | gcchrome.cpp:734 | gccommands.cpp:2981 case | PASS |
| `CM_MARKRESOLVED` | 40515 | context / popup menu, menu bar | gcchrome.cpp:736 | gccommands.cpp:2488 case | PASS |
| `CM_MARKUNRESOLVED` | 40516 | menu bar | gcchrome.cpp:737 | gccommands.cpp:2936 case | PASS |
| `CM_REMOVE` | 40517 | accelerator, context / popup menu, menu bar | gcchrome.cpp:723 | gccommands.cpp:2710 case | PASS |
| `CM_IGNORE` | 40518 | context / popup menu, menu bar | gcchrome.cpp:743 | gccommands.cpp:2748 case | PASS |
| `CM_STOPTRACKING` | 40519 | context / popup menu, menu bar | gcchrome.cpp:744 | gccommands.cpp:2731 case | PASS |
| `CM_COPYPATH` | 40520 | context / popup menu, menu bar | gcchrome.cpp:745 | gccommands.cpp:2819 case | PASS |
| `CM_STAGEALL` | 40521 | menu bar | gcchrome.cpp:720 | gccommands.cpp:2582 case | PASS |
| `CM_UNSTAGEALL` | 40522 | menu bar | gcchrome.cpp:721 | gccommands.cpp:2593 case | PASS |
| `CM_LFS_TRACKFILE` | 40523 | context / popup menu | gcviews.cpp:1565 | gccommands.cpp:2487 case | PASS |
| `CM_DETECTGIT` | 40600 | menu bar | gcchrome.cpp:748 | gccommands.cpp:1343 case | PASS |
| `CM_GITDOCS` | 40602 | menu bar | gcchrome.cpp:754 | gccommands.cpp:1449 case | PASS |
| `CM_LFSDOCS` | 40603 | menu bar | gcchrome.cpp:755 | gccommands.cpp:1450 case | PASS |
| `CM_ABOUT` | 40604 | menu bar | gcchrome.cpp:757 | gccommands.cpp:1453 case | PASS |
| `CM_COPYSHA` | 40700 | context / popup menu | gcviews.cpp:1285 | gccommands.cpp:2445 case | PASS |
| `CM_COPYMESSAGE` | 40701 | context / popup menu | gcviews.cpp:1286 | gccommands.cpp:2446 case | PASS |
| `CM_CHECKOUTCOMMIT` | 40702 | context / popup menu | gcviews.cpp:1273 | gccommands.cpp:1950 case | PASS |
| `CM_BRANCHHERE` | 40703 | context / popup menu | gcviews.cpp:1275 | gccommands.cpp:1893 case | PASS |
| `CM_TAGHERE` | 40704 | context / popup menu | gcviews.cpp:1276 | gccommands.cpp:2073 case | PASS |
| `CM_MERGEINTO` | 40705 | context / popup menu | gcviews.cpp:796 | gccommands.cpp:2002 case | PASS |
| `CM_REBASEONTO` | 40706 | context / popup menu | gcviews.cpp:797 | gccommands.cpp:2045 case | PASS |
| `CM_CHERRYPICK` | 40707 | context / popup menu | gcviews.cpp:1281 | gccommands.cpp:2355 case | PASS |
| `CM_RESETTO` | 40708 | context / popup menu | gcviews.cpp:1283 | gccommands.cpp:2299 case | PASS |
| `CM_REVERT` | 40709 | context / popup menu | gcviews.cpp:1282 | gccommands.cpp:2396 case | PASS |
| `CM_RENAMEBRANCH` | 40710 | context / popup menu | gcviews.cpp:805 | gccommands.cpp:2179 case | PASS |
| `CM_DELETEBRANCH` | 40711 | context / popup menu | gcviews.cpp:806 | gccommands.cpp:2189 case | PASS |
| `CM_DELETETAG` | 40712 | context / popup menu | gcviews.cpp:835 | gccommands.cpp:2233 case | PASS |
| `CM_PUSHTAG` | 40713 | context / popup menu | gcviews.cpp:833 | gccommands.cpp:2271 case | PASS |
| `CM_STASHAPPLY` | 40714 | context / popup menu | gcviews.cpp:841 | gccommands.cpp:2127 case | PASS |
| `CM_STASHPOP` | 40715 | context / popup menu | gcviews.cpp:842 | gccommands.cpp:2128 case | PASS |
| `CM_STASHDROP` | 40716 | context / popup menu | gcviews.cpp:844 | gccommands.cpp:2148 case | PASS |
| `CM_TRACKREMOTE` | 40717 | context / popup menu | gcviews.cpp:803 | gccommands.cpp:1992 case | PASS |
| `CM_CHECKOUTREMOTE` | 40718 | context / popup menu | gcviews.cpp:820 | gccommands.cpp:1970 case | PASS |
| `CM_DELETEREMOTEBRANCH` | 40719 | context / popup menu | gcviews.cpp:824 | gccommands.cpp:2279 case | PASS |
| `CM_SHOWCHANGES` | 40720 | context / popup menu | gcviews.cpp:1270 | gccommands.cpp:2473 case | PASS |
| `CM_CHECKOUTREF` | 40721 | context / popup menu | gcviews.cpp:792 | gccommands.cpp:1929 case | PASS |
| `CM_OPENCONTAINING` | 40722 | message banner button | gcframe.cpp:1907 | gccommands.cpp:1784 case | PASS |
| `CM_NAV_PARENT` | 40800 | accelerator | gcframe.cpp:355 | gccommands.cpp:1719 case | PASS |
| `CM_NAV_CHILD` | 40801 | accelerator | gcframe.cpp:356 | gccommands.cpp:1720 case | PASS |
| `CM_NAV_BACK` | 40802 | accelerator | gcframe.cpp:357 | gccommands.cpp:1742 case | PASS |
| `CM_NAV_FORWARD` | 40803 | accelerator | gcframe.cpp:358 | gccommands.cpp:1752 case | PASS |
| `CM_NEXTTAB` | 40804 | accelerator | gcframe.cpp:353 | gccommands.cpp:1440 case | PASS |
| `CM_PREVTAB` | 40805 | accelerator | gcframe.cpp:354 | gccommands.cpp:1441 case | PASS |
| `CM_NEXTPANE` | 40806 | accelerator | gcframe.cpp:362 | gccommands.cpp:1762 case | PASS |
| `CM_PREVPANE` | 40807 | accelerator | gcframe.cpp:363 | gccommands.cpp:1763 case | PASS |
| `CM_ESCAPE` | 40808 | accelerator | gcframe.cpp:364 | gccommands.cpp:1425 case | PASS |
| `CM_FOCUSCOMMIT` | 40809 | accelerator | gcframe.cpp:327 | gccommands.cpp:1766 case | PASS |
| `CM_B_DISMISS` | 41000 | band / bar control | gcframe.cpp:1963 | gccommands.cpp:1465 case | PASS |
| `CM_B_CREATEBRANCH` | 41001 | message banner button | gcframe.cpp:1880 | gccommands.cpp:1513 case | PASS |
| `CM_B_OPTIMIZE` | 41002 | message banner button | gcframe.cpp:1926 | gccommands.cpp:1517 case | PASS |
| `CM_B_DETAILS` | 41003 | band / bar control | gcprogress.cpp:2383 | gccommands.cpp:1364 case | PASS |
| `CM_B_COPYERROR` | 41004 | band / bar control | gcprogress.cpp:2405 | gccommands.cpp:1401 case | PASS |
| `CM_B_CANCEL` | 41005 | band / bar control | gcprogress.cpp:2372 | gccommands.cpp:1407 case | PASS |
| `CM_B_CLOSEPANEL` | 41006 | band / bar control | gcprogress.cpp:2413 | gccommands.cpp:1424 case | PASS |
| `CM_B_SHOWONLY` | 41007 | band / bar control | gcchrome.cpp:280 | gccommands.cpp:1520 case | PASS |
| `CM_B_AMEND` | 41009 | band / bar control | gcchrome.cpp:313 | gccommands.cpp:1565 case | PASS |
| `CM_B_PUSHAFTER` | 41010 | band / bar control | gcchrome.cpp:320 | gccommands.cpp:1603 case | PASS |
| `CM_B_COMMITOPTS` | 41011 | band / bar control | gcchrome.cpp:328 | gccommands.cpp:1609 case | PASS |
| `CM_B_IDENTITY` | 41012 | band / bar control | gcchrome.cpp:298 | gccommands.cpp:1670 case | PASS |
| `CM_B_LOADMORE` | 41013 | band / bar control | gcframe.cpp:1789 | gccommands.cpp:1674 case | PASS |
| `CM_B_BRANCHSCOPE` | 41014 | band / bar control | gcviews.cpp:1314 | gccommands.cpp:1537 case | PASS |
| `CM_B_ORDER` | 41015 | band / bar control | gcviews.cpp:1325 | gccommands.cpp:1549 case | PASS |
| `CM_B_WELCOME_OPEN` | 41016 | start panel item | gcchrome.cpp:1107 | gccommands.cpp:1157 case | PASS |
| `CM_B_WELCOME_CLONE` | 41017 | start panel item | gcchrome.cpp:1108 | gccommands.cpp:1176 case | PASS |
| `CM_B_WELCOME_INIT` | 41018 | start panel item | gcchrome.cpp:1109 | gccommands.cpp:1180 case | PASS |
| `CM_B_STAGEALL_S` | 41019 | list header button | gcchrome.cpp:231 | gccommands.cpp:1677 case | PASS |
| `CM_B_STAGESEL_S` | 41020 | list header button | gcchrome.cpp:231 | gccommands.cpp:1683 case | PASS |
| `CM_B_UNSTAGEALL_S` | 41021 | list header button | gcchrome.cpp:230 | gccommands.cpp:1680 case | PASS |
| `CM_B_UNSTAGESEL_S` | 41022 | list header button | gcchrome.cpp:230 | gccommands.cpp:1690 case | PASS |
| `CM_B_STOPREADS` | 41025 | message banner button | gcframe.cpp:1854 | gccommands.cpp:1502 case | PASS |
| `CM_B_TRUST` | 41026 | message banner button | gcframe.cpp:1900 | gccommands.cpp:1470 case | PASS |
| `CM_TB_MORE` | 41027 | toolbar overflow button | gcchrome.cpp:82 | gccommands.cpp:1700 case | PASS |
| `CM_TB_HIDE` | 41029 | context / popup menu | gcchrome.cpp:936 | gcchrome.cpp:769 compare | PASS |
| `CM_TB_SHOWALL` | 41030 | context / popup menu | gcchrome.cpp:937 | gcchrome.cpp:780 compare | PASS |
| `CM_B_SHOWMSG` | 41031 | band / bar control | gcprogress.cpp:2392 | gccommands.cpp:1412 case | PASS |
| `CM_PROGRESS_SHOW` | 41032 | menu bar | gcchrome.cpp:678 | gccommands.cpp:1420 case | PASS |
| `CM_W_REMOVERECENT` | 41033 | context / popup menu | gcchrome.cpp:1311 | gcchrome.cpp:1141 compare | PASS |

## 2. Every shown shortcut is the command's key

| String | Shortcut | Command | Item | Result | How |
|---|---|---|---|---|---|
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | context / popup menu | PASS | accelerator gcframe.cpp:333 |
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | menu bar | PASS | accelerator gcframe.cpp:333 |
| `IDS_M_CHECKOUT` | Ctrl+Shift+U | `CM_CHECKOUT` | menu bar | PASS | accelerator gcframe.cpp:338 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:352 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:352 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | menu bar | PASS | accelerator gcframe.cpp:352 |
| `IDS_M_CLOSEWND` | Alt+F4 | `CM_CLOSEWND` | menu bar | PASS | Windows closes the window (WM_CLOSE); the item sends the same command |
| `IDS_M_COMMIT` | Ctrl+Shift+C | `CM_COMMIT` | menu bar | PASS | CM_FOCUSCOMMIT: the 449 contract (ui-layout.md keys: "Commit (focus the commit box)") |
| `IDS_M_COPY` | Ctrl+C | `CM_COPY` | menu bar | PASS | accelerator gcframe.cpp:360 |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:337 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:337 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | menu bar | PASS | accelerator gcframe.cpp:337 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | context / popup menu | PASS | accelerator gcframe.cpp:346 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | menu bar | PASS | accelerator gcframe.cpp:346 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:332 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:332 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | menu bar | PASS | accelerator gcframe.cpp:332 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | context / popup menu | PASS | accelerator gcframe.cpp:325 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | menu bar | PASS | accelerator gcframe.cpp:325 |
| `IDS_M_FIND` | Ctrl+J | `CM_FIND` | menu bar | PASS | accelerator gcframe.cpp:359 |
| `IDS_M_HISTORY` | Ctrl+2 | `CM_HISTORY` | menu bar | PASS | accelerator gcframe.cpp:326 |
| `IDS_M_MERGE` | Ctrl+Shift+M | `CM_MERGE` | menu bar | PASS | accelerator gcframe.cpp:334 |
| `IDS_M_NEWTAB` | Ctrl+T | `CM_NEWTAB` | menu bar | PASS | accelerator gcframe.cpp:351 |
| `IDS_M_OPENREPO` | Ctrl+Shift+O | `CM_OPENREPO` | menu bar | PASS | accelerator gcframe.cpp:350 |
| `IDS_M_PULL` | Ctrl+Shift+L | `CM_PULL` | menu bar | PASS | accelerator gcframe.cpp:330 |
| `IDS_M_PUSH` | Ctrl+Shift+P | `CM_PUSH` | menu bar | PASS | accelerator gcframe.cpp:331 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | context / popup menu | PASS | accelerator gcframe.cpp:324 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | menu bar | PASS | accelerator gcframe.cpp:324 |
| `IDS_M_REMOTESTATUS` | Shift+Alt+R | `CM_REMOTESTATUS` | menu bar | PASS | accelerator gcframe.cpp:349 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | context / popup menu | PASS | accelerator gcframe.cpp:347 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | menu bar | PASS | accelerator gcframe.cpp:347 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:339 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:339 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | menu bar | PASS | accelerator gcframe.cpp:339 |
| `IDS_M_SELECTALL` | Ctrl+A | `CM_SELECTALL` | menu bar | PASS | the lists' and edits' own key (gcviews.cpp list key handling) |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | context / popup menu | PASS | accelerator gcframe.cpp:344 |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | menu bar | PASS | accelerator gcframe.cpp:344 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | context / popup menu | PASS | accelerator gcframe.cpp:340 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | menu bar | PASS | accelerator gcframe.cpp:340 |
| `IDS_M_STAGEALLCOMMIT` | Ctrl+Shift+Enter | `CM_STAGEALLCOMMIT` | menu bar | PASS | accelerator gcframe.cpp:329 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:336 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:336 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | menu bar | PASS | accelerator gcframe.cpp:336 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | context / popup menu | PASS | accelerator gcframe.cpp:335 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | menu bar | PASS | accelerator gcframe.cpp:335 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | context / popup menu | PASS | accelerator gcframe.cpp:348 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | menu bar | PASS | accelerator gcframe.cpp:348 |
| `IDS_M_UNDO` | Ctrl+Z | `CM_UNDO` | menu bar | PASS | accelerator gcframe.cpp:361 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | context / popup menu | PASS | accelerator gcframe.cpp:342 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | menu bar | PASS | accelerator gcframe.cpp:342 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | context / popup menu | PASS | accelerator gcframe.cpp:345 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | menu bar | PASS | accelerator gcframe.cpp:345 |

## 3. Hint texts name what exists

| String | Names | Exists as | Result |
|---|---|---|---|
| `IDS_L_WELCOMEHINT` | Ctrl+Shift+O | accelerator of CM_OPENREPO (gcframe.cpp:350) | PASS |
| `IDS_L_WELCOMEHINT` | Ctrl+Shift+G | the main window's hot key of Plugins > Git Client > Open Git Window (gitclient.cpp) | PASS |
| `IDS_L_NEWTAB_HINT` | Ctrl+Shift+G | the main window's hot key of Plugins > Git Client > Open Git Window (gitclient.cpp) | PASS |
| `IDS_L_WELCOMEHINT` | File > Recent Repositories | menu File (IDS_M_FILE) > submenu IDS_M_RECENT (gcchrome.cpp BuildMenu) | PASS |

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
