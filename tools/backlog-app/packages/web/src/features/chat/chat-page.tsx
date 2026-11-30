// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The conversation with Claude about one item (feature 371, user story 4; FR-015 -
 * FR-020): a page of the app in its frame (feature 435, which replaced 371's FR-014 - a window of
 * its own without the frame, with no way back), the item's essentials at the top, the transcript
 * below, a composer at the bottom, all in one centred reading column. Replies stream in as they are produced (the
 * conversation stream); Claude's tool uses show as short lines; a reply can be stopped; the
 * transcript is kept on the server and shown again after a reload. Claude only reads.
 *
 * Feature 429: the planning conversation. *Hold for planning* blocks the item with the reason
 * "being planned" so the loop leaves it alone while the maintainer plans it, *Planned - release*
 * opens it again; the item's decisions and attachments are shown with the essentials.
 */

import { useQueryClient } from "@tanstack/react-query";
import { getRouteApi } from "@tanstack/react-router";
import { PauseIcon, PlayIcon } from "lucide-react";
import { useEffect, useState } from "react";
import type { ChatContext } from "@backlog-app/shared";
import { Button } from "@/components/ui/button.tsx";
import { ChangeProblemBox } from "@/components/change-problem.tsx";
import { useChange } from "@/lib/changes.ts";
import { itemReason, useWriteAccess } from "@/features/gate/gate-banner.tsx";
import { AttachmentsSection } from "@/features/item/attachments.tsx";
import { useItem } from "@/lib/queries.ts";
import { SeverityBadge, StatusBadge, TypeBadge } from "@/components/badges.tsx";
import { Markdown } from "@/components/markdown.tsx";
import { Alert, Badge, Skeleton } from "@/components/ui/primitives.tsx";
import { ChatPanel, useChatContext } from "./chat-panel.tsx";

/** The route. */
const route = getRouteApi("/items/$slug/chat");

/** The reason a planning hold blocks an item with (feature 429). */
export const PLANNING_HOLD_REASON = "being planned";

/**
 * *Hold for planning* / *Planned - release* (feature 429, FR-024): an ordinary block / unblock of
 * the backlog, so the loop skips the item while the maintainer plans it.
 *
 * @param props - The item's slug.
 * @returns The element.
 */
export function PlanningHold({ slug }: { /** The item. */ slug: string }) {
  const queryClient = useQueryClient();
  const item = useItem(slug);
  const access = useWriteAccess();
  const { mutation, problem } = useChange(() => {
    void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
  });
  if (!item.data) return null;
  const blocked = itemReason(access, slug);
  const { status, reason, revision } = item.data;
  if (status === "blocked" && reason !== PLANNING_HOLD_REASON) {
    return (
      <span className="text-xs text-muted-foreground">Blocked: {reason} (Unblock on the item page)</span>
    );
  }
  const held = status === "blocked";
  if (!held && status !== "open") return null;
  return (
    <div className="flex flex-col gap-1">
      <Button
        size="sm"
        variant={held ? "default" : "outline"}
        disabled={blocked !== "" || mutation.isPending}
        title={
          blocked ||
          (held
            ? "Open the item again: the loop may take it"
            : "Block the item while you plan it: the loop skips a blocked item")
        }
        onClick={() =>
          mutation.mutate(
            held
              ? { path: `/api/items/${slug}/unblock`, body: { base: { item: revision }, note: "planned" } }
              : {
                  path: `/api/items/${slug}/block`,
                  body: { base: { item: revision }, reason: PLANNING_HOLD_REASON },
                },
          )
        }
      >
        {held ? <PlayIcon /> : <PauseIcon />}
        {held ? "Planned - release" : "Hold for planning"}
      </Button>
      {held ? (
        <span className="text-xs text-muted-foreground">Held for planning: the loop skips it.</span>
      ) : null}
      <ChangeProblemBox problem={problem} />
    </div>
  );
}

/**
 * The item's essentials.
 *
 * @param props - The context.
 * @returns The element.
 */
