// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file *Import from GitHub* (feature 429, user story 5): the open issues of the repository, each
 * with what the import would do - imported already (with its item), skipped and why, or new with
 * the type, area and severity the import proposes (editable). The maintainer imports a selection
 * (one tray change per issue), an issue by number, or every new issue with a label after a
 * preview. GitHub is read by the backlog tool, never by the page; nothing is posted to GitHub.
 */

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import { DownloadIcon, ExternalLinkIcon, EyeIcon, RefreshCwIcon } from "lucide-react";
import { useEffect, useMemo, useRef, useState } from "react";
import { toast } from "sonner";
import type { ChangeResult, GithubBatchResult, GithubIssue, GithubIssues } from "@backlog-app/shared";
import { AppLink } from "@/components/app-link.tsx";
import { ChangeProblemBox } from "@/components/change-problem.tsx";
import { Button } from "@/components/ui/button.tsx";
import { Alert, Badge, Card, Input, Label, NativeSelect, Skeleton } from "@/components/ui/primitives.tsx";
import { apiGet, apiPost, errorText } from "@/lib/api.ts";
import { useChange } from "@/lib/changes.ts";
import { useBoard, useLegend } from "@/lib/queries.ts";
import { relativeTime } from "@/lib/utils.ts";
import { useWriteAccess } from "@/features/gate/gate-banner.tsx";

/** The types an imported issue may get. */
const TYPES = ["bug", "feature", "improvement", "tech-debt"] as const;

/** The fields of one issue's import. */
interface Choice {
  /** Area. */
  area: string;
  /** Type. */
  type: (typeof TYPES)[number];
  /** Severity. */
  severity: number;
}

/**
 * The import's proposal for an issue.
 *
 * @param issue - The issue.
 * @returns The fields.
 */
function proposed(issue: GithubIssue): Choice {
  const type = (TYPES as readonly string[]).includes(issue.type) ? (issue.type as Choice["type"]) : "bug";
  return { area: issue.area, type, severity: 5 };
}

/**
 * The page.
 *
 * @returns The element.
 */
