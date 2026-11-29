// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The attachments of an item (feature 429, user story 3): files stored with the item in its
 * folder (`attachments/`), added by a file chooser, by dropping files, or by pasting an image in
 * the conversation; listed with a preview (images as images, UTF-8 text as text, anything else as
 * a download) and removable. Every add and remove is a change of the backlog through the backlog
 * tool (tray, undo, gate, frozen item); the tool enforces the names and the limits, the page
 * checks them first so a refused upload is not sent.
 */

import { useMutation, useQuery, useQueryClient } from "@tanstack/react-query";
import {
  DownloadIcon,
  EyeIcon,
  FileIcon,
  ImageIcon,
  PaperclipIcon,
  Trash2Icon,
  UploadIcon,
} from "lucide-react";
import { useEffect, useMemo, useRef, useState, type DragEvent, type ReactNode } from "react";
import { toast } from "sonner";
import {
  ATTACHMENT_MAX_FILE,
  ATTACHMENT_MAX_ITEM,
  attachmentKind,
  attachmentNameProblem,
  type Attachment,
  type ChangeResult,
  type Item,
} from "@backlog-app/shared";
import { Button } from "@/components/ui/button.tsx";
import { Dialog, DialogContent, DialogFooter } from "@/components/ui/overlays.tsx";
import { Alert, Skeleton } from "@/components/ui/primitives.tsx";
import { apiBlob, apiPost, ApiFailure, errorText, fileBase64 } from "@/lib/api.ts";
import { itemReason, useWriteAccess } from "@/features/gate/gate-banner.tsx";
import { cn } from "@/lib/utils.ts";

/**
 * A size for people.
 *
 * @param bytes - The size.
 * @returns `12 KB`, `3.4 MB`.
 */
export function humanSize(bytes: number): string {
  if (bytes >= 1024 * 1024) return `${(bytes / 1024 / 1024).toFixed(1)} MB`;
  if (bytes >= 1024) return `${Math.round(bytes / 1024)} KB`;
  return `${bytes} B`;
}

/** What to do when an attachment of the same name exists. */
export type Collision = "refuse" | "replace" | "number";

/**
 * The address of an attachment's bytes.
 *
 * @param slug - The item.
 * @param name - The attachment.
 * @returns The API path.
 */
export function attachmentUrl(slug: string, name: string): string {
  return `/api/items/${slug}/attachments/${encodeURIComponent(name)}`;
}

/**
 * Why a file cannot be attached, before it is sent (the tool's rules), or null.
 *
 * @param file - The file.
 * @param name - The name it gets.
 * @param existing - The item's attachments.
 * @returns The reason, or null.
 */
export function uploadProblem(file: Blob, name: string, existing: readonly Attachment[]): string | null {
  const problem = attachmentNameProblem(name);
  if (problem) return `attachment name '${name}': ${problem}`;
  if (file.size === 0) return `${name} is empty`;
  if (file.size > ATTACHMENT_MAX_FILE)
    return `${name} is ${file.size} bytes - the limit is ${ATTACHMENT_MAX_FILE} bytes (10 MB) per file`;
  const total = existing
    .filter((a) => a.name.toLowerCase() !== name.toLowerCase())
    .reduce((s, a) => s + a.size, 0);
  if (total + file.size > ATTACHMENT_MAX_ITEM)
    return `the item's attachments would be ${humanSize(total + file.size)} - the limit is 25 MB per item`;
  return null;
}

/**
 * Uploads attachments of one item.
 *
 * @param slug - The item.
 * @returns The mutation: `{ file, name, onCollision }` to the stored name.
 */
export function useUploadAttachment(slug: string) {
  const queryClient = useQueryClient();
  return useMutation({
    mutationFn: async ({ file, name, onCollision }: { file: Blob; name: string; onCollision: Collision }) => {
      const base64 = await fileBase64(file);
      return apiPost<ChangeResult & { name: string }>(`/api/items/${slug}/attachments`, {
        base: {},
        name,
        base64,
        onCollision,
      });
    },
    onSuccess: () => {
      void queryClient.invalidateQueries({ queryKey: ["item"] });
      void queryClient.invalidateQueries({ queryKey: ["board"] });
      void queryClient.invalidateQueries({ queryKey: ["tray"] });
      void queryClient.invalidateQueries({ queryKey: ["chat", slug] });
    },
  });
}

