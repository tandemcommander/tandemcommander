// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file One proposal of the planning conversation as a card (feature 429, user story 2,
 * `contracts/proposals.md`): what it changes against the item as it is now - a line diff for a
 * section, current and proposed values for fields, the whole new item for a split-off part - with
 * *Apply*, *Edit then apply* and *Dismiss*. Applying runs the backlog tool through the server like
 * every change (tray, undo, gate, frozen item); a section that changed since the proposal was made
 * is shown next to it and applied over only on request. With *Auto-apply* on (feature 437) the server
 * applies a reply's proposals itself: one waiting for that is a short line, one applied
 * automatically a collapsed line that expands to the card, and one the automatic apply had to leave
 * is the full card with the reason.
 */

import { useMutation, useQueryClient } from "@tanstack/react-query";
import {
  CheckIcon,
  ChevronDownIcon,
  ChevronRightIcon,
  LoaderIcon,
  PencilIcon,
  SparklesIcon,
  XIcon,
} from "lucide-react";
import { useRef, useState, type ReactNode } from "react";
import { toast } from "sonner";
import {
  appendedText,
  lineDiff,
  PROPOSAL_EFFORTS,
  PROPOSAL_ITEM_TYPES,
  PROPOSAL_WHO,
  ProposalPayloadSchema,
  type ChangeResult,
  type FieldsProposal,
  type Item,
  type NewItemProposal,
  type Proposal,
  type ProposalPayload,
  type SectionProposal,
} from "@backlog-app/shared";
import { AppLink } from "@/components/app-link.tsx";
import { Markdown } from "@/components/markdown.tsx";
import { Button } from "@/components/ui/button.tsx";
import { Dialog, DialogContent, DialogFooter } from "@/components/ui/overlays.tsx";
import { Alert, Badge, Input, Label, NativeSelect, Textarea } from "@/components/ui/primitives.tsx";
import { apiPost, ApiFailure, errorText } from "@/lib/api.ts";
import { itemReason, useWriteAccess } from "@/features/gate/gate-banner.tsx";
import { useLegend } from "@/lib/queries.ts";
import { cn } from "@/lib/utils.ts";

/** Labels of the field names. */
const FIELD_LABEL: Record<string, string> = {
  title: "Title",
  severity: "Severity",
  effort: "Effort",
  area: "Area",
  who: "Who",
  "depends-on": "Depends on",
  related: "Related",
};

/**
 * A field value as text.
 *
 * @param value - The value.
 * @returns The text.
 */
function valueText(value: unknown): string {
  if (Array.isArray(value)) return value.length ? value.join(", ") : "none";
  if (value === null || value === undefined || value === "") return "-";
  if (typeof value === "string") return value;
  if (typeof value === "number" || typeof value === "boolean") return `${value}`;
  return JSON.stringify(value) ?? "-";
}

/**
 * The item's current value of a field.
 *
 * @param item - The item.
 * @param key - The field.
 * @returns The value.
 */
function currentField(item: Item, key: string): unknown {
  switch (key) {
    case "depends-on":
      return item.dependsOn;
    case "related":
      return item.related;
    default:
      return (item as unknown as Record<string, unknown>)[key];
  }
}

/**
 * A line diff.
 *
 * @param props - The old and the new text.
 * @returns The element.
 */
function Diff({ before, after }: { /** Old text. */ before: string; /** New text. */ after: string }) {
  const lines = lineDiff(before, after);
  return (
    <pre
      className="max-h-72 overflow-auto rounded border bg-muted/40 p-2 font-mono text-xs whitespace-pre-wrap"
      aria-label="Changes"
    >
      {lines.map((line, i) => (
        <div
          key={i}
          className={cn(
            line.kind === "added" && "bg-ok/15 text-ok",
            line.kind === "removed" && "bg-bad/15 text-bad line-through decoration-bad/60",
          )}
        >
          {line.kind === "added" ? "+ " : line.kind === "removed" ? "- " : "  "}
          {line.text || " "}
        </div>
      ))}
    </pre>
  );
}

/**
 * What a section proposal changes.
 *
 * @param props - The payload and the item.
 * @returns The element.
 */
