state: not-sent

Thank you for the request!

The next version of the Markdown Viewer reads the open file again (feature 430):

- **View > Refresh (F5)** reads the file from disk again and shows the new text.
- **View > Automatic Refresh** (also a checkbox in the plug-in's *Configuration*) makes every open
  Markdown Viewer window reload its file by itself shortly after the file changes on disk - a live
  preview while an AI agent or an editor keeps writing to it. A burst of writes gives one reload;
  a file that is being saved (locked) is tried again a few times before the viewer reports it.
  The option is off by default and applies to all viewer windows at once.
- **The reading place is kept.** A reload - and also a change of the color scheme, the page width,
  View Source and the other view options - keeps the page scrolled where it was, so you keep reading
  where you were; text added at the end does not move the view.

Limits: while Automatic Refresh is on and a file is shown, the folder that holds the file cannot be
renamed through its parent (the viewer watches the folder, as every folder watch does), and an
editor that saves by renaming a temporary file over the open file can very rarely meet the moment
of a reload and report an error - saving again works. The Code Viewer does not refresh yet.
