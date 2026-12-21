"""Entry matching between an English template and a legacy translation.

The template defines the structure that must be reproduced exactly (``.slt``
import is positional). A legacy file describes a *different*, older structure,
so entries are carried over by identity, not by position:

* ``[MENU n]`` command row               -> ``("MENU", n, entry_id)``
* ``[MENU n]`` popup row (id 0)          -> ``("MENU", n, "#popup:<anchor>:<rank>")``
* ``[STRINGTABLE n]`` row                -> ``("STRINGTABLE", n, entry_id)``
* ``[DIALOG n]`` control row             -> ``("DIALOG", n, control_id)``
* ``[DIALOG n]`` caption row             -> ``("DIALOG", n, "#caption")``

That *entry key* names the template entry in the merge plan and in the
``.origin`` sidecar (``<kind>:<n>:<slot>``). Matching a template entry to its
legacy translation uses the *identity*, which is the same key except for a
string: a string id is unique in a module, while ``n`` of ``[STRINGTABLE n]``
is only the ordinal of its 16-id bundle and shifts when a bundle is removed or
added - so a string is identified by its id alone (feature 517; before it, a
removed bundle turned every later string into a gap, 079 / 084).

A popup has no id of its own - every popup row carries 0 - so it is named by
its *anchor*, the id of the first command row after it (``end`` if none), and
its *rank* among the earlier popups of the section with the same anchor (an
outer popup and the submenu it opens with share the anchor). Before feature
517 all popups shared the key ``0`` and every popup of a menu received the
caption of the last one. A popup inserted or removed elsewhere does not move
the others; a popup whose first command changed becomes a gap rather than
taking another popup's caption.

Anything the legacy file does not cover is a gap to be machine-translated;
anything it covers that the template does not is obsolete and dropped
(spec FR-014).
"""

from __future__ import annotations

import re
from dataclasses import dataclass

from .slt import Row, Section, SltFile

CAPTION_KEY = "#caption"

#: One accelerator marker (``&&`` is a literal ampersand).
_SINGLE_AMP = re.compile(r"(?<!&)&(?!&)")

#: Text that carries no translatable content -- empty, or only separators and
#: placeholders. Sending these to a translation service wastes quota and risks
#: mangling them.
_NON_TRANSLATABLE = {"", "-", "--", "---"}

#: Words that must stay English in a user interface. "OK" is the button label
#: every one of these locales uses; DeepL renders it as "Dobře" / "Gut" /
#: "Хорошо", which is correct prose and wrong for a button.
_KEEP_ENGLISH = {"ok", "n/a", "id", "url", "ip", "dns", "ftp", "sftp", "http",
                 "https", "crc", "md5", "sha", "utf-8", "ascii", "ansi"}

#: Resource-editor placeholder names for controls that never display their
#: text (list boxes, progress bars, edit fields). Translating "List1" into
#: "Seznam 1" costs quota and achieves nothing.
_CONTROL_PLACEHOLDER = re.compile(
    r"^(?:List|Progress|Edit|Static|Button|Combo|Check|Radio|Group|Tree|Tab|"
    r"Slider|Spin|Scroll|Animate|Hotkey|Header|Custom|RichEdit)\d+$"
)


POPUP_PREFIX = "#popup"


def section_slots(section: Section) -> list[object]:
    """The third part of every row's entry key, in row order (see the module doc)."""
    rows = section.rows
    is_menu = section.kind == "MENU"
    anchors: list[object] = [None] * len(rows)
    following: object = "end"
    for i in range(len(rows) - 1, -1, -1):
        anchors[i] = following
        if not (is_menu and rows[i].entry_id == 0):
            following = rows[i].entry_id
    ranks: dict[object, int] = {}
    slots: list[object] = []
    for i, row in enumerate(rows):
        if section.kind == "DIALOG" and i == 0:
            slots.append(CAPTION_KEY)
        elif is_menu and row.entry_id == 0:
            rank = ranks.get(anchors[i], 0)
            ranks[anchors[i]] = rank + 1
            slots.append(f"{POPUP_PREFIX}:{anchors[i]}:{rank}")
        else:
            slots.append(row.entry_id)
    return slots


def section_keys(section: Section) -> list[tuple[str, int, object]]:
    """Entry keys of every row of ``section``, in row order."""
    return [(section.kind, section.number, slot) for slot in section_slots(section)]


