"""Feature 548: take the Help button out of the dialog templates and place the rest of its row.

    python specs/548-remove-help-buttons/probe/rmhelp548.py [--write] [file.rc ...]

One rule for every template (research.md section 2):
  centred  all gaps of the row are the same and its left and right margins differ by at most 6 units:
           the row is centred again, the gaps stay;
  right    otherwise: the buttons joined to Help (gap up to 15 units) move right by the place it left,
           a group set apart at the left stays;
  column   Help is not in a row: nothing moves, except the group Help closed at the bottom edge,
           which moves down.
A WS_GROUP of the removed button goes to the control after it when that one has none.
Without --write only prints what would change.  Running it on a changed file changes nothing.
"""
import glob
import re
import sys

JOINED = 15
BUTTON = re.compile(r'^(\s*(?:DEFPUSHBUTTON|PUSHBUTTON)\s+"(?:[^"]|"")*",\s*(\w+),\s*)(-?\d+)(,\s*)(-?\d+)(,\s*)(\d+)(,\s*)(\d+)(.*)$')
DIALOG = re.compile(r'^(\w+)\s+DIALOG(?:EX)?\s+(-?\d+),\s*(-?\d+),\s*(\d+),\s*(\d+)')


class Button:
    def __init__(self, index, match):
        self.index, self.match = index, match
        self.id = match.group(2)
        self.x, self.y, self.cx, self.cy = (int(match.group(i)) for i in (3, 5, 7, 9))
        self.nx, self.ny = self.x, self.y

    def line(self):
        m = self.match
        return f"{m.group(1)}{self.nx}{m.group(4)}{self.ny}{m.group(6)}{m.group(7)}{m.group(8)}{m.group(9)}{m.group(10)}"


def dialog(name, width, height, lines, first, last, log):
    """Changes lines[first:last] in place; returns the index to delete or None."""
    buttons = []
    for i in range(first, last):
        m = BUTTON.match(lines[i])
        if m:
            buttons.append(Button(i, m))
    helps = [b for b in buttons if b.id == "IDHELP"]
    if not helps:
        return None
    help_ = helps[0]
    row = sorted((b for b in buttons if b.y == help_.y), key=lambda b: b.x)
    rest = [b for b in row if b is not help_]
    if rest:
        assert row[-1] is help_, name
        gaps = [b.x - a.x - a.cx for a, b in zip(row, row[1:])]
        left, right = row[0].x, width - help_.x - help_.cx
        if max(gaps) - min(gaps) <= 2 and abs(left - right) <= 6:
            kind = "centred"
            total = rest[-1].x + rest[-1].cx - rest[0].x
            delta = (width - total) // 2 - rest[0].x
            moved = rest
        else:
            kind = "right"
            delta = help_.x + help_.cx - rest[-1].x - rest[-1].cx
            moved = [rest[-1]]
            for b in reversed(rest[:-1]):
                if moved[-1].x - b.x - b.cx > JOINED:
                    break
                moved.append(b)
        for b in moved:
            b.nx = b.x + delta
    else:
        column = sorted((b for b in buttons if b.x == help_.x), key=lambda b: b.y)
        kind = "column"
        moved = []
        if column[-1] is help_ and len(column) > 1 and height - help_.y - help_.cy <= JOINED:
            above = column[-2]
            delta = help_.y - above.y
            step = delta
            moved = [above]
            for b in reversed(column[:-2]):
                if moved[-1].y - b.y > step:
                    break
                moved.append(b)
            if delta <= help_.cy + JOINED:
                for b in moved:
                    b.ny = b.y + delta
            else:
                moved = []
    for b in moved:
        lines[b.index] = b.line()
    if "WS_GROUP" in help_.match.group(10) and help_.index + 1 < last:
        after = help_.index + 1
        if "WS_GROUP" not in lines[after] and lines[after].strip() != "END":
            m = BUTTON.match(lines[after])
            assert m, name + ": the control after Help is not a button"
            lines[after] += " | WS_GROUP" if m.group(10).strip() else ",WS_GROUP"
    log.append(f"{name:28} {width}x{height} {kind:8} " +
               " ".join(f"{b.id} {b.x},{b.y}->{b.nx},{b.ny}" for b in sorted(moved, key=lambda b: (b.y, b.x))))
    return help_.index


def process(path, write):
    raw = open(path, "rb").read()
    text = raw.decode("utf-8-sig")
    bom = raw.startswith(b"\xef\xbb\xbf")
    eol = "\r\n" if b"\r\n" in raw else "\n"
    lines = text.split(eol)
    log, delete = [], []
    i = 0
    while i < len(lines):
        m = DIALOG.match(lines[i])
        if m:
            first = next(k for k in range(i, len(lines)) if lines[k].strip() == "BEGIN") + 1
            last = next(k for k in range(first, len(lines)) if lines[k].strip() == "END")
            gone = dialog(m.group(1), int(m.group(4)), int(m.group(5)), lines, first, last, log)
            if gone is not None:
                delete.append(gone)
            i = last
        i += 1
    for k in reversed(delete):
        del lines[k]
    if log:
        print(f"== {path}: {len(log)}")
        print("\n".join(log))
        if write:
            open(path, "wb").write((b"\xef\xbb\xbf" if bom else b"") + eol.join(lines).encode("utf-8"))
    return len(log)


def main():
    args = [a for a in sys.argv[1:] if a != "--write"]
    files = args or sorted(glob.glob("src/lang/lang.rc") + glob.glob("src/plugins/*/lang/lang.rc"))
    print("dialogs:", sum(process(f, "--write" in sys.argv) for f in files))


main()
