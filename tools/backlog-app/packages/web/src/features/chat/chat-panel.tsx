// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The conversation with Claude about one item as a component (feature 371, made reusable by
 * feature 415): the transcript, the running reply streaming in, the composer, stop and a new
 * conversation. The chat window of an item and the live run's dashboard show it; while the loop
 * works on the item the server gives every message a fresh snapshot of the run (feature 415),
 * and the dashboard offers ready questions. Claude only reads; since feature 429 it plans the item
 * with the maintainer: its replies carry proposals shown as cards (applied only by the
 * maintainer), and the maintainer adds attachments to a message (a pasted screenshot, dropped or
 * chosen files), which are stored with the item first. Since feature 435 the transcript and the
 * composer keep to the reading column (`.reading-column`), centred; the scroll area and the
 * composer's border still span the panel. Since feature 437 an *Auto-apply* switch next to the
 * composer lets the server apply the proposals of each finished reply itself (its default is a
 * stored setting); the texts say what the mode in use does.
 */

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import {
  LoaderIcon,
  MessageSquareTextIcon,
  PaperclipIcon,
  SendIcon,
  SquareIcon,
  Trash2Icon,
  XIcon,
} from "lucide-react";
import { useEffect, useLayoutEffect, useRef, useState } from "react";
import { toast } from "sonner";
import {
  pastedImageName,
  splitReply,
  type ChatContext,
  type Conversation,
  type Item,
  type Proposal,
  type Turn,
} from "@backlog-app/shared";
import { restoreDraft, useDraft } from "@/lib/drafts.ts";
import { useItem, useSettings } from "@/lib/queries.ts";
import { droppedFiles, useAttachFiles } from "@/features/item/attachments.tsx";
import { ProposalCard } from "./proposal-card.tsx";
import { itemReason, useWriteAccess } from "@/features/gate/gate-banner.tsx";
import { Markdown } from "@/components/markdown.tsx";
import { Button } from "@/components/ui/button.tsx";
import { Alert, Skeleton, Textarea } from "@/components/ui/primitives.tsx";
import { apiGet, apiPost, errorText } from "@/lib/api.ts";
import { openStream } from "@/lib/sse.ts";
import { cn, relativeTime } from "@/lib/utils.ts";
import { chatSignature } from "@/features/live/run-views.ts";

/**
 * The conversation of an item.
 *
 * @param slug - The item.
 * @returns The query.
 */
export function useConversation(slug: string) {
  return useQuery({
    queryKey: ["chat", slug],
    queryFn: ({ signal }) => apiGet<Conversation>(`/api/items/${slug}/chat`, signal),
  });
}

/**
 * The item's context.
 *
 * @param slug - The item.
 * @returns The query.
 */
export function useChatContext(slug: string) {
  return useQuery({
    queryKey: ["chat", slug, "context"],
    queryFn: ({ signal }) => apiGet<ChatContext>(`/api/items/${slug}/chat/context`, signal),
  });
}

/** What the stream adds to the running turn. */
interface LiveTurn {
  /** The turn number. */
  turn: number;
  /** The text so far. */
  text: string;
  /** Progress lines so far. */
  progress: { at: string; text: string }[];
}

/**
 * Follows the stream of the running reply.
 *
 * @param slug - The item.
 * @param running - The running turn (from the transcript), or null.
 * @returns The live text and progress, or null.
 */
function useLiveTurn(slug: string, running: Turn | null): LiveTurn | null {
  const queryClient = useQueryClient();
  const [live, setLive] = useState<LiveTurn | null>(null);
  const runningId = running?.id ?? null;
  // A new running turn resets the live text to what the transcript has (adjusted during render,
  // not in the effect).
  const [liveOf, setLiveOf] = useState<number | null>(null);
  if (runningId !== liveOf) {
    setLiveOf(runningId);
    setLive(
      runningId === null
        ? null
        : { turn: runningId, text: running?.assistant ?? "", progress: running?.progress ?? [] },
    );
  }
  useEffect(() => {
    if (runningId === null) return;
    const close = openStream(`/api/items/${slug}/chat/stream`, {
      onEvent: ({ event, data }) => {
        const payload = data as { turn: number; text?: string; whole?: boolean; at?: string; error?: string };
        if (payload.turn !== runningId && event !== "ping") return;
        switch (event) {
          case "delta":
            setLive((l) =>
              l ? { ...l, text: payload.whole ? (payload.text ?? "") : l.text + (payload.text ?? "") } : l,
            );
            break;
          case "progress":
            setLive((l) =>
              l ? { ...l, progress: [...l.progress, { at: payload.at ?? "", text: payload.text ?? "" }] } : l,
            );
            break;
          case "done":
          case "failed":
            void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
            break;
          default:
            break;
        }
      },
    });
    return close;
    // The transcript's running turn is the trigger; its fields are read once at the start.
  }, [slug, runningId, queryClient]);
  return live;
}

