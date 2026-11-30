# UI contract - the conversation page (feature 435)

Supersedes FR-014 of `specs/371-backlog-app-live-editing/spec.md` ("opens the conversation page in a
new browser window without the app's frame, using the whole page").

## Address and navigation

- The page's address stays `/items/<slug>/chat`.
- *Chat about this item* (item page) and *Open the conversation* (the note about open proposals) are
  links with `href="/items/<slug>/chat"` and no `target`: a plain click navigates in the same window
  inside the app; a middle click or Ctrl+click is the browser's (a new tab).
- Back returns to the page the conversation was opened from.

## Structure (accessibility tree)

- The app's frame: header, `navigation "Main"`, exactly one `main`.
- Inside `main`: `region "The item"` (the essentials, `h1` = the item's title), `log "The conversation"`,
  the composer (`textbox "Your message"`).
- The run dashboard keeps `region "Chat about the run"` around the same transcript and composer.

## Layout

- The essentials, the transcript list and the composer keep to the reading column
  (`data-model.md`); borders and the transcript's scroll area span the page.
- The page fills `main`; the transcript is its one vertical scroll area (feature 419); nothing
  scrolls sideways; `pre` and `table` of a reply scroll inside the column.
