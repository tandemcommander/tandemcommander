# Gates before3 -> after5
Pairs compared: 820; without an inventory on one side: 0; paint timings: before 298, after 298.

## BLANK (5)
- core-config-panels-combo-focused-crop dark: edges 4583 -> 3171 (0.69); largest colour 0.437 -> 0.488; notes: crop of the whole capture, control rectangle 313,119,678,140 + 8 px; PrintWindow
- core-config-panels-combo-focused-surface dark: edges 4583 -> 3171 (0.69); largest colour 0.437 -> 0.488; notes: crop of the whole capture, control rectangle 313,119,678,140 + 8 px; read from the window's own surface (BitBlt)
- core-state-button-default-focused dark: edges 711 -> 473 (0.67); largest colour 0.498 -> 0.498; notes: crop of the whole capture, control rectangle 37,112,112,135 + 6 px; WM_NEXTDLGCTL to OK; style BS_DEFPUSHBUTTON; the thread's focus is on this control: True
- core-state-combo-droplist-focused dark: edges 4214 -> 2802 (0.66); largest colour 0.437 -> 0.494; notes: crop of the whole capture, control rectangle 313,119,678,140 + 6 px; CBS_DROPDOWNLIST focused (WM_NEXTDLGCTL); the thread's focus is on this control: True; client area from the window DC: PrintWindow 
- ftp-dlg-connect default: edges 16032 -> 9274 (0.58); largest colour 0.431 -> 0.516; notes: #32770; title 'Connect to FTP Server'; the probe set the FTP bookmarks and histories aside (default list)

## INVENTORY (2)
- core-dlg-about dark: lost []; extra []; texts changed [(('Static', '6253'), ['This is the latest version (checked 17. prosince 2026).'], ['This is the latest version (checked 16. prosince 2026).'])]
- core-dlg-about default: lost []; extra []; texts changed [(('Static', '6253'), ['This is the latest version (checked 17. prosince 2026).'], ['This is the latest version (checked 16. prosince 2026).'])]

## PERF (2; threshold +10 % and > 1.0 ms)
- core-menu-edit-advanced default: 3.03 ms -> 4.54 ms (+50 %)
- core-state-checkbox-disabled-checked default: 12.70 ms -> 14.56 ms (+15 %)

## CONTROL (4 captures; a child painted before, under half its edges after)
- core-config-external-archivers-locations default: Button id 2 at 528,712,603,735: edges 549 -> 0; Button id 9 at 610,712,685,735: edges 501 -> 0; ScrollBar id 10 at 676,725,693,742: edges 67 -> 0
- core-config-viewers default: Button id 2 at 528,712,603,735: edges 549 -> 0; Button id 5 at 446,712,521,735: edges 466 -> 0; Button id 9 at 610,712,685,735: edges 501 -> 0; ScrollBar id 10 at 676,725,693,742: edges 67 -> 0
- ftp-dlg-connect default: Button id 1 at 298,262,373,285: edges 617 -> 0; Button id 2 at 463,262,538,285: edges 549 -> 0; Button id 569 at 295,168,391,188: edges 499 -> 0; Button id 570 at 280,205,355,228: edges 681 -> 0; Button id 572 at 17,262,92,285: edges 512 -> 0; Button id 573 at 100,262,175,285: edges 242 -> 0; Button id 574 at 182,262,257,285: edges 233 -> 0; Button id 575 at 380,262,455,285: edges 512 -> 0; Button id 9 at 545,262,620,285: edges 501 -> 0; Edit id 568 at 359,145,620,165: edges 462 -> 0; Edit id 571 at 359,207,620,227: edges 932 -> 0; Static id 577 at 295,148,354,161: edges 242 -> 0; Static id 578 at 394,171,618,184: edges 420 -> 0
- peviewer-config dark: ListBox id 8700 at 19,59,177,270: edges 1848 -> 729

## MISSING (0)

## NOT DRIVEN after, captured before (0)

VERDICT: GATES FAILED
