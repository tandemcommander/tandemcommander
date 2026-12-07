# Feature 452 - inventory of the Git Client's offered items

Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of `probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; the results are in `result_light.txt` / `result_dark.txt`.

**Result: PASS** - 141 offered commands, 54 shown shortcuts, 4 hint references, 2 help checks, 3 Plugins menu items.

## 1. Every offered command has a handler

| Command | Id | Offered by | First place | Handler | Result |
|---|---|---|---|---|---|
| `CM_NEWTAB` | 40001 | accelerator, menu bar | gcchrome.cpp:641 | gccommands.cpp:1202 case | PASS |
| `CM_OPENREPO` | 40002 | accelerator, menu bar | gcchrome.cpp:642 | gccommands.cpp:1205 case | PASS |
| `CM_CLONE` | 40003 | menu bar | gcchrome.cpp:646 | gccommands.cpp:1224 case | PASS |
| `CM_INIT` | 40004 | menu bar | gcchrome.cpp:647 | gccommands.cpp:1228 case | PASS |
| `CM_CLOSETAB` | 40005 | accelerator, context / popup menu, menu bar | gcchrome.cpp:649 | gccommands.cpp:1236 case | PASS |
| `CM_CLOSEWND` | 40006 | menu bar | gcchrome.cpp:650 | gccommands.cpp:1242 case | PASS |
| `CM_RECENT0` | 40100 | id range menu (Recent / remotes / ...) | gcchrome.cpp:807 | gccommands.cpp:1172 range | PASS |
| `CM_W_RECENT0` | 40120 | start panel recent item (range) | gcchrome.cpp:1128 | gcchrome.cpp:895 range | PASS |
| `CM_UNDO` | 40200 | accelerator, menu bar | gcchrome.cpp:653 | gccommands.cpp:1247 case | PASS |
| `CM_COPY` | 40201 | accelerator, context / popup menu, menu bar | gcchrome.cpp:655 | gccommands.cpp:1250 case | PASS |
| `CM_SELECTALL` | 40202 | menu bar | gcchrome.cpp:656 | gccommands.cpp:1284 case | PASS |
| `CM_FIND` | 40203 | accelerator, band / bar control, menu bar | gcchrome.cpp:658 | gccommands.cpp:1301 case | PASS |
| `CM_OPTIONS` | 40204 | menu bar | gcchrome.cpp:660 | gccommands.cpp:1308 case | PASS |
| `CM_FILESTATUS` | 40300 | accelerator, band / bar control, context / popup menu, menu bar | gcchrome.cpp:663 | gcchrome.cpp:426 case | PASS |
| `CM_HISTORY` | 40301 | accelerator, band / bar control, menu bar | gcchrome.cpp:664 | gcchrome.cpp:428 case | PASS |
| `CM_REFRESH` | 40302 | accelerator, context / popup menu, menu bar, message banner button, toolbar button | gcchrome.cpp:666 | gcchrome.cpp:149 case | PASS |
| `CM_SHOWREMOTES` | 40303 | band / bar control, context / popup menu, menu bar | gcchrome.cpp:670 | gcchrome.cpp:430 case | PASS |
| `CM_DATEORDER` | 40304 | context / popup menu, menu bar | gcchrome.cpp:673 | gcchrome.cpp:434 case | PASS |
| `CM_ANCESTORORDER` | 40305 | context / popup menu, menu bar | gcchrome.cpp:674 | gcchrome.cpp:436 case | PASS |
| `CM_FIRSTPARENT` | 40306 | context / popup menu, menu bar | gcchrome.cpp:675 | gcchrome.cpp:438 case | PASS |
| `CM_SHOWTAGS` | 40307 | context / popup menu, menu bar | gcchrome.cpp:671 | gcchrome.cpp:432 case | PASS |
| `CM_SIDEBAR` | 40308 | menu bar | gcchrome.cpp:677 | gcchrome.cpp:417 case | PASS |
| `CM_TBLABELS` | 40309 | context / popup menu, menu bar | gcchrome.cpp:678 | gcchrome.cpp:419 case | PASS |
| `CM_COMMANDLOG` | 40310 | menu bar | gcchrome.cpp:680 | gccommands.cpp:1387 case | PASS |
| `CM_ALLBRANCHES` | 40311 | context / popup menu, menu bar | gcchrome.cpp:668 | gcchrome.cpp:440 case | PASS |
| `CM_CURRENTBRANCH` | 40312 | context / popup menu, menu bar | gcchrome.cpp:669 | gcchrome.cpp:442 case | PASS |
| `CM_REMOTESTATUS` | 40400 | accelerator, menu bar | gcchrome.cpp:684 | gccommands.cpp:1853 case | PASS |
| `CM_FETCH` | 40401 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:685 | gcchrome.cpp:131 case | PASS |
| `CM_PULL` | 40402 | accelerator, menu bar, toolbar button | gcchrome.cpp:686 | gcchrome.cpp:125 case | PASS |
| `CM_PUSH` | 40403 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:687 | gcchrome.cpp:128 case | PASS |
| `CM_BRANCH` | 40404 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:690 | gcchrome.cpp:134 case | PASS |
| `CM_MERGE` | 40405 | accelerator, menu bar, toolbar button | gcchrome.cpp:691 | gcchrome.cpp:137 case | PASS |
| `CM_REBASE` | 40406 | menu bar | gcchrome.cpp:692 | gccommands.cpp:2140 case | PASS |
| `CM_TAG` | 40407 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:693 | gcchrome.cpp:146 case | PASS |
| `CM_STASH` | 40408 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:694 | gcchrome.cpp:140 case | PASS |
| `CM_RESET` | 40409 | menu bar | gcchrome.cpp:695 | gccommands.cpp:2442 case | PASS |
| `CM_OPTIMIZE` | 40410 | menu bar | gcchrome.cpp:710 | gccommands.cpp:1849 case | PASS |
| `CM_REPOSETTINGS` | 40411 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:711 | gcchrome.cpp:155 case | PASS |
| `CM_SHOWINPANEL` | 40412 | context / popup menu, menu bar, toolbar button | gcchrome.cpp:713 | gccommands.cpp:1828 case | PASS |
| `CM_EXPLORER` | 40413 | context / popup menu, menu bar | gcchrome.cpp:714 | gccommands.cpp:1831 case | PASS |
| `CM_TERMINAL` | 40414 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:715 | gcchrome.cpp:152 case | PASS |
| `CM_CHECKOUT` | 40415 | accelerator, menu bar | gcchrome.cpp:689 | gccommands.cpp:1978 case | PASS |
| `CM_LFS_TRACK` | 40416 | menu bar | gcchrome.cpp:698 | gccommands.cpp:3231 case | PASS |
| `CM_LFS_UNTRACK` | 40417 | menu bar | gcchrome.cpp:699 | gccommands.cpp:3232 case | PASS |
| `CM_LFS_FETCH` | 40418 | menu bar | gcchrome.cpp:701 | gccommands.cpp:3240 case | PASS |
| `CM_LFS_PULL` | 40419 | menu bar | gcchrome.cpp:702 | gccommands.cpp:3243 case | PASS |
| `CM_LFS_CHECKOUT` | 40420 | menu bar | gcchrome.cpp:703 | gccommands.cpp:3263 case | PASS |
| `CM_LFS_PRUNE` | 40421 | menu bar | gcchrome.cpp:704 | gccommands.cpp:3266 case | PASS |
| `CM_LFS_INSTALLREPO` | 40422 | menu bar | gcchrome.cpp:706 | gccommands.cpp:3270 case | PASS |
| `CM_LFS_INSTALLUSER` | 40423 | menu bar | gcchrome.cpp:707 | gccommands.cpp:3277 case | PASS |
| `CM_COMMIT` | 40500 | accelerator, band / bar control, menu bar, toolbar button | gcchrome.cpp:718 | gcchrome.cpp:122 case | PASS |
| `CM_STAGEALLCOMMIT` | 40501 | accelerator, menu bar | gcchrome.cpp:719 | gccommands.cpp:2641 case | PASS |
| `CM_STAGE` | 40502 | accelerator, context / popup menu, menu bar | gcchrome.cpp:721 | gccommands.cpp:2646 case | PASS |
| `CM_UNSTAGE` | 40503 | accelerator, context / popup menu, menu bar | gcchrome.cpp:722 | gccommands.cpp:2738 case | PASS |
| `CM_DISCARD` | 40504 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:725 | gcchrome.cpp:143 case | PASS |
| `CM_SHOWDIFF` | 40505 | accelerator, context / popup menu, menu bar | gcchrome.cpp:728 | gccommands.cpp:2964 case | PASS |
| `CM_VIEWFILE` | 40506 | accelerator, context / popup menu, menu bar | gcchrome.cpp:729 | gccommands.cpp:2974 case | PASS |
| `CM_EDITFILE` | 40507 | accelerator, context / popup menu, menu bar | gcchrome.cpp:730 | gccommands.cpp:2975 case | PASS |
| `CM_CONTINUE` | 40508 | menu bar, message banner button | gcchrome.cpp:742 | gccommands.cpp:3024 case | PASS |
| `CM_ABORT` | 40509 | menu bar, message banner button | gcchrome.cpp:744 | gccommands.cpp:3079 case | PASS |
| `CM_SKIP` | 40510 | menu bar, message banner button | gcchrome.cpp:743 | gccommands.cpp:3080 case | PASS |
| `CM_USEMINE` | 40511 | context / popup menu, menu bar | gcchrome.cpp:733 | gccommands.cpp:3103 case | PASS |
| `CM_USETHEIRS` | 40512 | context / popup menu, menu bar | gcchrome.cpp:734 | gccommands.cpp:3104 case | PASS |
| `CM_MERGETOOL` | 40513 | context / popup menu, menu bar | gcchrome.cpp:736 | gccommands.cpp:3139 case | PASS |
| `CM_RESOLVE_FC` | 40514 | context / popup menu, menu bar | gcchrome.cpp:737 | gccommands.cpp:3201 case | PASS |
| `CM_MARKRESOLVED` | 40515 | context / popup menu, menu bar | gcchrome.cpp:739 | gccommands.cpp:2648 case | PASS |
| `CM_MARKUNRESOLVED` | 40516 | menu bar | gcchrome.cpp:740 | gccommands.cpp:3126 case | PASS |
| `CM_REMOVE` | 40517 | accelerator, context / popup menu, menu bar | gcchrome.cpp:726 | gccommands.cpp:2892 case | PASS |
| `CM_IGNORE` | 40518 | context / popup menu, menu bar | gcchrome.cpp:746 | gccommands.cpp:2938 case | PASS |
| `CM_STOPTRACKING` | 40519 | context / popup menu, menu bar | gcchrome.cpp:747 | gccommands.cpp:2921 case | PASS |
| `CM_COPYPATH` | 40520 | context / popup menu, menu bar | gcchrome.cpp:748 | gccommands.cpp:3009 case | PASS |
| `CM_STAGEALL` | 40521 | menu bar | gcchrome.cpp:723 | gccommands.cpp:2753 case | PASS |
| `CM_UNSTAGEALL` | 40522 | menu bar | gcchrome.cpp:724 | gccommands.cpp:2764 case | PASS |
| `CM_LFS_TRACKFILE` | 40523 | context / popup menu | gcviews.cpp:1565 | gccommands.cpp:2647 case | PASS |
| `CM_DETECTGIT` | 40600 | menu bar | gcchrome.cpp:751 | gccommands.cpp:1392 case | PASS |
| `CM_GITDOCS` | 40602 | menu bar | gcchrome.cpp:757 | gccommands.cpp:1498 case | PASS |
| `CM_LFSDOCS` | 40603 | menu bar | gcchrome.cpp:758 | gccommands.cpp:1499 case | PASS |
| `CM_ABOUT` | 40604 | menu bar | gcchrome.cpp:760 | gccommands.cpp:1506 case | PASS |
| `CM_COPYSHA` | 40700 | context / popup menu | gcviews.cpp:1285 | gccommands.cpp:2605 case | PASS |
| `CM_COPYMESSAGE` | 40701 | context / popup menu | gcviews.cpp:1286 | gccommands.cpp:2606 case | PASS |
| `CM_CHECKOUTCOMMIT` | 40702 | context / popup menu | gcviews.cpp:1273 | gccommands.cpp:2044 case | PASS |
| `CM_BRANCHHERE` | 40703 | context / popup menu | gcviews.cpp:1275 | gccommands.cpp:1954 case | PASS |
| `CM_TAGHERE` | 40704 | context / popup menu | gcviews.cpp:1276 | gccommands.cpp:2169 case | PASS |
| `CM_MERGEINTO` | 40705 | context / popup menu | gcviews.cpp:796 | gccommands.cpp:2098 case | PASS |
| `CM_REBASEONTO` | 40706 | context / popup menu | gcviews.cpp:797 | gccommands.cpp:2141 case | PASS |
| `CM_CHERRYPICK` | 40707 | context / popup menu | gcviews.cpp:1281 | gccommands.cpp:2515 case | PASS |
| `CM_RESETTO` | 40708 | context / popup menu | gcviews.cpp:1283 | gccommands.cpp:2443 case | PASS |
| `CM_REVERT` | 40709 | context / popup menu | gcviews.cpp:1282 | gccommands.cpp:2556 case | PASS |
| `CM_RENAMEBRANCH` | 40710 | context / popup menu | gcviews.cpp:805 | gccommands.cpp:2292 case | PASS |
| `CM_DELETEBRANCH` | 40711 | context / popup menu | gcviews.cpp:806 | gccommands.cpp:2302 case | PASS |
| `CM_DELETETAG` | 40712 | context / popup menu | gcviews.cpp:835 | gccommands.cpp:2358 case | PASS |
| `CM_PUSHTAG` | 40713 | context / popup menu | gcviews.cpp:833 | gccommands.cpp:2396 case | PASS |
| `CM_STASHAPPLY` | 40714 | context / popup menu | gcviews.cpp:841 | gccommands.cpp:2240 case | PASS |
| `CM_STASHPOP` | 40715 | context / popup menu | gcviews.cpp:842 | gccommands.cpp:2241 case | PASS |
| `CM_STASHDROP` | 40716 | context / popup menu | gcviews.cpp:844 | gccommands.cpp:2261 case | PASS |
| `CM_TRACKREMOTE` | 40717 | context / popup menu | gcviews.cpp:803 | gccommands.cpp:2086 case | PASS |
| `CM_CHECKOUTREMOTE` | 40718 | context / popup menu | gcviews.cpp:820 | gccommands.cpp:2064 case | PASS |
| `CM_DELETEREMOTEBRANCH` | 40719 | context / popup menu | gcviews.cpp:824 | gccommands.cpp:2404 case | PASS |
| `CM_SHOWCHANGES` | 40720 | context / popup menu | gcviews.cpp:1270 | gccommands.cpp:2633 case | PASS |
| `CM_CHECKOUTREF` | 40721 | context / popup menu | gcviews.cpp:792 | gccommands.cpp:1990 case | PASS |
| `CM_OPENCONTAINING` | 40722 | message banner button | gcframe.cpp:2053 | gccommands.cpp:1842 case | PASS |
| `CM_NAV_PARENT` | 40800 | accelerator | gcframe.cpp:434 | gccommands.cpp:1772 case | PASS |
| `CM_NAV_CHILD` | 40801 | accelerator | gcframe.cpp:435 | gccommands.cpp:1773 case | PASS |
| `CM_NAV_BACK` | 40802 | accelerator | gcframe.cpp:436 | gccommands.cpp:1795 case | PASS |
| `CM_NAV_FORWARD` | 40803 | accelerator | gcframe.cpp:437 | gccommands.cpp:1805 case | PASS |
| `CM_NEXTTAB` | 40804 | accelerator | gcframe.cpp:432 | gccommands.cpp:1489 case | PASS |
| `CM_PREVTAB` | 40805 | accelerator | gcframe.cpp:433 | gccommands.cpp:1490 case | PASS |
| `CM_NEXTPANE` | 40806 | accelerator | gcframe.cpp:441 | gccommands.cpp:1815 case | PASS |
| `CM_PREVPANE` | 40807 | accelerator | gcframe.cpp:442 | gccommands.cpp:1816 case | PASS |
| `CM_ESCAPE` | 40808 | accelerator | gcframe.cpp:443 | gccommands.cpp:1474 case | PASS |
| `CM_FOCUSCOMMIT` | 40809 | accelerator | gcframe.cpp:406 | gccommands.cpp:1819 case | PASS |
| `CM_B_DISMISS` | 41000 | band / bar control | gcframe.cpp:2109 | gccommands.cpp:1518 case | PASS |
| `CM_B_CREATEBRANCH` | 41001 | message banner button | gcframe.cpp:2026 | gccommands.cpp:1566 case | PASS |
| `CM_B_OPTIMIZE` | 41002 | message banner button | gcframe.cpp:2072 | gccommands.cpp:1570 case | PASS |
| `CM_B_DETAILS` | 41003 | band / bar control | gcprogress.cpp:2383 | gccommands.cpp:1413 case | PASS |
| `CM_B_COPYERROR` | 41004 | band / bar control | gcprogress.cpp:2405 | gccommands.cpp:1450 case | PASS |
| `CM_B_CANCEL` | 41005 | band / bar control | gcprogress.cpp:2372 | gccommands.cpp:1456 case | PASS |
| `CM_B_CLOSEPANEL` | 41006 | band / bar control | gcprogress.cpp:2413 | gccommands.cpp:1473 case | PASS |
| `CM_B_SHOWONLY` | 41007 | band / bar control | gcchrome.cpp:280 | gccommands.cpp:1573 case | PASS |
| `CM_B_AMEND` | 41009 | band / bar control | gcchrome.cpp:313 | gccommands.cpp:1618 case | PASS |
| `CM_B_PUSHAFTER` | 41010 | band / bar control | gcchrome.cpp:320 | gccommands.cpp:1656 case | PASS |
| `CM_B_COMMITOPTS` | 41011 | band / bar control | gcchrome.cpp:328 | gccommands.cpp:1662 case | PASS |
| `CM_B_IDENTITY` | 41012 | band / bar control | gcchrome.cpp:298 | gccommands.cpp:1723 case | PASS |
| `CM_B_LOADMORE` | 41013 | band / bar control | gcframe.cpp:1935 | gccommands.cpp:1727 case | PASS |
| `CM_B_BRANCHSCOPE` | 41014 | band / bar control | gcviews.cpp:1314 | gccommands.cpp:1590 case | PASS |
| `CM_B_ORDER` | 41015 | band / bar control | gcviews.cpp:1325 | gccommands.cpp:1602 case | PASS |
| `CM_B_WELCOME_OPEN` | 41016 | start panel item | gcchrome.cpp:1110 | gccommands.cpp:1206 case | PASS |
| `CM_B_WELCOME_CLONE` | 41017 | start panel item | gcchrome.cpp:1111 | gccommands.cpp:1225 case | PASS |
| `CM_B_WELCOME_INIT` | 41018 | start panel item | gcchrome.cpp:1112 | gccommands.cpp:1229 case | PASS |
| `CM_B_STAGEALL_S` | 41019 | list header button | gcchrome.cpp:231 | gccommands.cpp:1730 case | PASS |
| `CM_B_STAGESEL_S` | 41020 | list header button | gcchrome.cpp:231 | gccommands.cpp:1736 case | PASS |
| `CM_B_UNSTAGEALL_S` | 41021 | list header button | gcchrome.cpp:230 | gccommands.cpp:1733 case | PASS |
| `CM_B_UNSTAGESEL_S` | 41022 | list header button | gcchrome.cpp:230 | gccommands.cpp:1743 case | PASS |
| `CM_B_STOPREADS` | 41025 | message banner button | gcframe.cpp:2000 | gccommands.cpp:1555 case | PASS |
| `CM_B_TRUST` | 41026 | message banner button | gcframe.cpp:2046 | gccommands.cpp:1523 case | PASS |
| `CM_TB_MORE` | 41027 | toolbar overflow button | gcchrome.cpp:82 | gccommands.cpp:1753 case | PASS |
| `CM_TB_HIDE` | 41029 | context / popup menu | gcchrome.cpp:939 | gcchrome.cpp:769 compare | PASS |
| `CM_TB_SHOWALL` | 41030 | context / popup menu | gcchrome.cpp:940 | gcchrome.cpp:780 compare | PASS |
| `CM_B_SHOWMSG` | 41031 | band / bar control | gcprogress.cpp:2392 | gccommands.cpp:1461 case | PASS |
| `CM_PROGRESS_SHOW` | 41032 | menu bar | gcchrome.cpp:681 | gccommands.cpp:1469 case | PASS |
| `CM_W_REMOVERECENT` | 41033 | context / popup menu | gcchrome.cpp:1314 | gcchrome.cpp:1141 compare | PASS |

## 2. Every shown shortcut is the command's key

| String | Shortcut | Command | Item | Result | How |
|---|---|---|---|---|---|
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | context / popup menu | PASS | accelerator gcframe.cpp:412 |
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | menu bar | PASS | accelerator gcframe.cpp:412 |
| `IDS_M_CHECKOUT` | Ctrl+Shift+U | `CM_CHECKOUT` | menu bar | PASS | accelerator gcframe.cpp:417 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:431 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | context / popup menu | PASS | accelerator gcframe.cpp:431 |
| `IDS_M_CLOSETAB` | Ctrl+W | `CM_CLOSETAB` | menu bar | PASS | accelerator gcframe.cpp:431 |
| `IDS_M_CLOSEWND` | Alt+F4 | `CM_CLOSEWND` | menu bar | PASS | Windows closes the window (WM_CLOSE); the item sends the same command |
| `IDS_M_COMMIT` | Ctrl+Shift+C | `CM_COMMIT` | menu bar | PASS | CM_FOCUSCOMMIT: the 449 contract (ui-layout.md keys: "Commit (focus the commit box)") |
| `IDS_M_COPY` | Ctrl+C | `CM_COPY` | menu bar | PASS | accelerator gcframe.cpp:439 |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_COPYSHA` | Ctrl+C | `CM_COPYSHA` | context / popup menu | PASS | CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY) |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:416 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | context / popup menu | PASS | accelerator gcframe.cpp:416 |
| `IDS_M_DISCARD` | Ctrl+Shift+R | `CM_DISCARD` | menu bar | PASS | accelerator gcframe.cpp:416 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | context / popup menu | PASS | accelerator gcframe.cpp:425 |
| `IDS_M_EDITFILE` | F4 | `CM_EDITFILE` | menu bar | PASS | accelerator gcframe.cpp:425 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:411 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | context / popup menu | PASS | accelerator gcframe.cpp:411 |
| `IDS_M_FETCH` | Ctrl+Shift+F | `CM_FETCH` | menu bar | PASS | accelerator gcframe.cpp:411 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | context / popup menu | PASS | accelerator gcframe.cpp:404 |
| `IDS_M_FILESTATUS` | Ctrl+1 | `CM_FILESTATUS` | menu bar | PASS | accelerator gcframe.cpp:404 |
| `IDS_M_FIND` | Ctrl+J | `CM_FIND` | menu bar | PASS | accelerator gcframe.cpp:438 |
| `IDS_M_HISTORY` | Ctrl+2 | `CM_HISTORY` | menu bar | PASS | accelerator gcframe.cpp:405 |
| `IDS_M_MERGE` | Ctrl+Shift+M | `CM_MERGE` | menu bar | PASS | accelerator gcframe.cpp:413 |
| `IDS_M_NEWTAB` | Ctrl+T | `CM_NEWTAB` | menu bar | PASS | accelerator gcframe.cpp:430 |
| `IDS_M_OPENREPO` | Ctrl+Shift+O | `CM_OPENREPO` | menu bar | PASS | accelerator gcframe.cpp:429 |
| `IDS_M_PULL` | Ctrl+Shift+L | `CM_PULL` | menu bar | PASS | accelerator gcframe.cpp:409 |
| `IDS_M_PUSH` | Ctrl+Shift+P | `CM_PUSH` | menu bar | PASS | accelerator gcframe.cpp:410 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | context / popup menu | PASS | accelerator gcframe.cpp:403 |
| `IDS_M_REFRESH` | F5 | `CM_REFRESH` | menu bar | PASS | accelerator gcframe.cpp:403 |
| `IDS_M_REMOTESTATUS` | Shift+Alt+R | `CM_REMOTESTATUS` | menu bar | PASS | accelerator gcframe.cpp:428 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | context / popup menu | PASS | accelerator gcframe.cpp:426 |
| `IDS_M_REMOVE` | Ctrl+Del | `CM_REMOVE` | menu bar | PASS | accelerator gcframe.cpp:426 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:418 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | context / popup menu | PASS | accelerator gcframe.cpp:418 |
| `IDS_M_REPOSETTINGS` | Ctrl+Shift+, | `CM_REPOSETTINGS` | menu bar | PASS | accelerator gcframe.cpp:418 |
| `IDS_M_SELECTALL` | Ctrl+A | `CM_SELECTALL` | menu bar | PASS | the lists' and edits' own key (gcviews.cpp list key handling) |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | context / popup menu | PASS | accelerator gcframe.cpp:423 |
| `IDS_M_SHOWDIFF` | Ctrl+D | `CM_SHOWDIFF` | menu bar | PASS | accelerator gcframe.cpp:423 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | context / popup menu | PASS | accelerator gcframe.cpp:419 |
| `IDS_M_STAGE` | Ctrl+Shift+Plus | `CM_STAGE` | menu bar | PASS | accelerator gcframe.cpp:419 |
| `IDS_M_STAGEALLCOMMIT` | Ctrl+Shift+Enter | `CM_STAGEALLCOMMIT` | menu bar | PASS | accelerator gcframe.cpp:408 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:415 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | context / popup menu | PASS | accelerator gcframe.cpp:415 |
| `IDS_M_STASH` | Ctrl+Shift+S | `CM_STASH` | menu bar | PASS | accelerator gcframe.cpp:415 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | context / popup menu | PASS | accelerator gcframe.cpp:414 |
| `IDS_M_TAG` | Ctrl+Shift+T | `CM_TAG` | menu bar | PASS | accelerator gcframe.cpp:414 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | context / popup menu | PASS | accelerator gcframe.cpp:427 |
| `IDS_M_TERMINAL` | Shift+Alt+T | `CM_TERMINAL` | menu bar | PASS | accelerator gcframe.cpp:427 |
| `IDS_M_UNDO` | Ctrl+Z | `CM_UNDO` | menu bar | PASS | accelerator gcframe.cpp:440 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | context / popup menu | PASS | accelerator gcframe.cpp:421 |
| `IDS_M_UNSTAGE` | Ctrl+Shift+Minus | `CM_UNSTAGE` | menu bar | PASS | accelerator gcframe.cpp:421 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | context / popup menu | PASS | accelerator gcframe.cpp:424 |
| `IDS_M_VIEWFILE` | F3 | `CM_VIEWFILE` | menu bar | PASS | accelerator gcframe.cpp:424 |

## 3. Hint texts name what exists

| String | Names | Exists as | Result |
|---|---|---|---|
| `IDS_L_WELCOMEHINT` | Ctrl+Shift+O | accelerator of CM_OPENREPO (gcframe.cpp:429) | PASS |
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
