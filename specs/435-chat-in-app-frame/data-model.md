# Data model - 435

No data changes: nothing is stored, sent or read differently. The server, the conversation's
transcript, the proposals and the attachments are untouched.

## UI entity: the reading column

| Property | Value |
|---|---|
| Defined | once, `--reading-column` and `.reading-column` in `tools/backlog-app/packages/web/src/index.css` |
| Width | `min(100%, 32rem)`, centred (`margin-inline: auto`) |
| Used by | the item's essentials (conversation page), the transcript list, the composer (`ChatPanel` - also the dashboard's *Chat* view) |
| Rule | a prose line of a reply holds 60-80 characters on a wide window; wide `pre` / `table` scroll inside it |
