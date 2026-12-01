// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The Narrative view of the run dashboard (feature 438): the run told the way a person
 * explains it to a manager - short plain-language messages, oldest first, each in a bubble of its
 * own with an infographic: an icon for the kind of work (in the colour of its outcome; a failure, a
 * stop and a pause have their own), the phase with its place in the flow, and for counted work one
 * mark per step coloured by its result with the count line. The language control writes the app's
 * setting; a switch tells only the messages that come after it (each bubble keeps the language it
 * was first told in). While the run lives the list follows its end like the Story view.
 */

import {
  ArrowDownIcon,
  BookOpenIcon,
  BotIcon,
  FileTextIcon,
  FlagIcon,
  FlaskConicalIcon,
  GitCommitHorizontalIcon,
  GlobeIcon,
  HammerIcon,
  LanguagesIcon,
  LightbulbIcon,
  ListTodoIcon,
  LoaderIcon,
  MonitorIcon,
  OctagonXIcon,
  PauseIcon,
  PencilLineIcon,
  RotateCwIcon,
  ScanSearchIcon,
  TriangleAlertIcon,
  type LucideIcon,
} from "lucide-react";
import { useQuery } from "@tanstack/react-query";
import { memo, useEffect, useMemo, useRef, useState } from "react";
import { Virtuoso, type VirtuosoHandle } from "react-virtuoso";
import {
  localClock,
  narrate,
  NARRATIVE_FLOW,
  NARRATIVE_LANGUAGE_NAMES,
  NARRATIVE_LANGUAGES,
  phaseName,
  type BeatKind,
  type BeatMark,
  type BeatTone,
  type NarrativeLanguage,
  type NarrativeStamps,
  type StoryEntry,
} from "@backlog-app/shared";
import { NativeSelect } from "@/components/ui/primitives.tsx";
import { ApiFailure, apiCall, apiGet } from "@/lib/api.ts";
import { useNarrativeLanguage } from "@/lib/queries.ts";
import { cn } from "@/lib/utils.ts";
import { stampsFor, tellNarrative, type Bubble } from "./narrative-model.ts";
import { useFollowEnd } from "./use-follow-end.ts";

/** The icon of each kind of work. */
const ICONS: Readonly<Record<BeatKind, LucideIcon>> = {
  phase: FlagIcon,
  study: BookOpenIcon,
  edit: PencilLineIcon,
  build: HammerIcon,
  check: FlaskConicalIcon,
  probe: MonitorIcon,
  review: ScanSearchIcon,
  agent: BotIcon,
  docs: FileTextIcon,
  commit: GitCommitHorizontalIcon,
  backlog: ListTodoIcon,
  translate: LanguagesIcon,
  lookup: GlobeIcon,
  decision: LightbulbIcon,
  limit: PauseIcon,
  restart: RotateCwIcon,
  problem: TriangleAlertIcon,
  stop: OctagonXIcon,
};

/** The bubble and its icon in each tone (theme tokens, both themes). */
const TONES: Readonly<Record<BeatTone, { bubble: string; icon: string }>> = {
  progress: {
    bubble: "border-primary/40 bg-primary/5",
    icon: "border-primary/50 bg-primary/12 text-primary",
  },
  ok: { bubble: "border-border bg-card", icon: "border-ok/40 bg-ok/12 text-ok" },
  warn: { bubble: "border-warn/50 bg-warn/6", icon: "border-warn/50 bg-warn/12 text-warn" },
  fail: {
    bubble: "border-bad/60 bg-bad/8 border-l-4",
    icon: "border-bad bg-bad text-destructive-foreground",
  },
  pause: { bubble: "border-warn/60 bg-warn/8 border-dashed", icon: "border-warn bg-warn/20 text-warn" },
};

/** The colour of each mark. */
const MARKS: Readonly<Record<BeatMark, string>> = {
  ok: "bg-ok",
  fail: "bg-bad",
  fixed: "bg-bad/35 ring-1 ring-ok ring-inset",
  expected: "bg-muted-foreground/45",
  warn: "bg-warn",
  attention: "bg-warn ring-1 ring-primary ring-inset",
  running: "bg-primary/60 animate-pulse motion-reduce:animate-none",
};

/** Most marks drawn (the rest is "+n"). */
const MAX_MARKS = 30;

/**
 * The phase of a bubble and, for a phase of the flow, its place in it.
 *
 * @param props - The phase beat's phase, its language and whether it is a phase bubble.
 * @returns The element.
 */
