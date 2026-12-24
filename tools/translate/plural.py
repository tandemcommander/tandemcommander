# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""The forms of a plural text, as ``ExpandPluralString`` of the program makes them.

``{!}%d {files|0|file|1|files}``: in one pair of braces stand texts and limits in turn, the text whose limit is
not smaller than the number is taken, the last one has no limit. ``{2:...}`` names the number it depends on.
In Russian and Ukrainian the last digits decide (``src/common/salplural.h``).

A form is often only the end of a word (``Verzeichnis{se|0||1|se}``), so a wrong one is seen only in the finished
sentence: 60 texts said "5 director oare" or "2 octetss" for years (feature 549). ``expand`` shows the
sentence, ``words`` the words the forms make; ``tools/test_translate_fit.py`` compares them with
``plural_words.tsv``, the list a person has read.
"""

from __future__ import annotations

import re
from pathlib import Path

SIGNATURE = "{!}"
#: The numbers that reach every form of the eleven languages.
NUMBERS = (0, 1, 2, 5, 21, 22, 25)
_ESCAPED = re.compile(r"\\\\([|\\:{}])|\\([|:{}])")
_GROUP = re.compile(r"\{(?:(\d+):)?((?:[^{}\\]|\\.)*)\}")
_MARK = "\x01"


_READ = Path(__file__).with_name("plural_words.tsv")


class PluralError(ValueError):
    """The text is not written as the program reads it."""


def _value(number: int, language: str) -> int:
    if language not in ("russian", "ukrainian") or number <= 20:
        return number
    last2 = number % 100
    return 5 if last2 % 10 == 0 or 11 <= last2 <= 14 else last2 % 10


def _choose(body: str, number: int, language: str) -> str:
    if not body:
        return ""  # {} only takes its number
    parts = body.split("|")
    if len(parts) % 2 == 0 or len(parts) < 3:
        raise PluralError(f"forms and limits do not alternate: {{{body}}}")
    limits = parts[1::2]
    if not all(limit.isdigit() for limit in limits) or [int(x) for x in limits] != sorted({int(x) for x in limits}):
        raise PluralError(f"the limits are not rising numbers: {{{body}}}")
    for form, limit in zip(parts[::2], limits):
        if _value(number, language) <= int(limit):
            return form
    return parts[-1]


def expand(text: str, number: int, language: str = "", mark: str = "") -> str:
    """The sentence for ``number`` (every number of the text the same); ``mark`` is put around each form."""
    if not text.startswith(SIGNATURE):
        raise PluralError("the signature {!} is missing")
    rest = text[len(SIGNATURE):]
    out = _GROUP.sub(lambda m: mark + _choose(m[2], number, language) + mark, rest)
    left = _ESCAPED.sub("", out)
    if "{" in left or "}" in left or "|" in left:
        raise PluralError(f"a brace or a bar outside a form: {out.replace(_MARK, '')}")
    return out


def groups(text: str) -> list[str]:
    """The number each pair of braces depends on: ``1``, ``2`` ... (in order when none is named)."""
    found, n = [], 0
    for m in _GROUP.finditer(text[len(SIGNATURE):]):
        if m[1] is None:
            n += 1
        found.append(m[1] or str(n))
    return found


def words(text: str, language: str = "") -> set[str]:
    """The words (without marks, small letters) the forms make for every number."""
    made = set()
    for number in NUMBERS:
        marked = expand(text, number, language, _MARK).replace("&", "")
        inside, plain, touched = False, [], []
        for ch in marked:
            if ch == _MARK:
                touched += [len(plain) - 1, len(plain)]
                inside = not inside
                continue
            if inside:
                touched.append(len(plain))
            plain.append(ch)
        sentence = "".join(plain)
        for m in re.finditer(r"[^\W\d_]+(?:['\u2019][^\W\d_]+)*", re.sub(r"%[a-z]|\\[nrt]", "  ", sentence)):
            if any(m.start() <= t < m.end() for t in touched):
                made.add(m[0].lower())
    return made


def problem(english: str, translated: str) -> str | None:
    """What is wrong with a translated plural text, or None: a form the program cannot read, a number it does not get."""
    try:
        for number in NUMBERS:
            expand(translated, number)
    except PluralError as error:
        return str(error)
    known = max((int(n) for n in groups(english)), default=0)
    used = [int(n) for n in groups(translated)]
    if any(not 1 <= n <= known for n in used):
        return f"a form depends on number {max(used)}, the program gives {known}"
    return None


def read_words() -> dict[str, set[str]]:
    """``plural_words.tsv``: language -> the words a person has read in the finished sentences."""
    lines = _READ.read_text(encoding="utf-8").splitlines()
    return {row[0]: set(row[1].split()) for row in (x.split("\t") for x in lines if x and not x.startswith("#"))}