/**
 * The bytes of an attachment as an object URL (revoked when it is no longer shown).
 *
 * @param slug - The item.
 * @param name - The attachment.
 * @param enabled - Load now.
 * @returns The URL, the blob and the query state.
 */
function useAttachmentBlob(slug: string, name: string, enabled: boolean) {
  const query = useQuery({
    queryKey: ["item", slug, "attachment", name],
    queryFn: ({ signal }) => apiBlob(attachmentUrl(slug, name), signal),
    enabled,
    staleTime: 60_000,
  });
  const url = useMemo(() => (query.data ? URL.createObjectURL(query.data) : null), [query.data]);
  useEffect(
    () => () => {
      if (url) URL.revokeObjectURL(url);
    },
    [url],
  );
  return { url, blob: query.data ?? null, error: query.error, loading: query.isLoading };
}

/**
 * The text of a blob when it is UTF-8 text (no NUL in the first 64 KiB), else null.
 *
 * @param blob - The bytes.
 * @returns The text, or null.
 */
async function textOf(blob: Blob): Promise<string | null> {
  const bytes = new Uint8Array(await blob.slice(0, 1024 * 1024).arrayBuffer());
  if (bytes.slice(0, 64 * 1024).includes(0)) return null;
  try {
    // stream: a character cut at the 1 MB end is held back, not an error
    return new TextDecoder("utf-8", { fatal: true }).decode(bytes, { stream: blob.size > bytes.length });
  } catch {
    // Not UTF-8: Czech logs are often Windows-1250 (review 429, round 2) - shown so, and said so.
    const cp = new TextDecoder("windows-1250").decode(bytes);
    return `(not UTF-8 - shown as Windows-1250)\n\n${cp}`;
  }
}

/**
 * The preview of one attachment.
 *
 * @param props - The item, the attachment, and the close handler.
 * @returns The dialog.
 */
