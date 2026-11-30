# Research - 435 chat in the app's frame

## R1 How the conversation opens

- **Decision**: TanStack Router `Link` (`to="/items/$slug/chat"`, `params`) for both *Chat about this
  item* (inside `Button asChild`) and *Open the conversation*.
- **Rationale**: the router's `Link` renders a real `<a href>`, navigates inside the running app on
  a plain click (the frame, the event stream and the caches stay), and leaves a middle click and a
  Ctrl / Shift / Meta click to the browser (a new tab / window) - the item's "by the browser's own
  means". Back / Forward work through the router's history.
- **Alternatives**: a plain `<a href>` without `target` - a full page reload on every click (the
  app's session code is single-use per page, the state stream reconnects); `navigate()` on a button -
  no real link, so no middle click.

## R2 The frame

- **Decision**: remove the `bare` branch of `Layout()`; the conversation page renders inside the
  frame's `<main>` and fills it (`flex min-h-0 flex-1 flex-col`) so that its transcript stays the one
  scroll area (feature 419) and the frame's `main` does not scroll.
- **Rationale**: the frame already does everything the item asks for (header, sidebar, palette,
  shortcuts, banners).
- **Consequences**: the page's own `<main>` would be a second main landmark (axe
  `landmark-no-duplicate-main`) - it becomes a `div`; the essentials' `<header>` inside `<main>` is no
  longer a `banner` landmark - it becomes `<section aria-label="The item">` (a named `region`), and
  the tests address it as a region.

## R3 The reading width

- **Decision**: one class `.reading-column` in `index.css` (`width: 100%; max-width:
  var(--reading-column); margin-inline: auto`) with `--reading-column` defined once; the essentials,
  the transcript list and the composer each wrap their content in it; the outer elements (borders,
  scroll areas) stay full width so the scroll bar sits at the window's edge and the borders span the
  page.
- **Value**: measured at 65ef94bc, a reply paragraph in the app's 14 px Segoe UI averages
  1862 px / 295 characters = 6.3 px per character. A bubble has 12 px padding on each side and a
  1 px border. For 70-80 characters per line the prose needs about 445-505 px, so the column is
  `32rem` (512 px): prose about 486 px, about 77 characters. Verified by the new e2e check (60-80
  characters per rendered line at 1920 px).
- **Alternatives**: `ch` units - `ch` is the width of "0", about 20 % wider than average prose, so
  80ch gives well over 80 characters; a limit on the prose only - the composer and the essentials
  would still span the page, against *Expected*.

## R4 Wide content

- **Finding**: `.prose-backlog pre` (`overflow-x: auto`) and `.prose-backlog table` (`display:
  block; overflow-x: auto`) already scroll inside their box; inside a block column with a maximum
  width they stay inside it (checked by the new e2e test with a 300-character code line and a
  14-column table). `.prose-backlog` has `overflow-wrap: anywhere`.
- **Gap**: the maintainer's own bubble (`self-end`, `whitespace-pre-wrap`) has no width cap and no
  anywhere-wrapping: a long unbroken word would widen it past the column. **Decision**: `max-w-full`
  and `[overflow-wrap:anywhere]` on it.

## R5 The dashboard's Chat view

- **Decision**: no separate change: it renders the same `ChatPanel`, so the column applies. The
  section around it keeps its full-width border (us8's "the chat spans the page" stays true for the
  region), the content inside is centred; us8 gets a check of the column's width and centring.
- **Trap (419)**: us8 measures the composer by `form.parentElement` reaching the view's bottom -
  the inner column must carry the vertical padding so its bottom is the composer's bottom.