def entry_key(section: Section, row: Row, index: int) -> tuple[str, int, object]:
    """Entry key of ``row`` at ``index`` of ``section``.

    Only a popup needs the rest of the section (its anchor); every other row's
    key follows from the row itself, so a row not (yet) in ``section`` works too.
    Iterate with :func:`section_keys` when every row is needed.
    """
    if section.kind == "DIALOG" and index == 0:
        return (section.kind, section.number, CAPTION_KEY)
    if section.kind == "MENU" and row.entry_id == 0:
        return section_keys(section)[index]
    return (section.kind, section.number, row.entry_id)


@dataclass(frozen=True)
class PopupShape:
    """What a popup must still look like for its translation to be carried over.

    The key (anchor + rank) finds the candidate; the shape rejects a candidate
    whose menu changed around it, so a caption is never handed to another popup
    (review of feature 517): ``commands`` are the command ids between the popup
    and the next popup row; ``chain`` is how many popups share its anchor;
    ``others`` are the command ids under the section's other popups.
    """

    commands: frozenset
    chain: int
    last: bool  # the last popup of its section (whose provenance pre-517 sidecars hold)
    others: frozenset = frozenset()

    def carries(self, legacy: "PopupShape") -> bool:
        """True when a translation of ``legacy`` may be carried to this popup.

        A command added to or removed from a popup keeps its caption (one
        command set contains the other); a different chain of popups on the same
        anchor, a popup that gained its first command or lost its last, or a
        command that came from or went to another popup (review 2 of 517: a
        removed popup's commands joining the next one) do not.
        """
        if self.chain != legacy.chain:
            return False
        if (self.commands - legacy.commands) & legacy.others:
            return False  # a command came from another popup
        if (legacy.commands - self.commands) & self.others:
            return False  # a command went to another popup
        if not self.commands or not legacy.commands:
            return self.commands == legacy.commands
        return self.commands <= legacy.commands or legacy.commands <= self.commands


def popup_shapes(section: Section) -> dict[int, PopupShape]:
    """``{row index: PopupShape}`` for every popup row of a MENU section."""
    if section.kind != "MENU":
        return {}
    rows = section.rows
    popups = [i for i, r in enumerate(rows) if r.entry_id == 0]
    slots = section_slots(section)
    anchor_of = {i: str(slots[i]).rsplit(":", 1)[0] for i in popups}
    chain = {a: sum(1 for i in popups if anchor_of[i] == a) for a in anchor_of.values()}
    every = frozenset(r.entry_id for r in rows if r.entry_id != 0)
    out: dict[int, PopupShape] = {}
    for n, i in enumerate(popups):
        stop = popups[n + 1] if n + 1 < len(popups) else len(rows)
        commands = frozenset(r.entry_id for r in rows[i + 1:stop])
        out[i] = PopupShape(commands, chain[anchor_of[i]], n == len(popups) - 1, every - commands)
    return out


def identity(key: tuple[str, int, object]) -> tuple[str, int | None, object]:
    """What matches a template entry to a legacy one: the key without a string's bundle ordinal."""
    if key[0] == "STRINGTABLE":
        return (key[0], None, key[2])
    return key


def origin_key(key: tuple[str, int, object]) -> str:
    """The ``.origin`` sidecar's name for an entry key."""
    return f"{key[0]}:{key[1]}:{key[2]}"


def index_entries(slt: SltFile) -> dict[tuple[str, int, object], Row]:
    """Map every entry in a file to its entry key."""
    out: dict[tuple[str, int, object], Row] = {}
    for section in slt.sections:
        for key, row in zip(section_keys(section), section.rows):
            out[key] = row
    return out


def index_identities(slt: SltFile) -> dict[tuple, tuple[Row, tuple[str, int, object], PopupShape | None]]:
    """Map every entry's identity to ``(row, its entry key in this file, its popup shape)``.

    The entry key is what this file's own ``.origin`` sidecar names the row by,
    so provenance is read through it. Should a file ever repeat an identity
    (it cannot for valid resources), the last row wins, as before feature 517.
    """
    out: dict[tuple, tuple[Row, tuple[str, int, object], PopupShape | None]] = {}
    for section in slt.sections:
        shapes = popup_shapes(section)
        for i, (key, row) in enumerate(zip(section_keys(section), section.rows)):
            out[identity(key)] = (row, key, shapes.get(i))
    return out


def is_translatable(text: str) -> bool:
    """False for text a translator must not be asked to touch.

    Excludes empty strings, bare separators, and text made up entirely of
    placeholders or shortcut labels (``%s``, ``\\t``, ``&``), which carry no
    words to translate.
    """
    stripped = text.strip()
    if stripped in _NON_TRANSLATABLE:
        return False
    if stripped.lower() in _KEEP_ENGLISH:
        return False
    if _CONTROL_PLACEHOLDER.match(stripped):
        return False
    # Strip the mechanical parts and see whether any letters remain.
    probe = stripped
    for token in ("\\n", "\\r", "\\t", "\\\\", "&"):
        probe = probe.replace(token, "")
    i = 0
    while i < len(probe):
        if probe[i] == "%" and i + 1 < len(probe):
            i += 2
            continue
        if probe[i].isalpha():
            return True
        i += 1
    return False


