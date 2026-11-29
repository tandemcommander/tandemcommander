state: not-sent

Thank you for the suggestions! All three are in the next version (feature 432). F3 on a text file
opens the Code Viewer, and that is where they apply.

1. **The Find window's text.** After *Find Files* with *Containing* "test", F3 on a found file opens
   the Code Viewer, and the next F3 searches "test" at once, with the same *Case sensitive* and *Whole
   words*. This follows the option *Set Find in the Internal Viewer to search grepped text from the
   Find Files dialog* (Configuration > Internal Viewer, on by default). A *Containing* text searched
   as hex digits or as a regular expression is not taken over, because it would search for
   something else.
2. **The last search is remembered.** A Code Viewer window opened later from a panel starts with
   the text searched last, in the Code Viewer or in the internal viewer (F3 / Alt+F3). The text is
   also kept for the next start of the program.
3. **The pre-filled text is selected.** Ctrl+F opens the Find dialog with the previous text selected,
   so typing or pasting replaces it.

Limits: a text longer than 200 bytes in UTF-8 (about 66 Chinese or Japanese characters) is searched
in its window but is not remembered for the next one. The Markdown Viewer keeps its own search per
window.
