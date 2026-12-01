# Quickstart - validate 439

From `tools/backlog-app`:

1. `npm test` - vitest, all projects green; the new `estimateProgress` cases (review at 3x its
   share: overrun 2x the share, remaining not the stalled 11.5 min, basis "estimate exceeded"
   without "own pace"; growth after 10 min; last phase; continuity at 95 % / 99 %), the snapshot case
   and the component test of the progress head.
2. `npm run check` - typecheck, eslint, prettier, tests.
3. The measurement script of `fix-log.md` (`node specs/439-stalled-estimate/probe/measure.ts`, imports the estimator by a
   relative path): before 93 % / 9.3-12.7 min with "own pace"; after the overrun texts with the
   excess growing 1:1 with the time in the phase.
4. Negative control: the new review-3x test fails on the estimator of `main` (run it against the
   old file in a copy).
