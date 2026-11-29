# Data model - 429

## Item folder (repository, `backlog/items/<slug>/`)

```text
desc.md            header + body; body may now hold ## Decisions (after Expected, before Approach)
issue.md reply.md  unchanged
evidence/          unchanged
attachments/       NEW - flat, files only; added and removed only through backlog.py attach / detach
```

### Decisions section

- Heading `## Decisions`; optional for every type; at most once; place after *Expected*.
- Content: Markdown; a list is recommended: `- <statement> - <why> (YYYY-MM-DD)`.
- Count shown on board / item = number of lines matching `^[-*] ` (top-level list entries).
- Written only by the maintainer (app proposals, section editor, `backlog.py body`); a run never
  changes it.

### Attachment

| Field | Rule |
|---|---|
| name | NFC; 1-120 characters; no control characters, no `<>:"/\|?*`; not starting with `.`; not ending with `.` or space; base name (before the first `.`) not `CON PRN AUX NUL COM1-9 LPT1-9` (case-insensitive); unique in the item by `casefold()` |
| bytes | stored unchanged; size 1 .. 10,485,760 |
| per item | at most 100 files, at most 26,214,400 bytes in total |
| kind (derived) | `image` for `.png .jpg .jpeg .gif .webp .bmp`; `text` when the bytes decode as UTF-8 (first 64 KiB, no NUL) ; else `binary` |

## Conversation (app state, `.git/tandem-backlog-app/chats/<slug>.json`)

`ConversationSchema` of 371 plus:

| Field | Type | Note |
|---|---|---|
| `proposals` | `Proposal[]` | default `[]` (files of 371 load unchanged) |
| `reported` | `number` | the highest proposal `rev` already told to Claude (outcomes block) |

`TurnSchema` plus `attachments: string[]` (default `[]`): names attached with the message.

### Proposal

| Field | Type | Note |
|---|---|---|
| `id` | string | `<turn>.<n>` (n = 1-based block index in the reply) |
| `turn` | int | the turn whose reply carried it |
| `kind` | `section` \| `fields` \| `new-item` \| `invalid` | |
| `reason` | string | Claude's one-line reason (max 300) |
| `payload` | object | by kind, see `contracts/proposals.md` |
| `seen` | object | taken by the server at turn end: section text (or null) / field values |
| `state` | `open` \| `applied` \| `dismissed` \| `refused` \| `invalid` | |
| `outcome` | string \| null | refusal reason, invalid reason, or the new item's slug |
| `applied` | object \| null | the payload actually applied (after an edit) |
| `rev` | int | increases on every state change (drives the outcomes block) |
| `at` / `decidedAt` | ISO strings | |

State transitions: `open → applied | dismissed`; `open → refused` (stale or tool refusal; it may
be applied again after an edit → `applied`); `invalid` is final. A reset archives the
conversation with its proposals.

## Board / item read model additions (`backlog.py show/board --json`)

- `files.attachments: [{name, size}]` (show), `attachments: <count>` and `decisions: <count>` per
  board item row.