/**
 * One turn of the transcript.
 *
 * @param props - The turn and the live text when it is running.
 * @returns The element.
 */
function TurnView({
  turn,
  live,
  slug,
  proposals,
  item,
}: {
  /** The turn. */ turn: Turn;
  /** Live text. */ live: LiveTurn | null;
  /** The item. */ slug: string;
  /** The conversation's proposals. */ proposals: readonly Proposal[];
  /** The item now. */ item: Item | null | undefined;
}) {
  const text = live && live.turn === turn.id ? live.text : turn.assistant;
  const writing = turn.state === "running";
  const progress = live && live.turn === turn.id ? live.progress : turn.progress;
  const [showProgress, setShowProgress] = useState(false);
  return (
    <li className="flex flex-col gap-2" aria-label={`Turn ${turn.id}`}>
      <div
        className="max-w-full self-end rounded-lg bg-primary/10 px-3 py-2 text-sm [overflow-wrap:anywhere] whitespace-pre-wrap"
        aria-label="You"
      >
        {turn.user}
        {turn.attachments.length > 0 ? (
          <div className="mt-1 flex flex-wrap gap-1 text-xs text-muted-foreground" aria-label="Attached">
            {turn.attachments.map((a) => (
              <span key={a} className="rounded border bg-background px-1.5 py-px">
                <PaperclipIcon className="mr-0.5 inline size-3" aria-hidden />
                {a}
              </span>
            ))}
          </div>
        ) : null}
      </div>
      <div className="rounded-lg border px-3 py-2 text-sm" aria-label="Claude">
        {text
          ? splitReply(text).map((part, i) =>
              part.kind === "text" ? (
                part.text.trim() ? (
                  <Markdown key={i}>{part.text}</Markdown>
                ) : null
              ) : (
                <ProposalCard
                  key={i}
                  slug={slug}
                  item={item}
                  raw={part.raw}
                  proposal={
                    writing ? null : (proposals.find((p) => p.id === `${turn.id}.${part.index}`) ?? null)
                  }
                />
              ),
            )
          : null}
        {writing ? (
          <div className="flex items-center gap-2 text-xs text-muted-foreground">
            <LoaderIcon className="size-3 animate-spin motion-reduce:animate-none" aria-hidden /> writing…
          </div>
        ) : null}
        {turn.error ? <Alert tone={turn.state === "stopped" ? "info" : "bad"}>{turn.error}</Alert> : null}
        {progress.length > 0 ? (
          <div className="mt-1">
            <button
              type="button"
              className="text-xs text-muted-foreground hover:underline"
              aria-expanded={showProgress}
              onClick={() => setShowProgress((s) => !s)}
            >
              {progress.length} tool use{progress.length === 1 ? "" : "s"}
            </button>
            {showProgress ? (
              <ul className="mt-1 font-mono text-xs text-muted-foreground">
                {progress.map((p, i) => (
                  <li key={`${p.at}-${i}`} className="truncate">
                    {p.text}
                  </li>
                ))}
              </ul>
            ) : null}
          </div>
        ) : null}
        <div className="mt-1 text-[11px] text-muted-foreground">
          {relativeTime(turn.at)}
          {turn.costUsd !== null ? ` · $${turn.costUsd.toFixed(3)}` : ""}
        </div>
      </div>
    </li>
  );
}

/** How close to its end (px) the log counts as following the conversation. */
const FOLLOW_SLACK = 80;

/**
 * The conversation: transcript, composer, stop and a new conversation. The transcript is the
 * panel's one scroll area; a new message or answer scrolls only it (feature 419: never the page).
 *
 * @param props - The item, an optional row of ready questions, an introduction, the composer's
 *   placeholder, whether the panel is shown, and a listener of what is new in the conversation.
 * @returns The element.
 */
