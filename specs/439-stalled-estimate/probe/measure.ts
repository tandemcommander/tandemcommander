// Feature 439: the estimate of a run in review lasting 0.5x - 4x its expected share. Run: node specs/439-stalled-estimate/probe/measure.ts
import { estimateProgress } from "../../../tools/backlog-app/packages/shared/src/runs/run-progress.ts";
const median = 7200; // 2 h median
const reviewStartElapsed = 0.88 * median; // review starts on schedule
const now = 10_000_000_000;
for (const mult of [0.5, 1, 2, 3, 4]) {
  const inPhase = mult * 0.12 * median;
  const elapsed = reviewStartElapsed + inPhase;
  const p = estimateProgress({ phase: "review", kind: "item", phaseStartedMs: now - inPhase * 1000, tasks: null,
    elapsedSeconds: elapsed, history: { medianSeconds: median, count: 40 }, nowMs: now });
  console.log(`review ${mult}x weight: elapsed ${(elapsed/60).toFixed(0)} min, ${Math.round(p.fraction*100)} %, remaining ${(p.remainingSeconds/60).toFixed(1)} min, basis "${p.basis}"`);
}