function SectionChange({
  payload,
  item,
  seen,
}: {
  /** The payload. */ payload: SectionProposal;
  /** The item. */ item: Item;
  /** For a decided proposal: the section as it was when the proposal was made. */ seen?: string | null;
}) {
  const current =
    seen !== undefined ? (seen ?? "") : (item.body.find((b) => b.name === payload.section)?.markdown ?? "");
  const after = payload.append !== undefined ? appendedText(current, payload.append) : (payload.text ?? "");
  return (
    <div className="flex flex-col gap-1">
      <div className="text-xs text-muted-foreground">
        {payload.append !== undefined ? "Adds to" : "Replaces"} <strong>{payload.section}</strong>
        {current
          ? ""
          : seen !== undefined
            ? " (it had no such section then)"
            : " (the item has no such section yet)"}
      </div>
      <Diff before={current} after={after} />
    </div>
  );
}

/**
 * What a fields proposal changes.
 *
 * @param props - The payload and the item.
 * @returns The element.
 */
function FieldsChange({
  payload,
  item,
  seen,
}: {
  /** The payload. */ payload: FieldsProposal;
  /** The item. */ item: Item;
  /** For a decided proposal: the values when the proposal was made. */ seen?: Record<string, unknown>;
}) {
  return (
    <table className="w-full text-sm" aria-label="Field changes">
      <thead>
        <tr className="text-left text-xs text-muted-foreground">
          <th className="font-normal">Field</th>
          <th className="font-normal">Now</th>
          <th className="font-normal">Proposed</th>
        </tr>
      </thead>
      <tbody>
        {Object.entries(payload.set).map(([key, value]) => (
          <tr key={key}>
            <td className="pr-2 text-muted-foreground">{FIELD_LABEL[key] ?? key}</td>
            <td className="pr-2 line-through decoration-bad/60">
              {valueText(seen && key in seen ? seen[key] : currentField(item, key))}
            </td>
            <td className="font-medium text-ok">{valueText(value)}</td>
          </tr>
        ))}
      </tbody>
    </table>
  );
}

/**
 * A new item proposal.
 *
 * @param props - The payload.
 * @returns The element.
 */
function NewItemChange({ payload }: { /** The payload. */ payload: NewItemProposal }) {
  return (
    <div className="flex flex-col gap-1 text-sm">
      <div className="text-xs text-muted-foreground">A new item for the Inbox, related to this one:</div>
      <div className="font-medium">{payload.title}</div>
      <div className="flex flex-wrap gap-1">
        <Badge variant="outline">{payload.type}</Badge>
        <Badge variant="outline">severity {payload.severity}</Badge>
        <Badge variant="outline">{payload.area}</Badge>
        <Badge variant="outline">{payload.who}</Badge>
        {payload.effort ? <Badge variant="outline">effort {payload.effort}</Badge> : null}
      </div>
      {(["problem", "evidence", "expected"] as const).map((k) => (
        <div key={k}>
          <div className="text-[11px] text-muted-foreground uppercase">{k}</div>
          <Markdown>{payload[k]}</Markdown>
        </div>
      ))}
    </div>
  );
}

/**
 * The editor of a payload before it is applied.
 *
 * @param props - The payload, the item and the handlers.
 * @returns The dialog.
 */