function Essentials({ context }: { /** The context. */ context: ChatContext }) {
  const { item } = context;
  const [open, setOpen] = useState(false);
  // The item as the item page has it (refreshed by every change, also of the attachments).
  const full = useItem(item.slug);
  const decisions = (full.data ?? item).body.find((b) => b.name === "Decisions")?.markdown ?? null;
  return (
    // A named region, not a header: inside the frame's main a header is no landmark (feature 435).
    // In the reading column the essentials grow taller (decisions wrap more often): they take at
    // most 40 % of the window and scroll within themselves beyond it, so the transcript below always
    // keeps its room and the page never scrolls (review 1 of 435; feature 419). This replaces the
    // description box's own 40vh scroll area - still two scroll areas at most, as before.
    <section className="max-h-[40vh] shrink-0 overflow-y-auto border-b px-4 py-3" aria-label="The item">
      <div className="reading-column flex flex-col gap-2">
        <div className="flex flex-wrap items-center gap-1.5">
          <TypeBadge type={item.type} />
          <SeverityBadge severity={item.severity} />
          <StatusBadge status={item.status} />
          <Badge variant="outline">{item.area}</Badge>
          {item.section ? (
            <Badge variant="outline">
              {item.section}
              {item.position ? ` #${item.position}` : ""}
            </Badge>
          ) : null}
          {context.running ? <Badge variant="primary">a run works on it now</Badge> : null}
          <div className="ml-auto">
            <PlanningHold slug={item.slug} />
          </div>
        </div>
        <h1 className="text-lg font-semibold">
          {item.title}{" "}
          <span className="font-mono text-sm font-normal text-muted-foreground">{item.slug}</span>
        </h1>
        <dl className="grid grid-cols-[repeat(auto-fill,minmax(7.25rem,1fr))] gap-x-3 gap-y-1 text-sm">
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Who / effort</dt>
            <dd>
              {item.who} / {item.effort}
            </dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Source</dt>
            <dd>{item.source}</dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Created / updated</dt>
            <dd>
              {item.created} / {item.updated}
            </dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Feature</dt>
            <dd>
              {item.feature ?? "-"}
              {context.featureFolder ? ` (${context.featureFolder})` : ""}
            </dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Runs</dt>
            <dd>
              {context.runs.length === 0
                ? "none"
                : context.runs
                    .slice(0, 3)
                    .map((r) => `${r.outcome}${r.feature ? ` (${r.feature})` : ""}`)
                    .join(", ")}
            </dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Related / depends on</dt>
            <dd>{[...item.related, ...item.dependsOn].join(", ") || "none"}</dd>
          </div>
          <div>
            <dt className="text-[11px] text-muted-foreground uppercase">Claude reads</dt>
            <dd>branch {context.branch}</dd>
          </div>
        </dl>
        {item.reason ? <Alert tone="info">{item.reason}</Alert> : null}
        <button
          type="button"
          className="self-start text-xs text-primary hover:underline"
          aria-expanded={open}
          onClick={() => setOpen((o) => !o)}
        >
          {open ? "Hide the description and attachments" : "Show the description and attachments"}
        </button>
        {decisions ? (
          <section
            aria-label="Decisions"
            className="rounded-md border border-primary/40 bg-primary/5 px-3 py-2"
          >
            <h3 className="text-xs font-semibold tracking-wide text-primary uppercase">
              Decisions (bind the run)
            </h3>
            <Markdown>{decisions}</Markdown>
          </section>
        ) : null}
        {open ? (
          <div className="rounded-md border p-3">
            {item.body
              .filter((s) => s.name !== "Log")
              .map((s) => (
                <section key={s.name}>
                  <h3 className="mt-2 text-xs font-semibold tracking-wide text-muted-foreground uppercase">
                    {s.name}
                  </h3>
                  <Markdown>{s.markdown}</Markdown>
                </section>
              ))}
            {full.data ? (
              <div className="mt-3">
                <AttachmentsSection item={full.data} />
              </div>
            ) : null}
          </div>
        ) : null}
      </div>
    </section>
  );
}

/**
 * The conversation page.
 *
 * @returns The element.
 */
export function ChatPage() {
  const { slug } = route.useParams();
  const context = useChatContext(slug);
  // The page is one of the app's now (feature 435): leaving it gives the window its title back.
  // Declared first, so that it reads the title before the effect below replaces it.
  useEffect(() => {
    const before = document.title;
    return () => {
      document.title = before;
    };
  }, []);
  useEffect(() => {
    document.title = context.data ? `Chat: ${context.data.item.title}` : "Chat";
  }, [context.data]);
  return (
    // Fills the frame's main: the transcript is the page's one scroll area (feature 419).
    <div className="flex min-h-0 flex-1 flex-col">
      {context.data ? (
        <Essentials context={context.data} />
      ) : context.error ? (
        <div className="p-4">
          <div className="reading-column">
            <Alert tone="bad">{String(context.error)}</Alert>
          </div>
        </div>
      ) : (
        <div className="p-4">
          <div className="reading-column flex flex-col gap-2">
            <Skeleton className="h-6 w-2/3" />
            <Skeleton className="h-16" />
          </div>
        </div>
      )}
      {/* Keyed by the item: a send still on its way never reaches another item's composer. */}
      <ChatPanel key={slug} slug={slug} />
    </div>
  );
}
