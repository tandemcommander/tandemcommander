# Quickstart - 437

From `tools/backlog-app/`:

```text
npm run check                                   -> typecheck, lint, format, vitest: 0 failed
npx vitest run packages/server/test/planning.test.ts   -> the feature 437 block passes
npm run build && npx playwright test e2e/us10-auto-apply.spec.ts e2e/us9-planning.spec.ts
```

Manual (optional, the maintainer): `bin/start-backlog-app.sh`, open an item's conversation, tick
*Auto-apply*, ask Claude to record a decision: the reply ends with "Auto-applied: Change a section -
Decisions"; the tray lists the change; Undo takes it back.