@dataclass
class MatchStats:
    """Outcome of matching one (module, language) pair."""

    total: int = 0  # entries in the template
    human: int = 0  # carried over from the legacy translation
    machine: int = 0  # kept from a previous machine-translation run
    gap: int = 0  # need machine translation
    untranslatable: int = 0  # empty / placeholder-only, left as-is
    discarded: int = 0  # legacy entries with no template counterpart

    def as_row(self) -> str:
        return (
            f"total={self.total} human={self.human} machine={self.machine} "
            f"gap={self.gap} skip={self.untranslatable} discarded={self.discarded}"
        )


def match(
    template: SltFile,
    legacy: SltFile | None,
    origin: dict[str, str] | None = None,
    redo_accelerators: bool = False,
) -> tuple[dict, MatchStats]:
    """Decide, per template entry, where its text comes from.

    Returns ``(plan, stats)`` where ``plan`` maps each entry key to
    ``("human", text)``, ``("machine", text)``, ``("gap", english)`` or
    ``("skip", text)``.

    ``origin`` is the previous run's provenance sidecar. It matters because
    merging **overwrites** the file it read: without it, a second run would see
    last run's machine translations sitting at state=1 and promote them to
    "human", silently losing the distinction a reviewer needs. With it, machine
    text is kept (so re-runs cost no quota) but stays labelled, and only
    genuine gaps and previous English fallbacks are sent for translation.

    The sidecar describes the *legacy* file, so a carried entry's provenance is
    looked up under the key the legacy row had there (a string whose bundle
    moved keeps it). ``redo_accelerators`` treats a machine entry whose English
    carries an accelerator as a gap, so it is translated again.
    """
    stats = MatchStats()
    legacy_index = index_identities(legacy) if legacy is not None else {}
    used: set = set()
    plan: dict = {}
    origin = origin or {}

    for section in template.sections:
        shapes = popup_shapes(section)
        for i, (key, row) in enumerate(zip(section_keys(section), section.rows)):
            ident = identity(key)
            stats.total += 1
            english = row.text

            if not is_translatable(english):
                plan[key] = ("skip", english)
                stats.untranslatable += 1
                continue

            found = legacy_index.get(ident)
            if found is not None and i in shapes and (
                    found[2] is None or not shapes[i].carries(found[2])):
                found = None  # the menu changed around this popup: translate it again
            hit = found[0] if found is not None else None
            # A legacy entry counts only if it actually holds text and was
            # marked translated -- an untranslated legacy row is just English.
            has_text = hit is not None and hit.text and hit.state == 1 and hit.text != english
            was = origin.get(origin_key(found[1])) if found is not None else None
            if was is None and found is not None and found[2] is not None and found[2].last:
                # A sidecar written before feature 517 named every popup
                # MENU:<n>:0 and kept the kind of the last popup it wrote.
                was = origin.get(f"MENU:{found[1][1]}:0")
            if redo_accelerators and was == "machine" and _SINGLE_AMP.search(english):
                was = "english_fallback"

            # A translation identical to its English is legitimate for proper
            # nouns and technical tokens ("Histogram", "LZMA", "UTF-16").
            # Without provenance it is indistinguishable from an untranslated
            # row, so only the sidecar's word makes it count -- which stops
            # the same ~150 entries per language being re-sent to the engine
            # on every single run (and re-risking tokens like $(OriginalName)).
            same_text = (
                hit is not None and hit.text == english and hit.state == 1
                and was in ("human", "machine")
            )

            if same_text:
                plan[key] = (was, hit.text)
                if was == "machine":
                    stats.machine += 1
                else:
                    stats.human += 1
                used.add(ident)
            elif has_text and was == "machine":
                # Already machine-translated on an earlier run: keep it, do not
                # spend quota again, but do not call it human either.
                plan[key] = ("machine", hit.text)
                stats.machine += 1
                used.add(ident)
            elif has_text and was != "english_fallback":
                plan[key] = ("human", hit.text)
                stats.human += 1
                used.add(ident)
            else:
                plan[key] = ("gap", english)
                stats.gap += 1

    stats.discarded = len(set(legacy_index) - used) if legacy_index else 0
    return plan, stats
