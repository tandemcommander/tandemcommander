// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file *Assess the issue (AI)* for an item imported from GitHub (feature 429, user story 5; the
 * job `assess-issue` of feature 344 had no control): Claude reads the issue and the code and
 * proposes the type, severity, area, who, a *Problem* written from the issue, a possible duplicate
 * and a reply to the reporter. The maintainer edits and applies it (fields, *Problem*, a log line
 * for the duplicate) or closes the dialog; the reply is only offered for copying, never posted.
 */

import { useMutation, useQueryClient } from "@tanstack/react-query";
import { CheckIcon, ClipboardCopyIcon } from "lucide-react";
import { useEffect, useRef, useState } from "react";
import { toast } from "sonner";
import { AiAssessIssueResultSchema, type AiAssessIssueResult, type Item } from "@backlog-app/shared";
import { Button } from "@/components/ui/button.tsx";
import { Dialog, DialogContent, DialogFooter } from "@/components/ui/overlays.tsx";
import { Alert, Input, Label, NativeSelect, Textarea } from "@/components/ui/primitives.tsx";
import { apiPost, errorText } from "@/lib/api.ts";
import { useLegend } from "@/lib/queries.ts";
import { JobCard, useAiJob } from "@/features/ai/ai-job.tsx";
import { itemReason, useWriteAccess } from "@/features/gate/gate-banner.tsx";

/**
 * The assessment dialog: starts the job when opened.
 *
 * @param props - The item and the close handler.
 * @returns The dialog.
 */
export function AssessIssueDialog({
  item,
  onClose,
}: {
  /** The item. */ item: Item;
  /** Closes it. */ onClose: () => void;
}) {
  const queryClient = useQueryClient();
  const legend = useLegend();
  const access = useWriteAccess();
  const ai = useAiJob();
  const started = useRef(false);
  useEffect(() => {
    if (started.current) return;
    started.current = true;
    ai.start("assess-issue", { slug: item.slug });
  }, [ai, item.slug]);
  const job = ai.job;
  const parsed = job?.state === "done" ? AiAssessIssueResultSchema.safeParse(job.proposal) : null;
  const [draft, setDraft] = useState<AiAssessIssueResult | null>(null);
  if (parsed?.success && draft === null) setDraft(parsed.data);
  const apply = useMutation({
    mutationFn: (proposal: AiAssessIssueResult) =>
      apiPost(`/api/ai/jobs/${job!.id}/apply`, { proposal, base: { item: item.revision } }),
    onSuccess: () => {
      toast.success("The assessment was applied - Undo in the change tray takes it back");
      void queryClient.invalidateQueries({ queryKey: ["item"] });
      void queryClient.invalidateQueries({ queryKey: ["board"] });
      void queryClient.invalidateQueries({ queryKey: ["tray"] });
      onClose();
    },
  });
  const blocked = itemReason(access, item.slug);
  /**
   * Changes the draft.
   *
   * @param patch - The changed fields.
   */
  const set = (patch: Partial<AiAssessIssueResult>): void => {
    setDraft((d) => (d ? { ...d, ...patch } : d));
  };
  return (
    <Dialog
      open
      onOpenChange={(open) => {
        if (!open) {
          if (job?.state === "running") ai.cancel();
          onClose();
        }
      }}
    >
      <DialogContent
        title={`Assess GitHub issue ${item.source.replace("github#", "#")}`}
        wide
        className="max-w-3xl"
      >
        {job ? (
          <JobCard job={job} onCancel={ai.cancel} />
        ) : (
          <p className="text-sm text-muted-foreground">Starting…</p>
        )}
        {parsed && !parsed.success ? (
          <Alert tone="bad">The assessment does not have the expected form: {parsed.error.message}</Alert>
        ) : null}
        {draft ? (
          <div className="grid grid-cols-4 gap-2">
            <div>
              <Label htmlFor="assess-type">Type</Label>
              <NativeSelect
                id="assess-type"
                value={draft.type}
                onChange={(e) => set({ type: e.target.value })}
              >
                {(legend.data?.types.map((t) => t.value) ?? [draft.type]).map((t) => (
                  <option key={t}>{t}</option>
                ))}
              </NativeSelect>
            </div>
            <div>
              <Label htmlFor="assess-severity">Severity</Label>
              <Input
                id="assess-severity"
                type="number"
                min={0}
                max={10}
                value={draft.severity}
                onChange={(e) => set({ severity: Math.max(0, Math.min(10, Number(e.target.value) || 0)) })}
              />
            </div>
            <div>
              <Label htmlFor="assess-area">Area</Label>
              <NativeSelect
                id="assess-area"
                value={draft.area}
                onChange={(e) => set({ area: e.target.value })}
              >
                {(legend.data?.areas.map((a) => a.value) ?? [draft.area]).map((a) => (
                  <option key={a}>{a}</option>
                ))}
              </NativeSelect>
            </div>
            <div>
              <Label htmlFor="assess-who">Who</Label>
              <NativeSelect id="assess-who" value={draft.who} onChange={(e) => set({ who: e.target.value })}>
                {(legend.data?.who.map((w) => w.value) ?? [draft.who]).map((w) => (
                  <option key={w}>{w}</option>
                ))}
              </NativeSelect>
            </div>
            <div className="col-span-4">
              <Label htmlFor="assess-summary">Problem (from the issue)</Label>
              <Textarea
                id="assess-summary"
                rows={6}
                value={draft.summary}
                onChange={(e) => set({ summary: e.target.value })}
              />
            </div>
            {draft.duplicateOf ? (
              <div className="col-span-4 text-sm">
                Possible duplicate of <span className="font-mono">{draft.duplicateOf}</span> (recorded as a
                log line).
              </div>
            ) : null}
            {draft.reply ? (
              <div className="col-span-4">
                <Label htmlFor="assess-reply">A reply to the reporter (copy it; nothing is posted)</Label>
                <Textarea
                  id="assess-reply"
                  rows={5}
                  value={draft.reply}
                  onChange={(e) => set({ reply: e.target.value })}
                />
                <Button
                  size="sm"
                  variant="outline"
                  className="mt-1"
                  onClick={() =>
                    void navigator.clipboard.writeText(draft.reply ?? "").then(
                      () => toast.success("Copied"),
                      () => toast.error("The clipboard is not available"),
                    )
                  }
                >
                  <ClipboardCopyIcon /> Copy the reply
                </Button>
              </div>
            ) : null}
          </div>
        ) : null}
        {apply.error ? <Alert tone="bad">{errorText(apply.error)}</Alert> : null}
        <DialogFooter>
          <Button variant="ghost" onClick={onClose}>
            Close
          </Button>
          <Button
            disabled={!draft || apply.isPending || blocked !== ""}
            title={blocked || undefined}
            onClick={() => draft && apply.mutate(draft)}
          >
            <CheckIcon /> Apply the assessment
          </Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}