export function GithubImportPage() {
  const queryClient = useQueryClient();
  const access = useWriteAccess();
  const legend = useLegend();
  const board = useBoard("");
  const [refresh, setRefresh] = useState(0);
  const issues = useQuery({
    queryKey: ["github", "issues", refresh],
    queryFn: ({ signal }) =>
      apiGet<GithubIssues>(`/api/github/issues${refresh > 0 ? "?refresh=1" : ""}`, signal),
    staleTime: 60_000,
    retry: false,
  });
  const [selected, setSelected] = useState<Set<number>>(new Set());
  const [choices, setChoices] = useState<Record<number, Choice>>({});
  const [results, setResults] = useState<GithubBatchResult["results"] | null>(null);
  const batching = useRef(false);
  useEffect(() => {
    // Leaving the page gives the window its title back (feature 435, found by its review 2).
    const before = document.title;
    document.title = "Import from GitHub";
    return () => {
      document.title = before;
    };
  }, []);
  const rows = useMemo(() => issues.data?.issues ?? [], [issues.data]);
  const importable = useMemo(() => rows.filter((i) => i.skip === null), [rows]);
  const areas = legend.data?.areas.map((a) => a.value) ?? [];
  const blocked = access.writable ? "" : access.reason;

  /**
   * The fields of an issue's import (the proposal until changed).
   *
   * @param issue - The issue.
   * @returns The fields.
   */
  const choiceOf = (issue: GithubIssue): Choice => choices[issue.number] ?? proposed(issue);
  /**
   * Changes the fields of an issue's import.
   *
   * @param issue - The issue.
   * @param patch - The changed fields.
   */
  const choose = (issue: GithubIssue, patch: Partial<Choice>): void => {
    setChoices((c) => ({ ...c, [issue.number]: { ...choiceOf(issue), ...patch } }));
  };

  const batch = useMutation({
    mutationFn: () =>
      apiPost<ChangeResult & GithubBatchResult>("/api/import-github/batch", {
        base: board.data ? { board: board.data.revision } : {},
        issues: importable
          .filter((i) => selected.has(i.number))
          .map((i) => ({ number: i.number, ...choiceOf(i) })),
      }),
    onSuccess: (answer) => {
      setResults(answer.results);
      setSelected(new Set());
      const ok = answer.results.filter((r) => r.ok).length;
      const failed = answer.results.length - ok;
      if (ok) toast.success(`Imported ${ok} issue${ok === 1 ? "" : "s"} into the Inbox`);
      if (failed)
        toast.error(`${failed} issue${failed === 1 ? " was" : "s were"} not imported - see the results`);
      void queryClient.invalidateQueries({ queryKey: ["board"] });
      void queryClient.invalidateQueries({ queryKey: ["tray"] });
      setRefresh((r) => r + 1);
    },
    onError: (error) => toast.error(errorText(error)),
  });

  // An issue by number (also a closed one), as the command line imports it.
  const [number, setNumber] = useState("");
  const [numberChoice, setNumberChoice] = useState<Choice>({ area: "panels-ui", type: "bug", severity: 5 });
  const single = useChange((result) => {
    const slug = result.change?.slugs[0];
    setResults(slug ? [{ number: Number(number), ok: true, slug, refused: null }] : null);
    setNumber("");
    setRefresh((r) => r + 1);
  });

  // Every new issue with a label, after a preview.
  const [label, setLabel] = useState("");
  const [preview, setPreview] = useState<string[] | null>(null);
  const previewing = useMutation({
    mutationFn: () =>
      apiPost<ChangeResult>("/api/import-github", { base: {}, label: label.trim(), dryRun: true }),
    onSuccess: (answer) => setPreview(answer.notices),
    onError: (error) => toast.error(errorText(error)),
  });
  const labelled = useChange(() => {
    setPreview(null);
    setRefresh((r) => r + 1);
  });

  return (
    <div className="mx-auto flex max-w-6xl flex-col gap-4 p-4">
      <header className="flex flex-wrap items-center gap-2">
        <h1 className="text-xl font-semibold">Import from GitHub</h1>
        <span className="text-sm text-muted-foreground">
          The repository&apos;s open issues; an imported issue becomes an Inbox item with its text in{" "}
          <span className="font-mono">issue.md</span>. Nothing is posted to GitHub.
        </span>
        <Button
          size="sm"
          variant="outline"
          className="ml-auto"
          disabled={issues.isFetching}
          onClick={() => setRefresh((r) => r + 1)}
        >
          <RefreshCwIcon /> Read again
        </Button>
      </header>
      {blocked ? <Alert tone="info">Importing is not possible now: {blocked}</Alert> : null}
      {issues.error ? <Alert tone="bad">GitHub could not be read: {errorText(issues.error)}</Alert> : null}
      {issues.isLoading ? <Skeleton className="h-40" /> : null}
      {issues.data ? (
        <Card className="overflow-x-auto p-0">
          <table className="w-full text-sm" aria-label="Open issues">
            <thead className="border-b bg-muted/40 text-left text-xs text-muted-foreground">
              <tr>
                <th className="p-2">
                  <input
                    type="checkbox"
                    aria-label="Select every new issue"
                    checked={importable.length > 0 && importable.every((i) => selected.has(i.number))}
                    onChange={(e) =>
                      setSelected(e.target.checked ? new Set(importable.map((i) => i.number)) : new Set())
                    }
                  />
                </th>
                <th className="p-2">#</th>
                <th className="p-2">Issue</th>
                <th className="p-2">Opened</th>
                <th className="p-2">In the backlog</th>
                <th className="p-2">Type</th>
                <th className="p-2">Area</th>
                <th className="p-2">Sev</th>
              </tr>
            </thead>
            <tbody>
              {rows.length === 0 ? (
                <tr>
                  <td colSpan={8} className="p-3 text-muted-foreground">
                    No open issues.
                  </td>
                </tr>
              ) : null}
              {rows.map((issue) => {
                const fresh = issue.skip === null;
                const c = choiceOf(issue);
                return (
                  <tr
                    key={issue.number}
                    className="border-b last:border-0"
                    aria-label={`Issue ${issue.number}`}
                  >
                    <td className="p-2">
                      {fresh ? (
                        <input
                          type="checkbox"
                          aria-label={`Select issue ${issue.number}`}
                          checked={selected.has(issue.number)}
                          onChange={(e) =>
                            setSelected((s) => {
                              const next = new Set(s);
                              if (e.target.checked) next.add(issue.number);
                              else next.delete(issue.number);
                              return next;
                            })
                          }
                        />
                      ) : null}
                    </td>
                    <td className="p-2 font-mono tabular-nums">
                      <a
                        href={issue.url}
                        target="_blank"
                        rel="noopener noreferrer"
                        className="text-primary hover:underline"
                      >
                        {issue.number}
                        <ExternalLinkIcon className="ml-0.5 inline size-3" aria-hidden />
                      </a>
                    </td>
                    <td className="p-2">
                      <div>{issue.title}</div>
                      <div className="flex flex-wrap gap-1">
                        {issue.labels.map((l) => (
                          <Badge key={l} variant="outline">
                            {l}
                          </Badge>
                        ))}
                      </div>
                    </td>
                    <td className="p-2 text-xs whitespace-nowrap text-muted-foreground">
                      {issue.author}
                      <br />
                      {relativeTime(issue.created)}
                    </td>
                    <td className="p-2 text-xs">
                      {issue.imported ? (
                        <AppLink
                          href={`/items/${issue.imported}`}
                          className="font-mono text-primary hover:underline"
                        >
                          {issue.imported}
                        </AppLink>
                      ) : issue.skip ? (
                        <span className="text-muted-foreground">skipped: {issue.skip}</span>
                      ) : (
                        <Badge variant="primary">new</Badge>
                      )}
                    </td>
                    <td className="p-2">
                      {fresh ? (
                        <NativeSelect
                          aria-label={`Type of issue ${issue.number}`}
                          className="min-w-[9.5rem]"
                          value={c.type}
                          onChange={(e) => choose(issue, { type: e.target.value as Choice["type"] })}
                        >
                          {TYPES.map((t) => (
                            <option key={t}>{t}</option>
                          ))}
                        </NativeSelect>
                      ) : null}
                    </td>
                    <td className="p-2">
                      {fresh ? (
                        <NativeSelect
                          aria-label={`Area of issue ${issue.number}`}
                          className="min-w-[9.5rem]"
                          value={c.area}
                          onChange={(e) => choose(issue, { area: e.target.value })}
                        >
                          {(areas.length ? areas : [c.area]).map((a) => (
                            <option key={a}>{a}</option>
                          ))}
                        </NativeSelect>
                      ) : null}
                    </td>
                    <td className="p-2">
                      {fresh ? (
                        <Input
                          aria-label={`Severity of issue ${issue.number}`}
                          type="number"
                          min={0}
                          max={10}
                          className="w-16"
                          value={c.severity}
                          onChange={(e) =>
                            choose(issue, {
                              severity: Math.max(0, Math.min(10, Number(e.target.value) || 0)),
                            })
                          }
                        />
                      ) : null}
                    </td>
                  </tr>
                );
              })}
            </tbody>
          </table>
          <div className="flex items-center gap-2 border-t p-2">
            <Button
              disabled={selected.size === 0 || batch.isPending || blocked !== ""}
              title={blocked || undefined}
              onClick={() => {
                // one import per click, also for a fast double click (review 429, round 2)
                if (batching.current) return;
                batching.current = true;
                batch.mutate(undefined, { onSettled: () => (batching.current = false) });
              }}
            >
              <DownloadIcon /> Import selected ({selected.size})
            </Button>
            <span className="text-xs text-muted-foreground">
              Read {relativeTime(issues.data.fetchedAt)}. Each issue is one change in the tray (undo per
              issue).
            </span>
          </div>
        </Card>
      ) : null}
      {results ? (
        <Card className="flex flex-col gap-1 p-3 text-sm" aria-label="Import results">
          <div className="font-medium">Results</div>
          {results.map((r) => (
            <div key={r.number}>
              #{r.number}:{" "}
              {r.ok && r.slug ? (
                <AppLink href={`/items/${r.slug}`} className="font-mono text-primary hover:underline">
                  {r.slug}
                </AppLink>
              ) : (
                <span className="text-bad">{r.refused ?? "not imported"}</span>
              )}
            </div>
          ))}
        </Card>
      ) : null}
      <div className="grid gap-4 md:grid-cols-2">
        <Card className="flex flex-col gap-2 p-3">
          <h2 className="font-medium">An issue by number</h2>
          <p className="text-xs text-muted-foreground">
            Also a closed issue; refused when it is already in the backlog.
          </p>
          <div className="grid grid-cols-4 gap-2">
            <div>
              <Label htmlFor="gh-number">Number</Label>
              <Input
                id="gh-number"
                inputMode="numeric"
                value={number}
                onChange={(e) => setNumber(e.target.value.replace(/\D/g, ""))}
              />
            </div>
            <div>
              <Label htmlFor="gh-type">Type</Label>
              <NativeSelect
                id="gh-type"
                value={numberChoice.type}
                onChange={(e) => setNumberChoice((c) => ({ ...c, type: e.target.value as Choice["type"] }))}
              >
                {TYPES.map((t) => (
                  <option key={t}>{t}</option>
                ))}
              </NativeSelect>
            </div>
            <div>
              <Label htmlFor="gh-area">Area</Label>
              <NativeSelect
                id="gh-area"
                className="min-w-[9.5rem]"
                value={numberChoice.area}
                onChange={(e) => setNumberChoice((c) => ({ ...c, area: e.target.value }))}
              >
                {(areas.length ? areas : [numberChoice.area]).map((a) => (
                  <option key={a}>{a}</option>
                ))}
              </NativeSelect>
            </div>
            <div>
              <Label htmlFor="gh-severity">Severity</Label>
              <Input
                id="gh-severity"
                type="number"
                min={0}
                max={10}
                value={numberChoice.severity}
                onChange={(e) =>
                  setNumberChoice((c) => ({
                    ...c,
                    severity: Math.max(0, Math.min(10, Number(e.target.value) || 0)),
                  }))
                }
              />
            </div>
          </div>
          <Button
            className="self-start"
            disabled={!number || single.mutation.isPending || blocked !== ""}
            title={blocked || undefined}
            onClick={() =>
              single.mutation.mutate({
                path: "/api/import-github",
                body: { base: {}, number: Number(number), ...numberChoice },
              })
            }
          >
            <DownloadIcon /> Import #{number || "…"}
          </Button>
          <ChangeProblemBox problem={single.problem} />
        </Card>
        <Card className="flex flex-col gap-2 p-3">
          <h2 className="font-medium">Every new issue with a label</h2>
          <p className="text-xs text-muted-foreground">
            The area is panels-ui (help-docs for documentation); the type comes from the labels. Preview
            first.
          </p>
          <div className="flex items-end gap-2">
            <div className="flex-1">
              <Label htmlFor="gh-label">Label</Label>
              <Input
                id="gh-label"
                value={label}
                onChange={(e) => {
                  setLabel(e.target.value);
                  setPreview(null);
                }}
                placeholder="ai backlog"
              />
            </div>
            <Button
              variant="outline"
              disabled={!label.trim() || previewing.isPending}
              onClick={() => previewing.mutate()}
            >
              <EyeIcon /> Preview
            </Button>
          </div>
          {preview ? (
            <ul
              className="max-h-48 overflow-y-auto rounded border bg-muted/40 p-2 font-mono text-xs"
              aria-label="Preview"
            >
              {preview.map((line, i) => (
                <li key={i}>{line}</li>
              ))}
            </ul>
          ) : null}
          <Button
            className="self-start"
            disabled={preview === null || labelled.mutation.isPending || blocked !== ""}
            title={blocked || (preview === null ? "preview first" : undefined)}
            onClick={() =>
              labelled.mutation.mutate({
                path: "/api/import-github",
                body: { base: {}, label: label.trim() },
              })
            }
          >
            <DownloadIcon /> Import what the preview lists
          </Button>
          <ChangeProblemBox problem={labelled.problem} />
        </Card>
      </div>
    </div>
  );
}