function AttachmentViewer({
  slug,
  attachment,
  onClose,
}: {
  /** The item. */ slug: string;
  /** The attachment. */ attachment: Attachment;
  /** Closes it. */ onClose: () => void;
}) {
  const image = attachmentKind(attachment.name) === "image";
  const { url, blob, error, loading } = useAttachmentBlob(slug, attachment.name, true);
  const [text, setText] = useState<string | null | undefined>(undefined);
  useEffect(() => {
    if (!blob || image) return;
    let alive = true;
    void textOf(blob).then((t) => {
      if (alive) setText(t);
    });
    return () => {
      alive = false;
    };
  }, [blob, image]);
  return (
    <Dialog open onOpenChange={(open) => !open && onClose()}>
      <DialogContent title={attachment.name} wide className="max-w-5xl">
        {error ? <Alert tone="bad">{errorText(error)}</Alert> : null}
        {loading ? <Skeleton className="h-48" /> : null}
        {image && url ? (
          <img src={url} alt={attachment.name} className="mx-auto max-h-[70vh] max-w-full object-contain" />
        ) : null}
        {!image && text ? (
          <pre className="max-h-[65vh] overflow-auto rounded bg-muted p-3 font-mono text-xs whitespace-pre-wrap">
            {text}
            {blob && blob.size > 1024 * 1024 ? "\n… (only the first 1 MB is shown)" : ""}
          </pre>
        ) : null}
        {!image && text === null ? (
          <p className="text-sm text-muted-foreground">This file is not text; download it to open it.</p>
        ) : null}
        <DialogFooter>
          {url ? (
            <Button asChild variant="outline">
              <a href={url} download={attachment.name}>
                <DownloadIcon /> Download
              </a>
            </Button>
          ) : null}
          <Button onClick={onClose}>Close</Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}

/**
 * A small preview of an image attachment.
 *
 * @param props - The item and the attachment.
 * @returns The element.
 */
function Thumb({
  slug,
  attachment,
}: {
  /** The item. */ slug: string;
  /** The attachment. */ attachment: Attachment;
}) {
  const image = attachmentKind(attachment.name) === "image";
  const { url } = useAttachmentBlob(slug, attachment.name, image);
  if (!image) return <FileIcon className="size-8 text-muted-foreground" aria-hidden />;
  return url ? (
    <img src={url} alt="" className="size-12 rounded border object-cover" />
  ) : (
    <ImageIcon className="size-8 text-muted-foreground" aria-hidden />
  );
}

/**
 * The question after an upload was refused for a name collision.
 *
 * @param props - The name, the existing name, and the handlers.
 * @returns The dialog.
 */
export function CollisionDialog({
  name,
  onChoose,
}: {
  /** The new file's name. */ name: string;
  /** Called with the choice (null = cancel). */ onChoose: (choice: Collision | null) => void;
}) {
  return (
    <Dialog open onOpenChange={(open) => !open && onChoose(null)}>
      <DialogContent title="An attachment of this name exists">
        <p className="text-sm">
          The item already has an attachment named <span className="font-mono">{name}</span> (ignoring case).
          Replace it, or keep both (the new one gets a numbered name)?
        </p>
        <DialogFooter>
          <Button variant="ghost" onClick={() => onChoose(null)}>
            Cancel
          </Button>
          <Button variant="outline" onClick={() => onChoose("number")}>
            Keep both
          </Button>
          <Button onClick={() => onChoose("replace")}>Replace</Button>
        </DialogFooter>
      </DialogContent>
    </Dialog>
  );
}

/**
 * Uploads files with the collision question; used by the item page and the conversation.
 *
 * @param slug - The item.
 * @param item - The item as loaded, or nothing yet: the upload never waits for it (a pasted
 *   screenshot is never dropped silently); its attachments only add the page's own checks of the
 *   per-item limit and the collision, which the backlog tool makes anyway.
 * @returns `add(files)` resolving to the stored names, the dialog to render, and whether it works.
 */
export function useAttachFiles(
  slug: string,
  item: Item | null | undefined,
): {
  add: (files: { file: Blob; name: string }[], collision?: Collision) => Promise<string[]>;
  dialog: ReactNode;
  busy: boolean;
} {
  const upload = useUploadAttachment(slug);
  const [asking, setAsking] = useState<{ name: string; resolve: (c: Collision | null) => void } | null>(null);
  /**
   * Asks the maintainer how to resolve a collision.
   *
   * @param name - The colliding name.
   * @returns The choice.
   */
  const ask = (name: string): Promise<Collision | null> =>
    new Promise((resolve) => setAsking({ name, resolve }));
  /**
   * Uploads files one by one; a name collision asks the maintainer.
   *
   * @param files - The files with their names.
   * @param collision - The first attempt's collision mode.
   * @returns The stored names.
   */
  const add = async (
    files: { file: Blob; name: string }[],
    collision: Collision = "refuse",
  ): Promise<string[]> => {
    if (!slug) return [];
    const stored: string[] = [];
    for (const { file, name } of files) {
      const problem = uploadProblem(file, name, item?.files.attachments ?? []);
      if (problem) {
        toast.error(problem);
        continue;
      }
      try {
        const answer = await upload.mutateAsync({ file, name, onCollision: collision });
        stored.push(answer.name);
        toast.success(`Attached ${answer.name}`);
      } catch (error) {
        if (
          error instanceof ApiFailure &&
          error.code === "refused" &&
          error.message.includes("replace it or keep both")
        ) {
          const choice = await ask(name);
          setAsking(null);
          if (!choice) continue;
          try {
            const answer = await upload.mutateAsync({ file, name, onCollision: choice });
            stored.push(answer.name);
            toast.success(`${choice === "replace" ? "Replaced" : "Attached"} ${answer.name}`);
          } catch (again) {
            toast.error(errorText(again));
          }
          continue;
        }
        toast.error(errorText(error));
      }
    }
    return stored;
  };
  const dialog = asking ? <CollisionDialog name={asking.name} onChoose={(c) => asking.resolve(c)} /> : null;
  return { add, dialog, busy: upload.isPending };
}

/**
 * The files of a drop event.
 *
 * @param event - The drop.
 * @returns The files with their names.
 */
export function droppedFiles(event: DragEvent): { file: Blob; name: string }[] {
  return [...event.dataTransfer.files].map((f) => ({ file: f, name: f.name.normalize("NFC") }));
}

/**
 * The attachments of an item: list, preview, add (chooser, drop), remove.
 *
 * @param props - The item.
 * @returns The element.
 */
export function AttachmentsSection({ item }: { /** The item. */ item: Item }) {
  const queryClient = useQueryClient();
  const access = useWriteAccess();
  const blocked = itemReason(access, item.slug);
  const [viewing, setViewing] = useState<Attachment | null>(null);
  const [over, setOver] = useState(false);
  const input = useRef<HTMLInputElement>(null);
  const { add, dialog, busy } = useAttachFiles(item.slug, item);
  const remove = useMutation({
    mutationFn: (name: string) =>
      apiPost<ChangeResult>(`/api/items/${item.slug}/attachments/${encodeURIComponent(name)}/remove`, {
        base: { item: item.revision },
      }),
    onSuccess: (_r, name) => {
      toast.success(`Removed ${name} (Undo in the change tray brings it back)`);
      void queryClient.invalidateQueries({ queryKey: ["item"] });
      void queryClient.invalidateQueries({ queryKey: ["board"] });
      void queryClient.invalidateQueries({ queryKey: ["tray"] });
    },
    onError: (error) => toast.error(errorText(error)),
  });
  const list = item.files.attachments;
  const total = list.reduce((s, a) => s + a.size, 0);
  return (
    <section
      aria-label="Attachments"
      className={cn(
        "flex flex-col gap-2 rounded-md border border-dashed p-3",
        over && "border-primary bg-primary/5",
      )}
      onDragOver={(e) => {
        if (blocked) return;
        e.preventDefault();
        setOver(true);
      }}
      onDragLeave={() => setOver(false)}
      onDrop={(e) => {
        e.preventDefault();
        setOver(false);
        if (blocked) return;
        void add(droppedFiles(e));
      }}
    >
      <div className="flex flex-wrap items-center gap-2">
        <h3 className="text-xs font-semibold tracking-wide text-muted-foreground uppercase">
          <PaperclipIcon className="mr-1 inline size-3.5" aria-hidden />
          Attachments ({list.length})
        </h3>
        {list.length > 0 ? (
          <span className="text-xs text-muted-foreground">{humanSize(total)} of 25 MB</span>
        ) : null}
        <Button
          size="sm"
          variant="outline"
          className="ml-auto"
          disabled={blocked !== "" || busy}
          title={blocked || undefined}
          onClick={() => input.current?.click()}
        >
          <UploadIcon /> Add files…
        </Button>
        <input
          ref={input}
          type="file"
          multiple
          className="hidden"
          aria-label="Choose files to attach"
          onChange={(e) => {
            const files = [...(e.target.files ?? [])].map((f) => ({
              file: f,
              name: f.name.normalize("NFC"),
            }));
            e.target.value = "";
            void add(files);
          }}
        />
      </div>
      {list.length === 0 ? (
        <p className="text-sm text-muted-foreground">
          No attachments. Drop files here or add them: screenshots, logs, samples - stored with the item, read
          by the planning conversation and by an autonomous run (at most 10 MB per file, 25 MB per item).
        </p>
      ) : (
        <ul className="flex flex-col gap-1.5">
          {list.map((a) => (
            <li key={a.name} className="flex items-center gap-2 text-sm">
              <Thumb slug={item.slug} attachment={a} />
              <button
                type="button"
                className="min-w-0 truncate text-left text-primary hover:underline"
                onClick={() => setViewing(a)}
              >
                {a.name}
              </button>
              <span className="text-xs text-muted-foreground">{humanSize(a.size)}</span>
              <Button
                size="sm"
                variant="ghost"
                className="ml-auto"
                onClick={() => setViewing(a)}
                aria-label={`View ${a.name}`}
              >
                <EyeIcon />
              </Button>
              <Button
                size="sm"
                variant="ghost"
                disabled={blocked !== "" || remove.isPending}
                title={blocked || `Remove ${a.name}`}
                aria-label={`Remove ${a.name}`}
                onClick={() => remove.mutate(a.name)}
              >
                <Trash2Icon />
              </Button>
            </li>
          ))}
        </ul>
      )}
      {blocked ? <p className="text-xs text-muted-foreground">{blocked}</p> : null}
      {viewing ? (
        <AttachmentViewer slug={item.slug} attachment={viewing} onClose={() => setViewing(null)} />
      ) : null}
      {dialog}
    </section>
  );
}
