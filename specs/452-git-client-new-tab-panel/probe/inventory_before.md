# Feature 452 - inventory of the Git Client's offered items

Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of `probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; the results are in `result_light.txt` / `result_dark.txt`.

**Result: FAIL (17)** - 138 offered commands, 54 shown shortcuts, 3 hint references, 17 help checks, 3 Plugins menu items.

## Failures

- shortcut F1 of CM_HELP (IDS_M_HELPCONTENTS): no accelerator
- help string IDS_L_HELPMISSING
- help string IDS_M_HELPCONTENTS
- help code gcchrome.cpp:422
- help code gcchrome.cpp:423
- help code gcchrome.cpp:739
- help code gcchrome.cpp:739
- help code gccmds.h:91
- help code gccmds.h:130
- help code gccommands.cpp:1340
- help code gccommands.cpp:1338
- help code gccommands.cpp:1339
- help code gccommands.cpp:1341
- help code gcframe.cpp:365
- help code gitclient.cpp:391
- help code gitclient.cpp:355
- HelpForMenuItem

## 1. Every offered command has a handler

| Command | Id | Offered by | First place | Handler | Result |
|---|---|---|---|---|---|
| `CM_NEWTAB` | 40001 | accelerator, menu bar | gcchrome.cpp:623 | gccommands.cpp:1144 case | PASS |
| `CM_OPENREPO` | 40002 | accelerator, menu bar, start panel item | gcchrome.cpp:624 | gccommands.cpp:1145 case | PASS |
| `CM_CLONE` | 40003 | menu bar, start panel item | gcchrome.cpp:628 | gccommands.cpp:1158 case | PASS |
| `CM_INIT` | 40004 | menu bar, start panel item | gcchrome.cpp:629 | gccommands.cpp:1162 case | PASS |
| `CM_CLOSETAB` | 40005 | accelerator, context / popup menu, menu bar | gcchrome.cpp:631 | gccommands.cpp:1166 case | PASS |
| `CM_CLOSEWND` | 40006 | menu bar | gcchrome.cpp:632 | gccommands.cpp:1169 case | PASS |
| `CM_RECENT0` | 40100 | id range menu (Recent / remotes / ...), start panel item | gcchrome.cpp:791 | gccommands.cpp:1123 range | PASS |
| `CM_UNDO` | 40200 | accelerator, menu bar | gcchrome.cpp:635 | gccommands.cpp:1174 case | PASS |
| `CM_COPY` | 40201 | accelerator, context / popup menu, menu bar | gcchrome.cpp:637 | gccommands.cpp:1177 case | PASS |
| `CM_SELECTALL` | 40202 | menu bar | gcchrome.cpp:638 | gccommands.cpp:1211 case | PASS |
| `CM_FIND` | 40203 | accelerator, band / bar control, menu bar | gcchrome.cpp:640 | gccommands.cpp:1228 case | PASS |
| `CM_OPTIONS` | 40204 | menu bar | gcchrome.cpp:642 | gccommands.cpp:1235 case | PASS |
| `CM_FILESTATUS` | 40300 | accelerator, band / bar control, context / popup menu, menu bar | gcchrome.cpp:645 | gcchrome.cpp:426 case | PASS |
| `CM_HISTORY` | 40301 | accelerator, band / bar control, menu bar | gcchrome.cpp:646 | gcchrome.cpp:428 case | PASS |
| `CM_REFRESH` | 40302 | accelerator, context / popup menu, menu bar, message banner button, toolbar button | gcchrome.cpp:648 | gcchrome.cpp:149 case | PASS |
| `CM_SHOWREMOTES` | 40303 | band / bar control, context / popup menu, menu bar | gcchrome.cpp:652 | gcchrome.cpp:430 case | PASS |
| `CM_DATEORDER` | 40304 | context / popup menu, menu bar | gcchrome.cpp:655 | gcchrome.cpp:434 case | PASS |
| `CM_ANCESTORORDER` | 40305 | context / popup menu, menu bar | gcchrome.cpp:656 | gcchrome.cpp:436 case | PASS |
| `CM_FIRSTPARENT` | 40306 | context / popup menu, menu bar | gcchrome.cpp:657 | gcchrome.cpp:438 case | PASS |
| `CM_SHOWTAGS` | 40307 | context / popup menu, menu bar | gcchrome.cpp:653 | gcchrome.cpp:432 case | PASS |
| `CM_SIDEBAR` | 40308 | menu bar | gcchrome.cpp:659 | gcchrome.cpp:417 case | PASS |
| `CM_TBLABELS` | 40309 | context / popup menu, menu bar | gcchrome.cpp:660 | gcchrome.cpp:419 case | PASS |
| `CM_COMMANDLOG` | 40310 | menu bar | gcchrome.cpp:662 | gccommands.cpp:1314 case | PASS |
| `CM_ALLBRANCHES` | 40311 | context / popup menu, menu bar | gcchrome.cpp:650 | gcchrome.cpp:440 case | PASS |
| `CM_CURRENTBRANCH` | 40312 | context / popup menu, menu bar | gcchrome.cpp:651 | gcchrome.cpp:442 case | PASS |
| `CM_REMOTESTATUS` | 40400 | accelerator, menu bar | gcchrome.cpp:666 | gccommands.cpp:1771 case | PASS |
| `CM_FETCH` | 40401 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:667 | gcchrome.cpp:131 case | PASS |
| `CM_PULL` | 40402 | accelerator, menu bar, toolbar button | gcchrome.cpp:668 | gcchrome.cpp:125 case | PASS |
| `CM_PUSH` | 40403 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:669 | gcchrome.cpp:128 case | PASS |
| `CM_BRANCH` | 40404 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:672 | gcchrome.cpp:134 case | PASS |
| `CM_MERGE` | 40405 | accelerator, menu bar, toolbar button | gcchrome.cpp:673 | gcchrome.cpp:137 case | PASS |
| `CM_REBASE` | 40406 | menu bar | gcchrome.cpp:674 | gccommands.cpp:2020 case | PASS |
| `CM_TAG` | 40407 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:675 | gcchrome.cpp:146 case | PASS |
| `CM_STASH` | 40408 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:676 | gcchrome.cpp:140 case | PASS |
| `CM_RESET` | 40409 | menu bar | gcchrome.cpp:677 | gccommands.cpp:2274 case | PASS |
| `CM_OPTIMIZE` | 40410 | menu bar | gcchrome.cpp:692 | gccommands.cpp:1767 case | PASS |
| `CM_REPOSETTINGS` | 40411 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:693 | gcchrome.cpp:155 case | PASS |
| `CM_SHOWINPANEL` | 40412 | context / popup menu, menu bar, toolbar button | gcchrome.cpp:695 | gccommands.cpp:1751 case | PASS |
| `CM_EXPLORER` | 40413 | context / popup menu, menu bar | gcchrome.cpp:696 | gccommands.cpp:1754 case | PASS |
| `CM_TERMINAL` | 40414 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:697 | gcchrome.cpp:152 case | PASS |
| `CM_CHECKOUT` | 40415 | accelerator, menu bar | gcchrome.cpp:671 | gccommands.cpp:1893 case | PASS |
| `CM_LFS_TRACK` | 40416 | menu bar | gcchrome.cpp:680 | gccommands.cpp:2987 case | PASS |
| `CM_LFS_UNTRACK` | 40417 | menu bar | gcchrome.cpp:681 | gccommands.cpp:2988 case | PASS |
| `CM_LFS_FETCH` | 40418 | menu bar | gcchrome.cpp:683 | gccommands.cpp:2996 case | PASS |
| `CM_LFS_PULL` | 40419 | menu bar | gcchrome.cpp:684 | gccommands.cpp:2999 case | PASS |
| `CM_LFS_CHECKOUT` | 40420 | menu bar | gcchrome.cpp:685 | gccommands.cpp:3019 case | PASS |
| `CM_LFS_PRUNE` | 40421 | menu bar | gcchrome.cpp:686 | gccommands.cpp:3022 case | PASS |
| `CM_LFS_INSTALLREPO` | 40422 | menu bar | gcchrome.cpp:688 | gccommands.cpp:3026 case | PASS |
| `CM_LFS_INSTALLUSER` | 40423 | menu bar | gcchrome.cpp:689 | gccommands.cpp:3033 case | PASS |
| `CM_COMMIT` | 40500 | accelerator, band / bar control, menu bar, toolbar button | gcchrome.cpp:700 | gcchrome.cpp:122 case | PASS |
| `CM_STAGEALLCOMMIT` | 40501 | accelerator, menu bar | gcchrome.cpp:701 | gccommands.cpp:2457 case | PASS |
| `CM_STAGE` | 40502 | accelerator, context / popup menu, menu bar | gcchrome.cpp:703 | gccommands.cpp:2462 case | PASS |
| `CM_UNSTAGE` | 40503 | accelerator, context / popup menu, menu bar | gcchrome.cpp:704 | gccommands.cpp:2543 case | PASS |
| `CM_DISCARD` | 40504 | accelerator, context / popup menu, menu bar, toolbar button | gcchrome.cpp:707 | gcchrome.cpp:143 case | PASS |
| `CM_SHOWDIFF` | 40505 | accelerator, context / popup menu, menu bar | gcchrome.cpp:710 | gccommands.cpp:2750 case | PASS |
| `CM_VIEWFILE` | 40506 | accelerator, context / popup menu, menu bar | gcchrome.cpp:711 | gccommands.cpp:2760 case | PASS |
| `CM_EDITFILE` | 40507 | accelerator, context / popup menu, menu bar | gcchrome.cpp:712 | gccommands.cpp:2761 case | PASS |
| `CM_CONTINUE` | 40508 | menu bar, message banner button | gcchrome.cpp:724 | gccommands.cpp:2810 case | PASS |
| `CM_ABORT` | 40509 | menu bar, message banner button | gcchrome.cpp:726 | gccommands.cpp:2865 case | PASS |
| `CM_SKIP` | 40510 | menu bar, message banner button | gcchrome.cpp:725 | gccommands.cpp:2866 case | PASS |
| `CM_USEMINE` | 40511 | context / popup menu, menu bar | gcchrome.cpp:715 | gccommands.cpp:2889 case | PASS |
| `CM_USETHEIRS` | 40512 | context / popup menu, menu bar | gcchrome.cpp:716 | gccommands.cpp:2890 case | PASS |
| `CM_MERGETOOL` | 40513 | context / popup menu, menu bar | gcchrome.cpp:718 | gccommands.cpp:2925 case | PASS |
| `CM_RESOLVE_FC` | 40514 | context / popup menu, menu bar | gcchrome.cpp:719 | gccommands.cpp:2957 case | PASS |
| `CM_MARKRESOLVED` | 40515 | context / popup menu, menu bar | gcchrome.cpp:721 | gccommands.cpp:2464 case | PASS |
| `CM_MARKUNRESOLVED` | 40516 | menu bar | gcchrome.cpp:722 | gccommands.cpp:2912 case | PASS |
| `CM_REMOVE` | 40517 | accelerator, context / popup menu, menu bar | gcchrome.cpp:708 | gccommands.cpp:2686 case | PASS |
| `CM_IGNORE` | 40518 | context / popup menu, menu bar | gcchrome.cpp:728 | gccommands.cpp:2724 case | PASS |
| `CM_STOPTRACKING` | 40519 | context / popup menu, menu bar | gcchrome.cpp:729 | gccommands.cpp:2707 case | PASS |
| `CM_COPYPATH` | 40520 | context / popup menu, menu bar | gcchrome.cpp:730 | gccommands.cpp:2795 case | PASS |
| `CM_STAGEALL` | 40521 | menu bar | gcchrome.cpp:705 | gccommands.cpp:2558 case | PASS |
| `CM_UNSTAGEALL` | 40522 | menu bar | gcchrome.cpp:706 | gccommands.cpp:2569 case | PASS |
| `CM_LFS_TRACKFILE` | 40523 | context / popup menu | gcviews.cpp:1565 | gccommands.cpp:2463 case | PASS |
| `CM_DETECTGIT` | 40600 | menu bar | gcchrome.cpp:733 | gccommands.cpp:1319 case | PASS |
| `CM_HELP` | 40601 | menu bar | gcchrome.cpp:739 | gccommands.cpp:1338 case | PASS |
| `CM_GITDOCS` | 40602 | menu bar | gcchrome.cpp:741 | gccommands.cpp:1343 case | PASS |
| `CM_LFSDOCS` | 40603 | menu bar | gcchrome.cpp:742 | gccommands.cpp:1344 case | PASS |
| `CM_ABOUT` | 40604 | menu bar | gcchrome.cpp:744 | gccommands.cpp:1347 case | PASS |
| `CM_COPYSHA` | 40700 | context / popup menu | gcviews.cpp:1285 | gccommands.cpp:2421 case | PASS |
| `CM_COPYMESSAGE` | 40701 | context / popup menu | gcviews.cpp:1286 | gccommands.cpp:2422 case | PASS |
| `CM_CHECKOUTCOMMIT` | 40702 | context / popup menu | gcviews.cpp:1273 | gccommands.cpp:1926 case | PASS |
| `CM_BRANCHHERE` | 40703 | context / popup menu | gcviews.cpp:1275 | gccommands.cpp:1869 case | PASS |
| `CM_TAGHERE` | 40704 | context / popup menu | gcviews.cpp:1276 | gccommands.cpp:2049 case | PASS |
| `CM_MERGEINTO` | 40705 | context / popup menu | gcviews.cpp:796 | gccommands.cpp:1978 case | PASS |
| `CM_REBASEONTO` | 40706 | context / popup menu | gcviews.cpp:797 | gccommands.cpp:2021 case | PASS |
| `CM_CHERRYPICK` | 40707 | context / popup menu | gcviews.cpp:1281 | gccommands.cpp:2331 case | PASS |
| `CM_RESETTO` | 40708 | context / popup menu | gcviews.cpp:1283 | gccommands.cpp:2275 case | PASS |
| `CM_REVERT` | 40709 | context / popup menu | gcviews.cpp:1282 | gccommands.cpp:2372 case | PASS |
| `CM_RENAMEBRANCH` | 40710 | context / popup menu | gcviews.cpp:805 | gccommands.cpp:2155 case | PASS |
| `CM_DELETEBRANCH` | 40711 | context / popup menu | gcviews.cpp:806 | gccommands.cpp:2165 case | PASS |
| `CM_DELETETAG` | 40712 | context / popup menu | gcviews.cpp:835 | gccommands.cpp:2209 case | PASS |
| `CM_PUSHTAG` | 40713 | context / popup menu | gcviews.cpp:833 | gccommands.cpp:2247 case | PASS |
| `CM_STASHAPPLY` | 40714 | context / popup menu | gcviews.cpp:841 | gccommands.cpp:2103 case | PASS |
| `CM_STASHPOP` | 40715 | context / popup menu | gcviews.cpp:842 | gccommands.cpp:2104 case | PASS |
| `CM_STASHDROP` | 40716 | context / popup menu | gcviews.cpp:844 | gccommands.cpp:2124 case | PASS |
| `CM_TRACKREMOTE` | 40717 | context / popup menu | gcviews.cpp:803 | gccommands.cpp:1968 case | PASS |
| `CM_CHECKOUTREMOTE` | 40718 | context / popup menu | gcviews.cpp:820 | gccommands.cpp:1946 case | PASS |
| `CM_DELETEREMOTEBRANCH` | 40719 | context / popup menu | gcviews.cpp:824 | gccommands.cpp:2255 case | PASS |
| `CM_SHOWCHANGES` | 40720 | context / popup menu | gcviews.cpp:1270 | gccommands.cpp:2449 case | PASS |
| `CM_CHECKOUTREF` | 40721 | context / popup menu | gcviews.cpp:792 | gccommands.cpp:1905 case | PASS |
| `CM_OPENCONTAINING` | 40722 | message banner button | gcframe.cpp:1720 | gccommands.cpp:1760 case | PASS |
| `CM_NAV_PARENT` | 40800 | accelerator | gcframe.cpp:355 | gccommands.cpp:1687 case | PASS |
| `CM_NAV_CHILD` | 40801 | accelerator | gcframe.cpp:356 | gccommands.cpp:1688 case | PASS |
| `CM_NAV_BACK` | 40802 | accelerator | gcframe.cpp:357 | gccommands.cpp:1710 case | PASS |
| `CM_NAV_FORWARD` | 40803 | accelerator | gcframe.cpp:358 | gccommands.cpp:1720 case | PASS |
| `CM_NEXTTAB` | 40804 | accelerator | gcframe.cpp:353 | gccommands.cpp:1730 case | PASS |
| `CM_PREVTAB` | 40805 | accelerator | gcframe.cpp:354 | gccommands.cpp:1731 case | PASS |
| `CM_NEXTPANE` | 40806 | accelerator | gcframe.cpp:362 | gccommands.cpp:1738 case | PASS |
| `CM_PREVPANE` | 40807 | accelerator | gcframe.cpp:363 | gccommands.cpp:1739 case | PASS |
| `CM_ESCAPE` | 40808 | accelerator | gcframe.cpp:364 | gccommands.cpp:1475 case | PASS |
| `CM_FOCUSCOMMIT` | 40809 | accelerator | gcframe.cpp:327 | gccommands.cpp:1742 case | PASS |
| `CM_HELPF1` | 40810 | accelerator | gcframe.cpp:365 | gccommands.cpp:1339 case | PASS |
| `CM_B_DISMISS` | 41000 | band / bar control | gcframe.cpp:1776 | gccommands.cpp:1359 case | PASS |
| `CM_B_CREATEBRANCH` | 41001 | message banner button | gcframe.cpp:1693 | gccommands.cpp:1407 case | PASS |
| `CM_B_OPTIMIZE` | 41002 | message banner button | gcframe.cpp:1739 | gccommands.cpp:1411 case | PASS |
| `CM_B_DETAILS` | 41003 | band / bar control | gcprogress.cpp:2383 | gccommands.cpp:1414 case | PASS |
| `CM_B_COPYERROR` | 41004 | band / bar control | gcprogress.cpp:2405 | gccommands.cpp:1451 case | PASS |
| `CM_B_CANCEL` | 41005 | band / bar control | gcprogress.cpp:2372 | gccommands.cpp:1457 case | PASS |
| `CM_B_CLOSEPANEL` | 41006 | band / bar control | gcprogress.cpp:2413 | gccommands.cpp:1474 case | PASS |
| `CM_B_SHOWONLY` | 41007 | band / bar control | gcchrome.cpp:280 | gccommands.cpp:1488 case | PASS |
| `CM_B_AMEND` | 41009 | band / bar control | gcchrome.cpp:313 | gccommands.cpp:1533 case | PASS |
| `CM_B_PUSHAFTER` | 41010 | band / bar control | gcchrome.cpp:320 | gccommands.cpp:1571 case | PASS |
| `CM_B_COMMITOPTS` | 41011 | band / bar control | gcchrome.cpp:328 | gccommands.cpp:1577 case | PASS |
| `CM_B_IDENTITY` | 41012 | band / bar control | gcchrome.cpp:298 | gccommands.cpp:1638 case | PASS |
| `CM_B_LOADMORE` | 41013 | band / bar control | gcframe.cpp:1602 | gccommands.cpp:1642 case | PASS |
| `CM_B_BRANCHSCOPE` | 41014 | band / bar control | gcviews.cpp:1314 | gccommands.cpp:1505 case | PASS |
| `CM_B_ORDER` | 41015 | band / bar control | gcviews.cpp:1325 | gccommands.cpp:1517 case | PASS |
| `CM_B_STAGEALL_S` | 41019 | list header button | gcchrome.cpp:231 | gccommands.cpp:1645 case | PASS |
| `CM_B_STAGESEL_S` | 41020 | list header button | gcchrome.cpp:231 | gccommands.cpp:1651 case | PASS |
| `CM_B_UNSTAGEALL_S` | 41021 | list header button | gcchrome.cpp:230 | gccommands.cpp:1648 case | PASS |
| `CM_B_UNSTAGESEL_S` | 41022 | list header button | gcchrome.cpp:230 | gccommands.cpp:1658 case | PASS |
| `CM_B_STOPREADS` | 41025 | message banner button | gcframe.cpp:1667 | gccommands.cpp:1396 case | PASS |
| `CM_B_TRUST` | 41026 | message banner button | gcframe.cpp:1713 | gccommands.cpp:1364 case | PASS |
| `CM_TB_MORE` | 41027 | toolbar overflow button | gcchrome.cpp:82 | gccommands.cpp:1668 case | PASS |
| `CM_TB_HIDE` | 41029 | context / popup menu | gcchrome.cpp:905 | gcchrome.cpp:753 compare | PASS |
| `CM_TB_SHOWALL` | 41030 | context / popup menu | gcchrome.cpp:906 | gcchrome.cpp:764 compare | PASS |
| `CM_B_SHOWMSG` | 41031 | band / bar control | gcprogress.cpp:2392 | gccommands.cpp:1462 case | PASS |
| `CM_PROGRESS_SHOW` | 41032 | menu bar | gcchrome.cpp:663 | gccommands.cpp:1470 case | PASS |

## 2. Every shown shortcut is the command's key

| String | Shortcut | Command | Item | Result | How |
|---|---|---|---|---|---|
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | context / popup menu | PASS | accelerator gcframe.cpp:333 |
| `IDS_M_BRANCH` | Ctrl+Shift+B | `CM_BRANCH` | menu bar | PASS | accelerator gcframe.cpp:333 |
| `IDS_M_CHECKOUT` | Ctrl+Shift+U | `CM_CHECKOUT` | menu bar | PASS | accelerator gcframe.cpp:338 |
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
| `IDS_M_HELPCONTENTS` | F1 | `CM_HELP` | menu bar | FAIL | no accelerator |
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
| `IDS_L_WELCOMEHINT` | File > Recent Repositories | menu File (IDS_M_FILE) > submenu IDS_M_RECENT (gcchrome.cpp BuildMenu) | PASS |

## 4. No help of the Git Client

| Where | Text | Note | Result |
|---|---|---|---|
| `IDS_L_HELPMISSING` | The help file is not installed. | MENTIONS HELP | FAIL |
| `IDS_M_HELP` | &Help | not about a help file | PASS |
| `IDS_M_HELPCONTENTS` | Git Client &Help\tF1 | MENTIONS HELP | FAIL |
| `gcchrome.cpp:422` | case CM_HELP: | code reference | FAIL |
| `gcchrome.cpp:423` | case CM_HELPF1: | code reference | FAIL |
| `gcchrome.cpp:739` | item(help, CM_HELP, IDS_M_HELPCONTENTS); | code reference | FAIL |
| `gcchrome.cpp:739` | item(help, CM_HELP, IDS_M_HELPCONTENTS); | code reference | FAIL |
| `gccmds.h:91` | CM_HELP, | code reference | FAIL |
| `gccmds.h:130` | CM_HELPF1, | code reference | FAIL |
| `gccommands.cpp:1340` | if (!SalamanderGeneral->OpenHtmlHelp(HWindow, HHCDisplayTOC, 0, TRUE)) | code reference | FAIL |
| `gccommands.cpp:1338` | case CM_HELP: | code reference | FAIL |
| `gccommands.cpp:1339` | case CM_HELPF1: | code reference | FAIL |
| `gccommands.cpp:1341` | ShowInfo(GcStr(IDS_L_HELPMISSING)); | code reference | FAIL |
| `gcframe.cpp:365` | {FVIRTKEY, VK_F1, CM_HELPF1}, | code reference | FAIL |
| `gitclient.cpp:391` | SalamanderGeneral->SetHelpFileName("gitclient.chm"); | code reference | FAIL |
| `gitclient.cpp:355` | return SalamanderGeneral->OpenHtmlHelp(parent, HHCDisplayContext, 0, FALSE); | code reference | FAIL |
| `gitclient.cpp HelpForMenuItem` | returns FALSE (no help of its own) | Plugins > Git Client items in the help mode | FAIL |

## 5. Plugins > Git Client (main window)

| Item | Hot key | Command | Handler | Result |
|---|---|---|---|---|
| Open &Repository... | 0 | `GC_MENUCMD_OPENNEW` | ExecuteMenuItem case | PASS |
| &Clone... | 0 | `GC_MENUCMD_CLONE` | ExecuteMenuItem case | PASS |
| &Initialize Repository... | 0 | `GC_MENUCMD_INIT` | ExecuteMenuItem case | PASS |

## Ids not offered by an item (sent by code, or reserved)

`CM_COPYFILES`, `CM_B_FIRST`, `CM_B_SORT`, `CM_B_WELCOME_OPEN`, `CM_B_WELCOME_CLONE`, `CM_B_WELCOME_INIT`, `CM_B_LFSINSTALL`, `CM_B_RELOAD`, `CM_TB_SETTINGS`