export function ChatPanel({
  slug,
  questions = [],
  intro,
  placeholder = "Ask about this item… (Enter sends, Shift+Enter is a new line)",
  shown = true,
  onSignature,
}: {
  /** The item. */ slug: string;
  /** Ready questions sent with one click. */ questions?: readonly string[];
  /** Text shown before the first message. */ intro?: string;
  /** The composer's placeholder. */ placeholder?: string;
  /** The panel is shown (it stays mounted while another view of the dashboard is). */ shown?: boolean;
  /** Told the conversation's signature once loaded and whenever it changes (`chatSignature`). */
  onSignature?: (signature: string) => void;
}) {
  const queryClient = useQueryClient();
  const conversation = useConversation(slug);
  const turns = conversation.data?.turns ?? [];
  const running = turns.find((t) => t.state === "running") ?? null;
  const live = useLiveTurn(slug, running);
  const item = useItem(slug);
  const attach = useAttachFiles(slug, item.data);
  // Attaching is a change of the item: refused for the frozen item and while the gate is closed
  // (review 429: the composer offered it anyway).
  const access = useWriteAccess();
  const attachBlocked = itemReason(access, slug);
  // Attachments added for the next message (stored with the item already).
  const [pending, setPending] = useState<string[]>([]);
  const [over, setOver] = useState(false);
  const fileInput = useRef<HTMLInputElement>(null);
  /**
   * Stores files with the item and adds them to the next message.
   *
   * @param files - The files with their names.
   */
  const addFiles = async (files: { file: Blob; name: string }[]): Promise<void> => {
    if (files.length === 0) return;
    if (attachBlocked) {
      toast.error(`Cannot attach now: ${attachBlocked}`);
      return;
    }
    const stored = await attach.add(files);
    if (stored.length > 0) setPending((p) => [...new Set([...p, ...stored])]);
  };
  // The message being written is a local draft of the item (feature 435: the conversation is a
  // page of the app now, and Back or the sidebar must not lose it); sending clears it.
  const draftKey = `${slug}.chat`;
  const [text, setText, dropDraft] = useDraft(draftKey, "");
  // Whether this panel is still shown when a send ends (its callbacks run after it unmounted).
  const mounted = useRef(false);
  useEffect(() => {
    mounted.current = true;
    return () => {
      mounted.current = false;
    };
  }, []);
  const [problem, setProblem] = useState<string | null>(null);
  const log = useRef<HTMLDivElement>(null);
  // The log follows the end until the reader scrolls up; a new turn brings it back.
  const following = useRef(true);
  const loaded = conversation.data !== undefined;
  const signature = chatSignature(
    turns.map((t) => (live && live.turn === t.id ? { state: t.state, assistant: live.text } : t)),
  );
  useEffect(() => {
    if (loaded) onSignature?.(signature);
  }, [loaded, signature, onSignature]);
  // A new turn brings the log back to its end at once (in the same layout pass that scrolls).
  const turnsSeen = useRef(0);
  useLayoutEffect(() => {
    if (turns.length > turnsSeen.current) following.current = true;
    turnsSeen.current = turns.length;
    const el = log.current;
    if (el && following.current && shown) el.scrollTop = el.scrollHeight;
  }, [turns.length, live?.text.length, live?.progress.length, shown, loaded]);
  useEffect(() => {
    const el = log.current;
    if (!el || typeof ResizeObserver !== "function") return;
    // Shown again, or the window changed: keep to the end while following.
    const observer = new ResizeObserver(() => {
      if (following.current) el.scrollTop = el.scrollHeight;
    });
    observer.observe(el);
    return () => observer.disconnect();
  }, []);

  const send = useMutation({
    mutationFn: ({ message }: { message: string; composer: boolean }) =>
      apiPost<Turn>(`/api/items/${slug}/chat/messages`, {
        text: message,
        ...(pending.length > 0 ? { attachments: pending } : {}),
      }),
    onMutate: ({ composer }) => {
      setProblem(null);
      // The composer's own text leaves the composer and its stored draft at once (reviews 2 and 3
      // of 435): a panel shown again while the message is on its way (Back, the dashboard) must not
      // offer it as a draft to send twice, and what is typed meanwhile is a new draft that the
      // answer must not wipe. A ready question leaves the draft alone.
      if (composer) {
        setText("");
        dropDraft();
      }
    },
    onSuccess: () => {
      setPending([]);
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
    },
    onError: (error, { message, composer }) => {
      const why = errorText(error);
      setProblem(why);
      if (!composer) return;
      // Not sent: the text comes back, never dropped - before what was typed meanwhile (review 4
      // of 435). This panel shown: into its composer. This panel gone (the maintainer left, or came
      // back to a new panel meanwhile): into the stored draft, which a shown panel of the item
      // takes at once, and a toast says so (it outlives the page; the alert above does not).
      if (mounted.current) setText(text.trim() !== "" ? `${message}\n\n${text}` : message);
      else if (restoreDraft(draftKey, message))
        toast.error(`The message was not sent (${why}); it is back in the conversation's composer.`);
      else
        // Neither a shown composer nor the browser's storage took it: the toast keeps it to copy.
        toast.error(`The message was not sent (${why}), and this browser keeps no drafts.`, {
          description: (
            <span className="block max-h-[50vh] overflow-y-auto whitespace-pre-wrap">{message}</span>
          ),
          duration: Infinity,
        });
    },
  });
  const stop = useMutation({
    mutationFn: () => apiPost(`/api/items/${slug}/chat/stop`, {}),
    onSuccess: () => void queryClient.invalidateQueries({ queryKey: ["chat", slug] }),
    onError: (error) => toast.error(errorText(error)),
  });
  // Feature 437: the conversation's own Auto-apply choice, else the stored default.
  const settings = useSettings();
  // The switch follows the click at once (a controlled checkbox would snap back until the answer);
  // a refusal shows the stored choice again.
  const [clickedAuto, setClickedAuto] = useState<boolean | null>(null);
  const autoApply = clickedAuto ?? conversation.data?.autoApply ?? settings.data?.chatAutoApply ?? false;
  const setAutoApply = useMutation({
    mutationFn: (on: boolean) => apiPost<Conversation>(`/api/items/${slug}/chat/auto-apply`, { on }),
    onSuccess: (fresh) => {
      queryClient.setQueryData(["chat", slug], fresh);
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
    },
    onError: (error) => toast.error(errorText(error)),
    onSettled: () => setClickedAuto(null),
  });
  const reset = useMutation({
    mutationFn: () => apiPost(`/api/items/${slug}/chat/reset`, {}),
    onSuccess: () => {
      toast.success("A new conversation");
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
    },
    onError: (error) => toast.error(errorText(error)),
  });

  /**
   * Sends a message.
   *
   * @param value - The text (the composer's when omitted).
   */
  const submit = (value?: string): void => {
    const message = (value ?? text).trim();
    if (!message || running || send.isPending) return;
    send.mutate({ message, composer: value === undefined });
  };

  return (
    <div className="flex min-h-0 flex-1 flex-col">
      <div
        ref={log}
        className="min-h-0 flex-1 overflow-y-auto px-4 py-3"
        role="log"
        aria-label="The conversation"
        onScroll={(e) => {
          const el = e.currentTarget;
          following.current = el.scrollHeight - el.scrollTop - el.clientHeight < FOLLOW_SLACK;
        }}
      >
        <div className="reading-column">
          {conversation.isLoading ? <Skeleton className="h-20" /> : null}
          {turns.length === 0 && !conversation.isLoading ? (
            <p className="text-sm text-muted-foreground">
              <MessageSquareTextIcon className="mr-1 inline size-4" aria-hidden />
              {intro ??
                (autoApply
                  ? "Plan this item with Claude: ask what is unclear, settle the approach and your decisions, attach screenshots or logs (paste, drop or the paperclip). Claude reads the repository and proposes changes to the item; with Auto-apply on they are applied as each reply ends - Undo in the change tray takes one back."
                  : "Plan this item with Claude: ask what is unclear, settle the approach and your decisions, attach screenshots or logs (paste, drop or the paperclip). Claude reads the repository and proposes changes to the item as cards - nothing changes until you apply one.")}
            </p>
          ) : null}
          <ol className="flex flex-col gap-4">
            {turns.map((turn) => (
              <TurnView
                key={turn.id}
                turn={turn}
                live={live}
                slug={slug}
                proposals={conversation.data?.proposals ?? []}
                item={item.data}
              />
            ))}
          </ol>
        </div>
      </div>
      <div
        className={cn("border-t px-4", over && "bg-primary/5 ring-2 ring-primary/40 ring-inset")}
        onDragOver={(e) => {
          if (!e.dataTransfer.types.includes("Files")) return;
          e.preventDefault();
          setOver(true);
        }}
        onDragLeave={() => setOver(false)}
        onDrop={(e) => {
          if (!e.dataTransfer.types.includes("Files")) return;
          e.preventDefault();
          setOver(false);
          void addFiles(droppedFiles(e));
        }}
      >
        {/* The vertical padding is the column's: its bottom is the composer's (us8 measures it). */}
        <div className="reading-column flex flex-col gap-2 py-3">
          {questions.length > 0 ? (
            <div className="flex flex-wrap gap-1.5" aria-label="Ready questions">
              {questions.map((q) => (
                <button
                  key={q}
                  type="button"
                  disabled={Boolean(running) || send.isPending}
                  onClick={() => submit(q)}
                  className="rounded-full border border-primary/40 bg-primary/8 px-2.5 py-0.5 text-xs text-primary hover:bg-primary/15 disabled:opacity-50"
                >
                  {q}
                </button>
              ))}
            </div>
          ) : null}
          {problem ? <Alert tone="bad">{problem}</Alert> : null}
          {pending.length > 0 ? (
            <div className="flex flex-wrap gap-1.5" aria-label="Attached to the next message">
              {pending.map((name) => (
                <span
                  key={name}
                  className="inline-flex items-center gap-1 rounded border bg-muted px-1.5 py-0.5 text-xs"
                >
                  <PaperclipIcon className="size-3" aria-hidden />
                  {name}
                  <button
                    type="button"
                    aria-label={`Do not send ${name} with the message (it stays with the item)`}
                    className="text-muted-foreground hover:text-foreground"
                    onClick={() => setPending((p) => p.filter((n) => n !== name))}
                  >
                    <XIcon className="size-3" />
                  </button>
                </span>
              ))}
            </div>
          ) : null}
          <form
            className="flex items-end gap-2"
            onSubmit={(e) => {
              e.preventDefault();
              submit();
            }}
          >
            <Textarea
              aria-label="Your message"
              placeholder={placeholder}
              value={text}
              rows={3}
              className="flex-1"
              onChange={(e) => setText(e.target.value)}
              onPaste={(e) => {
                // A pasted screenshot becomes an attachment of the item (feature 429).
                const images = [...e.clipboardData.items]
                  .filter((it) => it.kind === "file" && it.type.startsWith("image/"))
                  .map((it) => it.getAsFile())
                  .filter((f): f is File => f !== null);
                if (images.length === 0) return;
                e.preventDefault();
                void addFiles(
                  images.map((f, i) => {
                    const name = pastedImageName(f.type);
                    return { file: f, name: i === 0 ? name : name.replace(/\.(\w+)$/, `-${i + 1}.$1`) };
                  }),
                );
              }}
              onKeyDown={(e) => {
                if (e.key === "Enter" && !e.shiftKey) {
                  e.preventDefault();
                  submit();
                }
              }}
            />
            <div className="flex flex-col gap-1">
              <Button
                type="button"
                variant="ghost"
                size="sm"
                disabled={attach.busy || attachBlocked !== ""}
                title={attachBlocked || undefined}
                aria-label="Attach files to the item and this message"
                onClick={() => fileInput.current?.click()}
              >
                <PaperclipIcon /> Attach
              </Button>
              <input
                ref={fileInput}
                type="file"
                multiple
                className="hidden"
                aria-label="Choose files to attach to the message"
                onChange={(e) => {
                  const files = [...(e.target.files ?? [])].map((f) => ({
                    file: f,
                    name: f.name.normalize("NFC"),
                  }));
                  e.target.value = "";
                  void addFiles(files);
                }}
              />
              {running ? (
                <Button
                  type="button"
                  variant="outline"
                  disabled={stop.isPending}
                  onClick={() => stop.mutate()}
                >
                  <SquareIcon /> Stop
                </Button>
              ) : (
                <Button type="submit" disabled={!text.trim() || send.isPending}>
                  <SendIcon /> Send
                </Button>
              )}
              <Button
                type="button"
                variant="ghost"
                size="sm"
                disabled={reset.isPending || turns.length === 0}
                onClick={() => reset.mutate()}
              >
                <Trash2Icon /> New conversation
              </Button>
            </div>
          </form>
          {attach.dialog}
          <div className="flex flex-wrap items-center gap-x-3 gap-y-1">
            <label className="flex items-center gap-1.5 text-xs">
              <input
                type="checkbox"
                checked={autoApply}
                disabled={setAutoApply.isPending || !conversation.data || !settings.data}
                onChange={(e) => {
                  setClickedAuto(e.target.checked);
                  setAutoApply.mutate(e.target.checked);
                }}
              />
              Auto-apply
            </label>
            <span className="text-xs text-muted-foreground">
              {autoApply
                ? "Claude's proposals are applied when each reply ends; what cannot be applied stays a card."
                : "Each proposal waits as a card until you apply it."}
            </span>
          </div>
          <p className={cn("text-xs text-muted-foreground")}>
            {autoApply
              ? "Claude reads the repository and proposes; with Auto-apply on its proposals change the item at once (through the change tray, with undo)."
              : "Claude reads the repository and proposes; only what you apply changes the item (through the change tray, with undo)."}{" "}
            Attachments are stored with the item in the repository.
            {conversation.data && conversation.data.costUsd > 0
              ? ` Cost so far $${conversation.data.costUsd.toFixed(2)}.`
              : ""}
          </p>
        </div>
      </div>
    </div>
  );
}
