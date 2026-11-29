// SPDX-FileCopyrightText: 2026 Pavel Stupka
// SPDX-License-Identifier: GPL-2.0-or-later

/**
 * @file The attachment rules as the page checks them before an upload (feature 429). The backlog
 * tool is the authority (`attachment_name_problem`, the limits); this mirror only saves an upload
 * that would be refused, and its messages match the tool's.
 */

/** Bytes per file (10 MB). */
export const ATTACHMENT_MAX_FILE = 10 * 1024 * 1024;

/** Bytes per item (25 MB). */
export const ATTACHMENT_MAX_ITEM = 25 * 1024 * 1024;

/** Files per item. */
export const ATTACHMENT_MAX_COUNT = 100;

/** Characters of a name. */
export const ATTACHMENT_NAME_MAX = 120;

/** The largest request body of an upload: the base64 of 10 MB plus the JSON around it. */
export const ATTACHMENT_MAX_BODY = 15 * 1024 * 1024;

/** Windows device names (also with an extension), with `0` and the superscript digits. */
const RESERVED = new Set([
  "CON",
  "PRN",
  "AUX",
  "NUL",
  ...[..."0123456789¹²³"].flatMap((d) => [`COM${d}`, `LPT${d}`]),
]);

/**
 * Why a name is not allowed for an attachment, or null.
 *
 * @param name - The file name.
 * @returns The rule it breaks, or null.
 */
export function attachmentNameProblem(name: string): string | null {
  if (!name) return "the name is empty";
  if (name.normalize("NFC") !== name) return "the name must be in Unicode normal form C";
  if (/\p{Cs}/u.test(name)) return "the name contains an unpaired surrogate (not valid Unicode)";
  // Windows counts UTF-16 units, as a JavaScript string does (an emoji is two)
  if (name.length > ATTACHMENT_NAME_MAX) return `the name is longer than ${ATTACHMENT_NAME_MAX} characters`;
  if ([...name].some((ch) => ch.charCodeAt(0) < 32 || ch.charCodeAt(0) === 127)) {
    return "the name contains a control character";
  }
  if (/\p{Cf}/u.test(name)) {
    return "the name contains an invisible formatting character (bidi override, zero-width, BOM)";
  }
  if (/~\d/.test(name))
    return "a '~' followed by a digit looks like a Windows short name (8.3) of another file";
  if (/[<>:"/\\|?*]/.test(name)) return "the name contains a character Windows forbids in file names";
  if (name.startsWith(".")) return "the name must not start with a dot";
  if (name.endsWith(".") || name.endsWith(" ")) return "the name must not end with a dot or a space";
  if (name.startsWith(" ")) return "the name must not start with a space";
  const base = (name.split(".")[0] ?? "").trimEnd().toUpperCase();
  if (RESERVED.has(base)) return `'${name.split(".")[0]}' is a reserved device name on Windows`;
  return null;
}

/**
 * A name a pasted image gets: `pasted-YYYYMMDD-HHMMSSmmm.<ext>` (local time, with milliseconds:
 * two pastes in one second get two names).
 *
 * @param type - The image's MIME type.
 * @param now - The time.
 * @returns The name.
 */
export function pastedImageName(type: string, now: Date = new Date()): string {
  const ext =
    { "image/png": "png", "image/jpeg": "jpg", "image/gif": "gif", "image/webp": "webp", "image/bmp": "bmp" }[
      type
    ] ?? "png";
  /**
   * Two digits.
   *
   * @param n - A number.
   * @returns It padded.
   */
  const two = (n: number): string => String(n).padStart(2, "0");
  const ms = String(now.getMilliseconds()).padStart(3, "0");
  return `pasted-${now.getFullYear()}${two(now.getMonth() + 1)}${two(now.getDate())}-${two(now.getHours())}${two(now.getMinutes())}${two(now.getSeconds())}${ms}.${ext}`;
}

/** Extensions shown as images (the server serves exactly these as `image/*`). */
export const IMAGE_EXTENSIONS: Record<string, string> = {
  png: "image/png",
  jpg: "image/jpeg",
  jpeg: "image/jpeg",
  gif: "image/gif",
  webp: "image/webp",
  bmp: "image/bmp",
};

/**
 * The kind of an attachment by its name.
 *
 * @param name - The file name.
 * @returns `image` for the image extensions, else `file` (text is decided by the content).
 */
export function attachmentKind(name: string): "image" | "file" {
  const ext = name.includes(".") ? (name.split(".").at(-1) ?? "").toLowerCase() : "";
  return ext in IMAGE_EXTENSIONS ? "image" : "file";
}