function PhaseChip({ bubble }: { /** The bubble. */ bubble: Bubble }) {
  const { beat, language } = bubble;
  const index = beat.phase === "done" ? NARRATIVE_FLOW.length : NARRATIVE_FLOW.indexOf(beat.phase);
  return (
    <span className="flex items-center gap-2">
      <span
        className={cn(
          "rounded-full px-2 text-[11px] leading-5 font-semibold",
          beat.phase === "stopped" ? "bg-bad/14 text-bad" : "bg-primary/10 text-primary",
        )}
      >
        {phaseName(beat.phase, language)}
      </span>
      {beat.kind === "phase" && index >= 0 ? (
        <span
          className="flex items-center gap-0.5"
          role="img"
          aria-label={`${Math.min(index + 1, NARRATIVE_FLOW.length)} / ${NARRATIVE_FLOW.length}`}
        >
          {NARRATIVE_FLOW.map((p, i) => (
            <span
              key={p}
              className={cn(
                "h-1.5 rounded-full",
                i === index ? "w-4 bg-primary" : "w-1.5",
                i < index ? "bg-primary/70" : i > index ? "bg-muted-foreground/25" : "",
              )}
            />
          ))}
        </span>
      ) : null}
    </span>
  );
}

/**
 * The marks of counted work and the count line.
 *
 * @param props - The bubble.
 * @returns The element, or null.
 */
function Marks({ bubble }: { /** The bubble. */ bubble: Bubble }) {
  const marks = bubble.beat.marks;
  if (marks.length === 0 && !bubble.caption) return null;
  return (
    <div className="mt-1.5 flex flex-wrap items-center gap-x-2 gap-y-1">
      {marks.length > 0 ? (
        <span className="flex flex-wrap items-center gap-0.5" aria-hidden>
          {marks.slice(0, MAX_MARKS).map((m, i) => (
            <span key={i} className={cn("size-2.5 rounded-[3px]", MARKS[m])} />
          ))}
          {marks.length > MAX_MARKS ? (
            <span className="ml-0.5 text-[11px] text-muted-foreground">+{marks.length - MAX_MARKS}</span>
          ) : null}
        </span>
      ) : null}
      {bubble.caption ? (
        <span className="text-xs text-muted-foreground tabular-nums">{bubble.caption}</span>
      ) : null}
    </div>
  );
}

/**
 * One message of the narrative.
 *
 * @param props - The bubble.
 * @returns The element.
 */
const NarrativeBubble = memo(function NarrativeBubble({ bubble }: { /** The bubble. */ bubble: Bubble }) {
  const { beat, language, text } = bubble;
  const tone = TONES[beat.tone];
  const Icon = beat.running ? LoaderIcon : ICONS[beat.kind];
  const phase = beat.kind === "phase";
  return (
    // Padding, not a margin: a margin collapses out of the virtual list's measured row (feature 419).
    <div className={cn("flex gap-3 px-3", phase ? "pt-4 pb-1.5" : "py-1.5")}>
      <span
        className={cn(
          "mt-1 flex size-8 shrink-0 items-center justify-center rounded-full border",
          phase ? "border-primary/50 bg-primary/12 text-primary" : tone.icon,
          beat.tone === "fail" && "border-bad bg-bad text-destructive-foreground",
        )}
        aria-hidden
      >
        <Icon className={cn("size-4", beat.running && "animate-spin motion-reduce:animate-none")} />
      </span>
      <article
        lang={language}
        data-tone={beat.tone}
        data-kind={beat.kind}
        data-key={beat.key}
        className={cn(
          "max-w-[44rem] min-w-0 flex-1 rounded-2xl rounded-tl-sm border px-3.5 py-2 shadow-xs",
          phase ? "border-primary/30 bg-primary/6" : tone.bubble,
          beat.tone === "fail" && "border-bad/60 bg-bad/8",
        )}
      >
        <div className="mb-0.5 flex flex-wrap items-center justify-between gap-2">
          <PhaseChip bubble={bubble} />
          <time className="text-[11px] text-muted-foreground tabular-nums">
            {beat.at ? localClock(beat.at) : ""}
          </time>
        </div>
        <p className={cn("text-sm", phase && "font-semibold")}>{text}</p>
        <Marks bubble={bubble} />
      </article>
    </div>
  );
});

/**
 * The Narrative view.
 *
 * @param props - The run, its story's entries and whether it is live.
 * @returns The element.
 */
