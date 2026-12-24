"""The writing habits of the people who translated a language (feature 549).

DeepL writes correct texts in another style than the human ones around them:
two labels of one dialog then differ in the colon, two messages in the quotes.
Counted in the human texts of 2026-12 (5,209 Russian, 5,091 Chinese):

* Russian: ``\u0435`` for ``\u0451`` (0 against 4), straight quotes (403 against 5);
* Chinese: a half-width colon and brackets (765 / 1,783 against 2 / 3), straight
  quotes (289 against 4), ``\u4f60`` for "you" (286 against 8); commas, full stops,
  question and exclamation marks stay full-width, an access key is a capital;
* Ukrainian (no human texts to follow): one apostrophe, ``'`` as on its keyboard,
  between two letters.

Applied to every translated row of a merge, so a pin may be written either way.
"""

from __future__ import annotations

import re

_CHINESE = [
    (re.compile("\uff1a(?=$|\\s|\\\\[nrt])"), ":"),
    (re.compile("\uff1a"), ": "),
    (re.compile("[\u201c\u201d]"), '"'),
    (re.compile("\uff08"), "("),
    (re.compile("\uff09"), ")"),
    (re.compile("\u60a8"), "\u4f60"),
    # The access key added in brackets is a capital letter.
    (re.compile(r"\(&([a-z])\)"), lambda m: "(&" + m[1].upper() + ")"),
]
_RUSSIAN = [
    (re.compile("\u0451"), "\u0435"),
    (re.compile("\u0401"), "\u0415"),
    (re.compile("[\u00ab\u00bb]"), '"'),
]
_UKRAINIAN = [(re.compile("(?<=[\u0400-\u04ff])[\u2019\u02bc](?=&?[\u0400-\u04ff])"), "'")]
_RULES = {"chinesesimplified": _CHINESE, "russian": _RUSSIAN, "ukrainian": _UKRAINIAN}


def house_style(language: str, text: str) -> str:
    """``text`` as the human translators of ``language`` write it."""
    for pattern, new in _RULES.get(language, ()):
        text = pattern.sub(new, text)
    return text
