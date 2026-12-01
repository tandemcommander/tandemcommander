# Data model - 437

All additions are optional with defaults; files written before this feature parse unchanged.

## Settings (`settings.json`)

| Field | Type | Default | Meaning |
|---|---|---|---|
| `chatAutoApply` | boolean | false | The stored default of *Auto-apply* for conversations without their own choice |

## Conversation (`chats/<slug>.json`)

| Field | Type | Default | Meaning |
|---|---|---|---|
| `autoApply` | boolean or null | null | The conversation's own choice; null = the stored default |
| `autoApplyTold` | boolean or null | null | The mode last told to Claude; null = not told yet |

Effective mode = `autoApply ?? settings.chatAutoApply`. A reset makes a new conversation with both
null.

## Proposal (inside a conversation)

| Field | Type | Default | Meaning |
|---|---|---|---|
| `auto` | object or null | null | The automatic apply of this proposal; null = none was attempted |
| `auto.state` | `pending` / `applied` / `skipped` | - | waiting for its turn / applied automatically / not applied |
| `auto.reason` | string or null | - | why it was skipped (null otherwise) |
| `auto.at` | ISO string | - | when the state was set |

State transitions:

```text
(turn done, mode on at send and end, proposal valid and open)
  open, auto=null -> open, auto=pending -> applied, auto=applied
                                        -> open|refused, auto=skipped(reason)   (stale, refused, frozen, gate, error)
                                        -> (decided by the maintainer meanwhile) auto=null, left as decided
(app restart with auto=pending)         -> open, auto=skipped("the app stopped during the automatic apply ...")
(turn stopped/failed, mode on)          -> open, auto=skipped("the reply did not finish")
(mode on at end only)                   -> open, auto=skipped("Auto-apply was off when the message was sent")
(invalid block)                         -> invalid, auto=null (shown as today)
```

A skipped proposal's `rev` advances (it is reported to Claude once); a later manual decision
advances it again.