export function NarrativeView({
  runId,
  entries,
  follow,
}: {
  /** The run. */ runId: string;
  /** The story's entries, oldest first. */ entries: StoryEntry[];
  /** Follow the end (live). */ follow: boolean;
}) {
  const { language, setLanguage, pending } = useNarrativeLanguage();
  const list = useRef<VirtuosoHandle>(null);
  const { stuck, stick, scrollerRef, onHeightChanged } = useFollowEnd(follow);
  const beats = useMemo(() => narrate(entries), [entries]);
  const stamps = stampsFor(runId);
  // The languages the run's bubbles were first shown in, wherever that was (the server keeps them).
  // Read afresh every time the view is shown: another tab or browser may have shown bubbles since
  // (review 3). Until the read settles only bubbles the page already knows are told; a failed read
  // is offered again, never replaced by the current language (review 3, S1).
  const stored = useQuery({
    queryKey: ["run", runId, "narrative-stamps"],
    queryFn: ({ signal }) =>
      apiGet<{ stamps: NarrativeStamps }>(`/api/runs/${runId}/narrative-stamps`, signal),
    staleTime: 0,
    refetchOnMount: "always",
    retry: 2,
  });
  const settled = stored.isSuccess && stored.isFetchedAfterMount && !stored.isFetching;
  if (stored.data) stamps.adoptStored(stored.data.stamps);
  // A bubble is told - and its language stamped - only once the chosen language is known.
  const bubbles = useMemo(
    () => (language === null ? null : tellNarrative(beats, stamps, language, settled)),
    [beats, language, settled, stamps],
  );
  // The stamps of new bubbles go to the server (a stamp stored first wins there); a failed send is
  // tried again after a while, and with the next new bubble (review 3) - never on each render. A send
  // the server refused (a 4xx answer, e.g. more stamps than a run's file takes) is not repeated on a
  // timer (438 reviews 2 and 3).
  // A counter, not the clock: a wake must always render again, also within one clock tick (438
  // review 5).
  const [wakes, setWakes] = useState(0);
  useEffect(() => {
    let timer: ReturnType<typeof setTimeout> | undefined;
    // A failed send wakes the view shown now - also when the one that sent was hidden meanwhile.
    const stopWaking = stamps.onWake(() => setWakes((n) => n + 1));
    const unsaved = stamps.takeUnsaved();
    if (unsaved)
      apiCall<{ stamps: NarrativeStamps }>("POST", `/api/runs/${runId}/narrative-stamps`, {
        stamps: unsaved,
      }).catch((error: unknown) => {
        stamps.markUnsaved(error instanceof ApiFailure && error.status >= 400 && error.status < 500);
      });
    else {
      // Held after a failed send: wake when its time comes, however often the view re-renders or is
      // hidden and shown again meanwhile (438 review 4).
      const wait = stamps.retryIn();
      if (wait !== null) timer = setTimeout(() => setWakes((n) => n + 1), wait);
    }
    return () => {
      stopWaking();
      if (timer) clearTimeout(timer);
    };
  }, [bubbles, wakes, runId, stamps]);
  return (
    <div className="flex min-h-0 flex-1 flex-col gap-2">
      <div className="flex flex-wrap items-center gap-3">
        <label className="flex items-center gap-1.5 text-xs">
          <LanguagesIcon className="size-4 text-muted-foreground" aria-hidden />
          Language
          <NativeSelect
            aria-label="Language of the narrative"
            value={language ?? ""}
            disabled={language === null || pending}
            onChange={(e) => setLanguage(e.target.value as NarrativeLanguage)}
            className="w-32"
          >
            {language === null ? <option value="">Loading…</option> : null}
            {NARRATIVE_LANGUAGES.map((l) => (
              <option key={l} value={l} lang={l}>
                {NARRATIVE_LANGUAGE_NAMES[l]}
              </option>
            ))}
          </NativeSelect>
        </label>
        <span className="text-xs text-muted-foreground">A change applies to the messages that follow.</span>
        <span className="ml-auto text-xs text-muted-foreground">
          {bubbles ? `${bubbles.length} ${bubbles.length === 1 ? "message" : "messages"}` : ""}
        </span>
      </div>
      <div
        // The list fills the view and is its one scroll area (feature 419).
        className="relative min-h-0 flex-1 rounded-lg border bg-background"
        aria-label="The narrative of the run"
        role="log"
      >
        {stored.isError && !settled ? (
          <div className="flex items-center gap-2 border-b px-4 py-2 text-sm" role="alert">
            The languages of the messages already shown could not be read; new messages wait for them.
            <button type="button" className="text-primary underline" onClick={() => void stored.refetch()}>
              Try again
            </button>
          </div>
        ) : null}
        {bubbles === null || (bubbles.length === 0 && !settled) ? (
          <p className="p-4 text-sm text-muted-foreground">Loading the narrative…</p>
        ) : bubbles.length === 0 ? (
          <p className="p-4 text-sm text-muted-foreground">
            Nothing to tell yet - the narrative appears as the run works.
          </p>
        ) : (
          <Virtuoso
            ref={list}
            scrollerRef={scrollerRef}
            style={{ height: "100%" }}
            data={bubbles}
            // A value, not a function (feature 419, review 1 - see the Story view).
            followOutput={follow && stuck ? "auto" : false}
            totalListHeightChanged={onHeightChanged}
            initialTopMostItemIndex={follow ? { index: "LAST", align: "end" } : 0}
            computeItemKey={(_, b) => b.beat.key}
            itemContent={(_, bubble) => <NarrativeBubble bubble={bubble} />}
          />
        )}
        {follow && !stuck && bubbles && bubbles.length > 0 ? (
          <button
            type="button"
            onClick={() => {
              stick(true);
              list.current?.scrollToIndex({ index: "LAST", align: "end", behavior: "smooth" });
            }}
            className="absolute right-4 bottom-3 flex items-center gap-1 rounded-full bg-primary px-3 py-1 text-xs font-medium text-primary-foreground shadow-md"
          >
            <ArrowDownIcon className="size-3.5" aria-hidden /> Latest
          </button>
        ) : null}
      </div>
    </div>
  );
}
