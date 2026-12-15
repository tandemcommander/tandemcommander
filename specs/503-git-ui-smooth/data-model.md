# Data model - 503

UI-thread state only; nothing is stored.

| Entity | Where | Fields | Rules |
|---|---|---|---|
| `CSalGitPaced<T>` | salgitprogress.h | `Shown`, `Since`, `Has` | `Feed(want, now, minMs, urgent)`: changes only when urgent, first, or `now - Since >= minMs` |
| `CSalGitBarPace` | salgitprogress.h | `Step`, `Value` (-1 = activity) | per step monotonic; reset at a step change; stopping shows activity, keeps the value |
| `CSalGitShowHold` | salgitprogress.h | `ShownAt` | `Step(wanted, now)` true while wanted or less than `SALGIT_MIN_SHOWN_MS` since shown |
| run pace | `CGcOpRun` | phase, percent label, detail paced; bar | updated by `GcRunShown` at each tick |
| lingering window | `CGcFrame::PwLinger` | hwnd, until, tab id | destroyed at `until`, on tab switch, new window, minimised, after a modal loop |
| veil fade | `CGcVeil` | alpha, from, to, start, blocking | 150 ms in, 200 ms out; none without animations |
| strip hold | `CGcFrame` | hold, run, tab | as the window's hold |
| look of the lock | `CGcFrame::LockShown` | = veil shown | toolbar / commit bar enabled look |

Constants: `SALGIT_MIN_SHOWN_MS 1000`, `SALGIT_PHASE_DWELL_MS 800`, `SALGIT_NUMBER_PACE_MS 250`, `SALGIT_VEIL_FADE_IN_MS 150`, `SALGIT_VEIL_FADE_OUT_MS 200`, `SALGIT_STRIP_DELAY_MS 300`.
