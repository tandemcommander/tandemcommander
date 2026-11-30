# Quickstart - validating 435

From `tools/backlog-app` (Node 24, Edge installed):

```text
npm run check                                  -> typecheck, lint, format, vitest: 0 failures
npm run build                                  -> the web client built into packages/web/dist
npx playwright test e2e/chat-frame.spec.ts     -> 2 passed (frame, Back, Ctrl+click; 60-80 chars per line, no sideways scroll)
npx playwright test e2e/us4-chat.spec.ts e2e/us9-planning.spec.ts e2e/us7-live-dashboard.spec.ts e2e/us8-live-layout.spec.ts
                                               -> all passed
npx playwright test                            -> the whole suite passed
```

By hand (optional): `bin/start-backlog-app.sh`, open an item, *Chat about this item*: the
conversation shows inside the frame; Back returns to the item; Ctrl+click opens a tab; on a wide
monitor the replies keep to a centred column.