function EditDialog({
  payload,
  onApply,
  onClose,
  busy,
  problem,
}: {
  /** The payload to start from. */ payload: ProposalPayload;
  /** Applies the edited payload. */ onApply: (edited: ProposalPayload) => void;
  /** Closes it. */ onClose: () => void;
  /** An apply runs. */ busy: boolean;
  /** The last refusal. */ problem: string | null;
}) {
  const legend = useLegend();
  const [draft, setDraft] = useState<ProposalPayload>(payload);
  const parsed = ProposalPayloadSchema.safeParse(draft);
  const invalid = parsed.success
    ? null
    : parsed.error.issues.map((i) => `${i.path.join(".") || "proposal"}: ${i.message}`).join("; ");
  /**
   * Changes one key of the draft.
   *
   * @param patch - The new keys.
   */
  const set = (patch: Record<string, unknown>): void => {
    setDraft((d) => ({ ...d, ...patch }));
  };
  let body: ReactNode;
  if (draft.kind === "section") {
    const appending = draft.append !== undefined;
    body = (
      <>
        <Label htmlFor="proposal-text">
          {appending ? `Text added to ${draft.section}` : `The new text of ${draft.section}`}
        </Label>
        <Textarea
          id="proposal-text"
          rows={12}
          className="font-mono text-xs"
          value={appending ? (draft.append ?? "") : (draft.text ?? "")}
          onChange={(e) => set(appending ? { append: e.target.value } : { text: e.target.value })}
        />
      </>
    );
  } else if (draft.kind === "fields") {
    const fields = draft.set;
    /**
     * Changes one field.
     *
     * @param key - The field.
     * @param value - Its value, or undefined to leave it out.
     */
    const setField = (key: string, value: unknown): void => {
      const next: Record<string, unknown> = { ...fields, [key]: value };
      if (value === undefined || value === "") delete next[key];
      set({ set: next });
    };
    body = (
      <div className="grid grid-cols-2 gap-2">
        {[
          ...new Set([
            ...(payload.kind === "fields" ? Object.keys(payload.set) : []),
            ...Object.keys(fields),
          ]),
        ].map((key) => (
          <div key={key}>
            <Label htmlFor={`field-${key}`}>{FIELD_LABEL[key] ?? key}</Label>
            {key === "effort" || key === "who" || key === "area" ? (
              <NativeSelect
                id={`field-${key}`}
                value={String(fields[key as keyof typeof fields] ?? "")}
                onChange={(e) => setField(key, e.target.value)}
              >
                {(key === "effort"
                  ? PROPOSAL_EFFORTS
                  : key === "who"
                    ? PROPOSAL_WHO
                    : (legend.data?.areas.map((a) => a.value) ?? [String(fields.area ?? "")])
                ).map((v) => (
                  <option key={v} value={v}>
                    {v}
                  </option>
                ))}
              </NativeSelect>
            ) : key === "severity" ? (
              <Input
                id={`field-${key}`}
                type="number"
                min={0}
                max={10}
                value={String(fields.severity ?? "")}
                onChange={(e) => setField(key, e.target.value === "" ? undefined : Number(e.target.value))}
              />
            ) : key === "depends-on" || key === "related" ? (
              <Input
                id={`field-${key}`}
                value={(fields[key] ?? []).join(", ")}
                onChange={(e) =>
                  setField(
                    key,
                    e.target.value
                      .split(",")
                      .map((s) => s.trim())
                      .filter(Boolean),
                  )
                }
              />
            ) : (
              <Input
                id={`field-${key}`}
                value={String(fields[key as keyof typeof fields] ?? "")}
                onChange={(e) => setField(key, e.target.value)}
              />
            )}
          </div>
        ))}
      </div>
    );
  } else {
    body = (
      <div className="grid grid-cols-2 gap-2">
        <div className="col-span-2">
          <Label htmlFor="new-title">Title</Label>
          <Input id="new-title" value={draft.title} onChange={(e) => set({ title: e.target.value })} />
        </div>
        <div>
          <Label htmlFor="new-type">Type</Label>
          <NativeSelect id="new-type" value={draft.type} onChange={(e) => set({ type: e.target.value })}>
            {PROPOSAL_ITEM_TYPES.map((t) => (
              <option key={t}>{t}</option>
            ))}
          </NativeSelect>
        </div>
        <div>
          <Label htmlFor="new-severity">Severity</Label>
          <Input
            id="new-severity"
            type="number"
            min={0}
            max={10}
            value={draft.severity}
            onChange={(e) => set({ severity: Number(e.target.value) })}
          />
        </div>
        <div>
          <Label htmlFor="new-area">Area</Label>
          <NativeSelect id="new-area" value={draft.area} onChange={(e) => set({ area: e.target.value })}>
            {(legend.data?.areas.map((a) => a.value) ?? [draft.area]).map((a) => (
              <option key={a}>{a}</option>
            ))}
          </NativeSelect>
        </div>
        <div>
          <Label htmlFor="new-who">Who</Label>
          <NativeSelect id="new-who" value={draft.who} onChange={(e) => set({ who: e.target.value })}>
            {PROPOSAL_WHO.map((w) => (
              <option key={w}>{w}</option>
            ))}
          </NativeSelect>
        </div>
        {(["problem", "evidence", "expected"] as const).map((k) => (
          <div key={k} className="col-span-2">
            <Label htmlFor={`new-${k}`}>{k[0]!.toUpperCase() + k.slice(1)}</Label>
            <Textarea
              id={`new-${k}`}
              rows={3}
              value={draft[k]}
              onChange={(e) => set({ [k]: e.target.value })}
            />
          </div>
        ))}
      </div>
    );
  }
  return (
    <Dialog open onOpenChange={(open) => !open && onClose()}>
      <DialogContent title="Edit the proposal, then apply" wide className="max-w-3xl">
        <div className="flex flex-col gap-2">{body}</div>
        {invalid ? <Alert tone="bad">{invalid}</Alert> : null}
        {problem ? <Alert tone="bad">{problem}</Alert> : null}
        <DialogFooter>
          <Button variant="ghost" onClick={onClose}>
            Cancel
          </Button>
          <Button disabled={busy || invalid !== null} onClick={() => parsed.success && onApply(parsed.data)}>
            <CheckIcon /> Apply
          </Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}

/**
 * What a proposal changes, in a few words: its kind and its target (feature 437).
 *
 * @param proposal - The proposal.
 * @returns For example "Change a section - Decisions".
 */
export function proposalTitle(proposal: Proposal): string {
  const payload = proposal.applied ?? proposal.payload;
  if (!payload) return "Proposal";
  if (payload.kind === "section") return `Change a section - ${payload.section}`;
  if (payload.kind === "fields")
    return `Change fields - ${Object.keys(payload.set)
      .map((k) => FIELD_LABEL[k] ?? k)
      .join(", ")}`;
  return `New Inbox item - ${proposal.state === "applied" && proposal.outcome ? proposal.outcome : payload.title}`;
}

/** Labels of the states. */
const STATE_LABEL: Record<Proposal["state"], string> = {
  open: "proposed",
  applied: "applied",
  dismissed: "dismissed",
  refused: "refused",
  invalid: "not a valid proposal",
};

/**
 * One proposal card.
 *
 * @param props - The planned item's slug, the proposal (or null while the reply is still
 *   written), the item as it is now.
 * @returns The element.
 */
export function ProposalCard({
  slug,
  proposal,
  item,
  raw,
}: {
  /** The planned item. */ slug: string;
  /** The proposal, or null while its reply is being written. */ proposal: Proposal | null;
  /** The item now. */ item: Item | null | undefined;
  /** The block's text (shown while the reply is written). */ raw?: string;
}) {
  const queryClient = useQueryClient();
  const access = useWriteAccess();
  const [editing, setEditing] = useState(false);
  const [problem, setProblem] = useState<string | null>(null);
  const [stale, setStale] = useState<{ section?: string | null; fields?: Record<string, unknown> } | null>(
    null,
  );
  const [lastPayload, setLastPayload] = useState<ProposalPayload | undefined>(undefined);
  // An automatically applied proposal is a collapsed line until the maintainer opens it (437).
  const [expanded, setExpanded] = useState(false);
  const editButton = useRef<HTMLButtonElement>(null);
  const apply = useMutation({
    mutationFn: ({ payload, force }: { payload?: ProposalPayload; force?: boolean }) =>
      apiPost<ChangeResult & { proposal: Proposal }>(
        `/api/items/${slug}/chat/proposals/${proposal!.id}/apply`,
        {
          // No revision check (review 429, round 2): the maintainer's own apply of another card
          // changes the item and would refuse this one; a replacement is checked against what
          // Claude saw (stale), an append against duplicates, two tabs by the server's guard.
          base: {},
          ...(payload ? { payload } : {}),
          ...(force ? { force: true } : {}),
        },
      ),
    onMutate: () => {
      setProblem(null);
      setStale(null);
    },
    onSuccess: (answer) => {
      setEditing(false);
      toast.success(
        answer.proposal.kind === "new-item" && answer.proposal.outcome
          ? `Created ${answer.proposal.outcome} in the Inbox`
          : "Applied to the item - Undo in the change tray takes it back",
      );
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
      void queryClient.invalidateQueries({ queryKey: ["item"] });
      void queryClient.invalidateQueries({ queryKey: ["board"] });
      void queryClient.invalidateQueries({ queryKey: ["tray"] });
    },
    onError: (error) => {
      if (error instanceof ApiFailure && error.code === "stale") {
        setStale((error.detail as { current?: typeof stale } | undefined)?.current ?? {});
        return;
      }
      setProblem(errorText(error));
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
    },
  });
  const dismiss = useMutation({
    mutationFn: () => apiPost<Proposal>(`/api/items/${slug}/chat/proposals/${proposal!.id}/dismiss`, {}),
    onSuccess: () => void queryClient.invalidateQueries({ queryKey: ["chat", slug] }),
    onError: (error) => setProblem(errorText(error)),
  });

  if (!proposal) {
    return (
      <div
        className="my-2 rounded-md border border-dashed p-2 text-xs text-muted-foreground"
        aria-label="Proposal"
      >
        <SparklesIcon className="mr-1 inline size-3.5" aria-hidden /> A proposal - shown for review when the
        reply ends.
        {raw ? (
          <pre className="mt-1 max-h-24 overflow-hidden whitespace-pre-wrap opacity-70">{raw}</pre>
        ) : null}
      </div>
    );
  }
  if (proposal.state === "open" && proposal.auto?.state === "pending") {
    return (
      <div
        className="my-1 flex items-center gap-2 rounded-md border border-dashed px-2 py-1 text-xs text-muted-foreground"
        aria-label={`Proposal ${proposal.id}`}
      >
        <LoaderIcon className="size-3.5 animate-spin motion-reduce:animate-none" aria-hidden />
        Applying automatically: {proposalTitle(proposal)}
      </div>
    );
  }
  const autoApplied = proposal.state === "applied" && proposal.auto?.state === "applied";
  const toggle = autoApplied ? (
    <button
      type="button"
      aria-expanded={expanded}
      className="inline-flex items-center gap-1 text-left font-medium hover:underline"
      onClick={() => setExpanded((e) => !e)}
    >
      {expanded ? (
        <ChevronDownIcon className="size-3.5" aria-hidden />
      ) : (
        <ChevronRightIcon className="size-3.5" aria-hidden />
      )}
      Auto-applied: {proposalTitle(proposal)}
    </button>
  ) : null;
  if (autoApplied && !expanded) {
    return (
      <div
        className="my-1 flex flex-wrap items-center gap-2 rounded-md border px-2 py-1 text-xs"
        aria-label={`Proposal ${proposal.id}`}
      >
        <CheckIcon className="size-3.5 text-ok" aria-hidden />
        {toggle}
      </div>
    );
  }
  // What the automatic apply had to leave to the maintainer, and why (feature 437).
  const autoSkipped =
    proposal.auto?.state === "skipped" && (proposal.state === "open" || proposal.state === "refused");
  const payload = proposal.applied ?? proposal.payload;
  const decided =
    proposal.state === "applied" || proposal.state === "dismissed" || proposal.state === "invalid";
  const blocked =
    payload?.kind === "new-item" ? (access.writable ? "" : access.reason) : itemReason(access, slug);
  const busy = apply.isPending || dismiss.isPending;
  return (
    <div
      className={cn(
        "my-2 flex flex-col gap-2 rounded-md border p-3",
        proposal.state === "open" && "border-primary/50 bg-primary/5",
        proposal.state === "refused" && "border-bad/50",
        decided && "opacity-80",
      )}
      aria-label={`Proposal ${proposal.id}`}
    >
      <div className="flex flex-wrap items-center gap-2 text-sm">
        <SparklesIcon className="size-4 text-primary" aria-hidden />
        {toggle ?? (
          <span className="font-medium">
            {proposal.kind === "section"
              ? "Change a section"
              : proposal.kind === "fields"
                ? "Change fields"
                : proposal.kind === "new-item"
                  ? "New Inbox item"
                  : "Proposal"}
          </span>
        )}
        <Badge variant={proposal.state === "open" ? "primary" : "outline"}>
          {STATE_LABEL[proposal.state]}
        </Badge>
        {proposal.reason ? <span className="text-xs text-muted-foreground">{proposal.reason}</span> : null}
      </div>
      {proposal.state === "invalid" ? (
        <>
          <Alert tone="info">{proposal.outcome}</Alert>
          <pre className="max-h-32 overflow-auto rounded bg-muted p-2 font-mono text-xs whitespace-pre-wrap">
            {proposal.raw}
          </pre>
        </>
      ) : null}
      {payload && item ? (
        payload.kind === "section" ? (
          <SectionChange
            payload={payload}
            item={item}
            {...(decided ? { seen: proposal.seen.section ?? null } : {})}
          />
        ) : payload.kind === "fields" ? (
          <FieldsChange
            payload={payload}
            item={item}
            {...(decided ? { seen: proposal.seen.fields ?? {} } : {})}
          />
        ) : (
          <NewItemChange payload={payload} />
        )
      ) : null}
      {proposal.state === "applied" && proposal.kind === "new-item" && proposal.outcome ? (
        <p className="text-sm">
          Created{" "}
          <AppLink href={`/items/${proposal.outcome}`} className="font-mono text-primary hover:underline">
            {proposal.outcome}
          </AppLink>{" "}
          in the Inbox.
        </p>
      ) : null}
      {autoSkipped ? (
        <Alert tone={proposal.state === "refused" ? "bad" : "info"}>
          Not applied automatically: {proposal.auto?.reason}
        </Alert>
      ) : null}
      {proposal.state === "refused" &&
      proposal.outcome &&
      !(autoSkipped && proposal.auto?.reason === proposal.outcome) ? (
        <Alert tone="bad">{proposal.outcome}</Alert>
      ) : null}
      {stale ? (
        <Alert tone="info">
          The item changed since the proposal was made.
          {stale.section !== undefined ? (
            <>
              {" "}
              Its section is now:
              <pre className="mt-1 max-h-40 overflow-auto rounded bg-muted p-2 font-mono text-xs whitespace-pre-wrap">
                {stale.section ?? "(no such section)"}
              </pre>
            </>
          ) : null}
          {stale.fields ? (
            <span>
              {" "}
              Now:{" "}
              {Object.entries(stale.fields)
                .map(([k, v]) => `${FIELD_LABEL[k] ?? k} ${valueText(v)}`)
                .join(", ")}
              .
            </span>
          ) : null}
          <div className="mt-2 flex gap-2">
            <Button
              size="sm"
              disabled={busy}
              onClick={() => apply.mutate({ ...(lastPayload ? { payload: lastPayload } : {}), force: true })}
            >
              Apply over the current text
            </Button>
            <Button size="sm" variant="outline" disabled={busy} onClick={() => setEditing(true)}>
              <PencilIcon /> Edit first
            </Button>
          </div>
        </Alert>
      ) : null}
      {problem && !editing ? <Alert tone="bad">{problem}</Alert> : null}
      {(proposal.state === "open" || proposal.state === "refused") && proposal.payload ? (
        <div className="flex flex-wrap items-center gap-2">
          <Button
            size="sm"
            disabled={busy || blocked !== ""}
            title={blocked || undefined}
            onClick={() => {
              setLastPayload(undefined);
              apply.mutate({});
            }}
          >
            <CheckIcon /> Apply
          </Button>
          <Button
            size="sm"
            variant="outline"
            disabled={busy || blocked !== ""}
            title={blocked || undefined}
            ref={editButton}
            onClick={() => setEditing(true)}
          >
            <PencilIcon /> Edit then apply
          </Button>
          <Button size="sm" variant="ghost" disabled={busy} onClick={() => dismiss.mutate()}>
            <XIcon /> Dismiss
          </Button>
          {blocked ? <span className="text-xs text-muted-foreground">{blocked}</span> : null}
        </div>
      ) : null}
      {editing && proposal.payload ? (
        <EditDialog
          payload={lastPayload ?? proposal.payload}
          busy={busy}
          problem={problem}
          onClose={() => {
            setEditing(false);
            // the dialog was opened from code: give the focus back to its button (review 429)
            setTimeout(() => editButton.current?.focus(), 0);
          }}
          onApply={(edited) => {
            setLastPayload(edited);
            apply.mutate({ payload: edited, ...(stale ? { force: true } : {}) });
          }}
        />
      ) : null}
    </div>
  );
}
