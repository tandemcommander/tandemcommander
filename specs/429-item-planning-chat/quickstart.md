# Quickstart / validation - 429

All commands from the repository root unless noted.

## 1. Backlog tool

```sh
python tools/backlog/test_backlog.py            # all pass, new: Decisions, append, attach, detach, check, github-issues
printf '{"base64":"aGVsbG8="}' | bin/backlog.sh --json --input-json - attach <slug> --name note.txt
bin/backlog.sh show <slug> --json               # files.attachments lists note.txt
bin/backlog.sh check                            # TOTAL: 0
```

Expected refusals: a name `CON.txt`, `a/b.png`, `x.` ; an 11 MB file; a second `NOTE.TXT`
(`--on-collision number` stores `NOTE (2).TXT`).

## 2. App tests

```sh
cd tools/backlog-app
npm run check                                   # typecheck, lint, format, vitest
npm run test:e2e                                # Playwright on Edge, fake claude, GitHub fixture
```

## 3. By hand in the app (`bin/start-backlog-app.sh`)

1. Open an item in *Next* → *Chat about this item* → *Hold for planning* (the item shows blocked,
   reason `being planned`).
2. Paste a screenshot into the message box, ask "what is unclear here?" → Claude reads the picture
   and the item, names open points.
3. Agree on a decision → a proposal card for *Decisions* (append) → *Apply* → the item page shows
   the decision first; the tray holds the change; *Undo* restores it.
4. Ask for lower effort → a fields card → *Edit then apply*.
5. Ask to split off a part → a new-item card → *Apply* → an Inbox item linked to the planned one.
6. *Planned - release* → the item is open again.
7. *Import from GitHub* → the open issues with marks → import one → it is in the Inbox; *Assess
   the issue (AI)* on it.

## 4. Autonomous run

`specs/429-item-planning-chat/probe/README.md`: the skill dry-run (steps 3 - 4.2) on three fixture
items - decisions answer a question; a decision against a standing rule (stop, decision item);
no decisions (unchanged input).
