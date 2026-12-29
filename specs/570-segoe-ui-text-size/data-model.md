# Data model

| Value | Rule |
|---|---|
| Interface font (menus, panels, bars, tooltips) | the font of Windows for the DPI; height limited to 13.5 points |
| Text size in points of a dialog, *wanted* | height of the message font of Windows at the DPI, in points, rounded, 9 to 13 |
| Text size of a dialog, *used* | the largest from *wanted* down to 7 at which template size x base units + frame fits the work area of the monitor; 7 when none does |
| Child dialog (page, embedded part) | the size of the dialog it stands in |
| Property sheet | one size for the frame and all pages |
| Derived fonts (heading, bold, wordmark) | a fixed ratio to one of the above |

Nothing new is stored. Stored window sizes stay in pixels; a dialog is never made smaller than its present template needs.
