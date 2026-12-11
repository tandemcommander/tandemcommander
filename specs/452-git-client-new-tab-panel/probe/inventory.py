# SPDX-FileCopyrightText: 2026 Pavel Stupka
# SPDX-License-Identifier: GPL-2.0-or-later
"""Feature 452 (US5, T025): the source inventory of the Git Client's offered items.

Run from anywhere:  python specs/452-git-client-new-tab-panel/probe/inventory.py
Writes specs/452-git-client-new-tab-panel/probe/inventory.md and exits 1 when a check fails.

Checks (static - the GUI probe probe452.ps1 drives the rows a person sees):
  1. every command id an item offers (menu bar, Recent menu, toolbar and its menu, bands, list
     headers, context menus, the start panel and its context menu, the accelerators) has a
     handler: a `case CM_X:`, a comparison `== CM_X`, an id range handled, or a forward;
  2. every shortcut shown after a tab in an item's text is an accelerator of the same command
     (or a key the focused control handles itself - listed with the reason);
  3. every key and menu path a hint text names exists (an accelerator, the main window's hot key
     of Plugins > Git Client, a menu item of that path);
  4. no string of the module mentions a help file of the Git Client or F1;
  5. the main window's Plugins > Git Client items each have a handler in ExecuteMenuItem.
"""
import io
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..', '..'))
GC = os.path.join(ROOT, 'src', 'plugins', 'gitclient')
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'inventory.md')
if len(sys.argv) == 3:  # the negative control: inventory.py <copy of src/plugins/gitclient> <output.md>
    GC, OUT = sys.argv[1], sys.argv[2]


def read(p):
    return io.open(p, encoding='utf-8-sig').read()


SRC = {f: read(os.path.join(GC, f)) for f in sorted(os.listdir(GC)) if f.endswith(('.cpp', '.h'))}
RC = read(os.path.join(GC, 'lang', 'lang.rc2'))

# --- command ids (enum CGcCmd)
ids = {}
val = None
enum = re.search(r'enum CGcCmd\s*\{(.*?)\};', SRC['gccmds.h'], re.S).group(1)
for line in enum.split('\n'):
    line = line.split('//')[0].strip().rstrip(',')
    if not line:
        continue
    m = re.match(r'(CM_\w+)\s*(?:=\s*(.+))?$', line)
    if not m:
        continue
    name, expr = m.group(1), m.group(2)
    if expr:
        expr = expr.strip()
        if re.match(r'^\d+$', expr):
            val = int(expr)
        else:
            mm = re.match(r'^(CM_\w+)\s*\+\s*(\d+)$', expr)
            val = ids[mm.group(1)] + int(mm.group(2)) if mm else ids[expr]
    else:
        val += 1
    ids[name] = val

# --- strings
strings = {}
for m in re.finditer(r'^\s*(IDS_\w+),\s*"((?:[^"\\]|\\.|"")*)"', RC, re.M):
    strings[m.group(1)] = m.group(2)

# --- producers: where an item offers a command
producers = {}  # CM -> [(where, kind, string id)]


def add(cm, where, kind, sid=None):
    producers.setdefault(cm, []).append((where, kind, sid))


def lineof(text, pos):
    return text.count('\n', 0, pos) + 1


for f, t in SRC.items():
    for m in re.finditer(r'\bitem\(\s*\w+,\s*(CM_\w+),\s*(IDS_\w+)\)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'menu bar', m.group(2))
    for m in re.finditer(r'GcMenuAdd\(\s*\w+,\s*(CM_\w+)(?:\s*\+\s*\w+)?,\s*(?:GcStr|GcFormatStr)\((IDS_\w+)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'context / popup menu', m.group(2))
    for m in re.finditer(r'GcMenuAdd\(\s*\w+,\s*(CM_\w+)\s*\+\s*\w+,\s*(?!GcStr|GcFormatStr)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'id range menu (Recent / remotes / ...)')
    for m in re.finditer(r'\{(CM_\w+),\s*IDR_\w+,\s*(IDS_\w+)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'toolbar button', m.group(2))
    for m in re.finditer(r'\.Id\s*=\s*(CM_\w+)\b(?!\s*\+)', t):
        # (CM_B_FIRST + 900 / 901: label placeholders of the filter edits, not commands)
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'band / bar control')
    for m in re.finditer(r'\bheader\([^,]+,\s*(CM_\w+),\s*(IDS_\w+),\s*(CM_\w+),\s*(IDS_\w+)\)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'list header button', m.group(2))
        add(m.group(3), '%s:%d' % (f, lineof(t, m.start())), 'list header button', m.group(4))
    for m in re.finditer(r'Items\.push_back\(\{(CM_\w+)(?:\s*\+\s*\w+)?,\s*IDR_\w+,\s*(?:GcStr\((IDS_\w+)\))?', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'start panel item', m.group(2))
    for m in re.finditer(r'Item it = \{(CM_\w+)\s*\+', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'start panel recent item (range)')
    for m in re.finditer(r'\{\{?(CM_\w+),\s*(IDS_\w+)\}', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'message banner button', m.group(2))
    for m in re.finditer(r'MoreId\s*=\s*(CM_\w+)', t):
        add(m.group(1), '%s:%d' % (f, lineof(t, m.start())), 'toolbar overflow button')

accels = []  # (mods frozenset, key, CM, line)
acc = re.search(r'static ACCEL GcAccels\[\] = \{(.*?)\n\};', SRC['gcframe.cpp'], re.S)
acc_line0 = lineof(SRC['gcframe.cpp'], acc.start())
for i, line in enumerate(acc.group(1).split('\n')):
    m = re.match(r'\s*\{([^,]+),\s*([^,]+),\s*(CM_\w+)\}', line)
    if not m:
        continue
    mods = frozenset(x.strip() for x in m.group(1).split('|') if x.strip() != 'FVIRTKEY')
    key = m.group(2).strip().strip("'")
    accels.append((mods, key, m.group(3), acc_line0 + i))
    add(m.group(3), 'gcframe.cpp:%d' % (acc_line0 + i), 'accelerator')

# --- handlers
handlers = {}
for f, t in SRC.items():
    if f == 'gccmds.h':
        continue
    # CmdEnabled only says on/off: not a handler
    body = t
    ce = re.search(r'bool CGcFrame::CmdEnabled\(int id\)\s*\{', body)
    if ce:
        end = body.find('\n}\n', ce.end())
        body = body[:ce.start()] + ' ' * (end - ce.start()) + body[end:]
    for m in re.finditer(r'case\s+(CM_\w+)\s*:', body):
        handlers.setdefault(m.group(1), []).append('%s:%d case' % (f, lineof(body, m.start())))
    for m in re.finditer(r'(?:==|!=)\s*(CM_\w+)\b', body):
        handlers.setdefault(m.group(1), []).append('%s:%d compare' % (f, lineof(body, m.start())))
    for m in re.finditer(r'id\s*>=\s*(CM_\w+)\s*&&\s*id\s*<\s*\1', body):
        handlers.setdefault(m.group(1), []).append('%s:%d range' % (f, lineof(body, m.start())))
    for m in re.finditer(r'cmd\s*>=\s*(CM_\w+)\s*&&\s*cmd\s*<\s*\1', body):
        handlers.setdefault(m.group(1), []).append('%s:%d range' % (f, lineof(body, m.start())))
# the popup menus that hand their choice back (`if (cmd != 0) OnCommand(cmd, ...)`) reach the cases above

KEYNAMES = {'VK_F5': 'F5', 'VK_F3': 'F3', 'VK_F4': 'F4', 'VK_F6': 'F6', 'VK_RETURN': 'Enter', 'VK_DELETE': 'Del',
            'VK_OEM_COMMA': ',', 'VK_OEM_PLUS': 'Plus', 'VK_ADD': 'Plus', 'VK_OEM_MINUS': 'Minus', 'VK_SUBTRACT': 'Minus',
            'VK_TAB': 'Tab', 'VK_ESCAPE': 'Esc', 'VK_DOWN': 'Down', 'VK_UP': 'Up', 'VK_LEFT': 'Left', 'VK_RIGHT': 'Right',
            'VK_PRIOR': 'PgUp', 'VK_NEXT': 'PgDn'}  # PgUp/PgDn: 462
MODNAMES = {'Ctrl': 'FCONTROL', 'Shift': 'FSHIFT', 'Alt': 'FALT'}


def parse_shortcut(s):
    parts = s.split('+')
    # "Ctrl+Shift+," / "Ctrl+Shift+Plus"
    mods, key = set(), parts[-1]
    for p in parts[:-1]:
        mods.add(MODNAMES[p])
    return frozenset(mods), key


def accel_key(k):
    return KEYNAMES.get(k, k)


# keys a shown shortcut may name that the focused control or Windows handles (not the table)
SYSTEM_KEYS = {
    ('Alt+F4', 'CM_CLOSEWND'): 'Windows closes the window (WM_CLOSE); the item sends the same command',
    ('Ctrl+A', 'CM_SELECTALL'): "the lists' and edits' own key (gcviews.cpp list key handling)",
    # the 449 contract (specs/449-git-client-plugin/contracts/ui-layout.md, keys table): "Ctrl+Shift+C |
    # Commit (focus the commit box)" - the key starts the commit by focusing its message; Ctrl+Enter commits
    ('Ctrl+Shift+C', 'CM_COMMIT'): 'CM_FOCUSCOMMIT: the 449 contract (ui-layout.md keys: "Commit (focus the commit box)")',
    # Ctrl+C is CM_COPY, which copies the SHA when History has the focus (gccommands.cpp case CM_COPY)
    ('Ctrl+C', 'CM_COPYSHA'): 'CM_COPY forwards to CM_COPYSHA when History has the focus (gccommands.cpp case CM_COPY)',
}

fails = []
rows_items = []
for cm in sorted(producers, key=lambda c: ids.get(c, 0)):
    h = handlers.get(cm, [])
    ok = bool(h)
    if not ok:
        fails.append('no handler: %s' % cm)
    kinds = sorted(set(k for _, k, _ in producers[cm]))
    rows_items.append((cm, ids.get(cm, '?'), ', '.join(kinds), producers[cm][0][0], h[0] if h else '-', 'PASS' if ok else 'FAIL'))

rows_keys = []
for cm, plist in producers.items():
    for where, kind, sid in plist:
        if not sid or sid not in strings or '\\t' not in strings[sid]:
            continue
        shown = strings[sid].split('\\t', 1)[1]
        mods, key = parse_shortcut(shown)
        match = [a for a in accels if a[0] == mods and accel_key(a[1]) == key]
        res, note = 'FAIL', ''
        if any(a[2] == cm for a in match):
            res, note = 'PASS', 'accelerator gcframe.cpp:%d' % [a for a in match if a[2] == cm][0][3]
        elif (shown, cm) in SYSTEM_KEYS:
            res, note = 'PASS', SYSTEM_KEYS[(shown, cm)]
        elif match:
            note = 'the key is the accelerator of %s' % ', '.join(a[2] for a in match)
        else:
            note = 'no accelerator'
        if res == 'FAIL':
            fails.append('shortcut %s of %s (%s): %s' % (shown, cm, sid, note))
        rows_keys.append((sid, shown, cm, kind, res, note))

# 3. hints
hint_rows = []
gc = SRC['gitclient.cpp']


def check_key(hid, key):
    mods, k = parse_shortcut(key)
    a = [x for x in accels if x[0] == mods and accel_key(x[1]) == k]
    if a:
        hint_rows.append((hid, key, 'accelerator of %s (gcframe.cpp:%d)' % (a[0][2], a[0][3]), 'PASS'))
    elif key == 'Ctrl+Shift+G' and re.search(r"SALHOTKEY\('G', HOTKEYF_CONTROL \| HOTKEYF_SHIFT\), GC_MENUCMD_OPEN", gc):
        hint_rows.append((hid, key, "the main window's hot key of Plugins > Git Client > Open Git Window (gitclient.cpp)", 'PASS'))
    else:
        hint_rows.append((hid, key, 'not found', 'FAIL'))
        fails.append('hint key %s (%s)' % (key, hid))

# (459 removed IDS_L_WELCOMEHINT with the empty window: the page's hint is the only one)
for hid in ('IDS_L_NEWTAB_HINT',):
    hint = strings.get(hid, '')
    if not hint:
        hint_rows.append((hid, '-', 'string missing', 'FAIL'))
        fails.append('hint string %s missing' % hid)
    for key in re.findall(r'(Ctrl\+Shift\+\w)', hint):
        check_key(hid, key)
hint = strings.get('IDS_L_NEWTAB_HINT', '')

if 'File > Recent Repositories' in hint:
    ok = re.search(r'IDS_M_FILE', SRC['gcchrome.cpp']) and re.search(r'IDS_M_RECENT\b', SRC['gcchrome.cpp']) \
        and strings.get('IDS_M_FILE', '').replace('&', '') == 'File' and strings.get('IDS_M_RECENT', '').replace('&', '') == 'Recent Repositories'
    hint_rows.append(('IDS_L_NEWTAB_HINT', 'File > Recent Repositories', 'menu File (IDS_M_FILE) > submenu IDS_M_RECENT (gcchrome.cpp BuildMenu)', 'PASS' if ok else 'FAIL'))
    if not ok:
        fails.append('hint path File > Recent Repositories')

# 4. help strings
help_rows = []
for sid, s in sorted(strings.items()):
    if re.search(r'\bhelp\b|\bF1\b|\.chm\b', s, re.I):
        # Git's own "credential helper" is not help; the Help menu title is the menu of documentation + About
        benign = re.search(r'credential helper', s, re.I) or sid == 'IDS_M_HELP'
        help_rows.append((sid, s[:90], 'not about a help file' if benign else 'MENTIONS HELP', 'PASS' if benign else 'FAIL'))
        if not benign:
            fails.append('help string %s' % sid)
for f, t in SRC.items():
    for pat in ('SetHelpFileName', 'OpenHtmlHelp(', 'CM_HELP', 'IDS_M_HELPCONTENTS', 'IDS_L_HELPMISSING'):
        for m in re.finditer(re.escape(pat), t):
            ln = t[t.rfind('\n', 0, m.start()) + 1:t.find('\n', m.start())]
            if ln.strip().startswith('//') or 'retired' in ln or 'reserved' in ln:
                continue
            help_rows.append(('%s:%d' % (f, lineof(t, m.start())), ln.strip()[:90], 'code reference', 'FAIL'))
            fails.append('help code %s:%d' % (f, lineof(t, m.start())))
hm = re.search(r'BOOL WINAPI CPluginInterfaceForMenuExt::HelpForMenuItem\([^)]*\)\s*\{(.*?)\n\}', gc, re.S)
hf_ok = hm is not None and re.search(r'return FALSE;', hm.group(1)) and 'OpenHtmlHelp' not in hm.group(1)
help_rows.append(('gitclient.cpp HelpForMenuItem', 'returns FALSE (no help of its own)', 'Plugins > Git Client items in the help mode', 'PASS' if hf_ok else 'FAIL'))
if not hf_ok:
    fails.append('HelpForMenuItem')

# 5. Plugins > Git Client
pm_rows = []
for m in re.finditer(r'AddMenuItem\(-?\d+,\s*LoadStr\((IDS_\w+)\),\s*([^,]+),\s*(GC_MENUCMD_\w+)', gc):
    sid, hot, cmd = m.groups()
    ok = re.search(r'case\s+%s\s*:' % cmd, gc) is not None
    pm_rows.append((strings.get(sid, sid), hot.strip(), cmd, 'ExecuteMenuItem case' if ok else 'no case', 'PASS' if ok else 'FAIL'))
    if not ok:
        fails.append('plugins menu %s' % cmd)

# --- defined but never offered (information: commands sent by code, reserved ids)
unoffered = sorted((c for c in ids if c not in producers), key=lambda c: ids[c])

with io.open(OUT, 'w', encoding='utf-8', newline='\n') as o:
    w = o.write
    w('# Feature 452 - inventory of the Git Client\'s offered items\n\n')
    w('Written by `probe/inventory.py` (static, from the sources of the tree). The GUI rows of '
      '`probe452.ps1` (HELP-MENU, F1, MENU-STATE, PAGE-MENU, RECENT-CONTEXT, ...) drive the items a person sees; '
      'the results are in `result_light.txt` / `result_dark.txt`.\n\n')
    w('**Result: %s** - %d offered commands, %d shown shortcuts, %d hint references, %d help checks, %d Plugins menu items.\n\n'
      % ('PASS' if not fails else 'FAIL (%d)' % len(fails), len(rows_items), len(rows_keys), len(hint_rows), len(help_rows), len(pm_rows)))
    if fails:
        w('## Failures\n\n' + ''.join('- %s\n' % x for x in fails) + '\n')
    w('## 1. Every offered command has a handler\n\n| Command | Id | Offered by | First place | Handler | Result |\n|---|---|---|---|---|---|\n')
    for r in rows_items:
        w('| `%s` | %s | %s | %s | %s | %s |\n' % r)
    w('\n## 2. Every shown shortcut is the command\'s key\n\n| String | Shortcut | Command | Item | Result | How |\n|---|---|---|---|---|---|\n')
    for r in sorted(rows_keys):
        w('| `%s` | %s | `%s` | %s | %s | %s |\n' % r)
    w('\n## 3. Hint texts name what exists\n\n| String | Names | Exists as | Result |\n|---|---|---|---|\n')
    for r in hint_rows:
        w('| `%s` | %s | %s | %s |\n' % r)
    w('\n## 4. No help of the Git Client\n\n| Where | Text | Note | Result |\n|---|---|---|---|\n')
    for r in help_rows:
        w('| `%s` | %s | %s | %s |\n' % tuple(x.replace('|', '\\|') for x in r))
    w('\n## 5. Plugins > Git Client (main window)\n\n| Item | Hot key | Command | Handler | Result |\n|---|---|---|---|---|\n')
    for r in pm_rows:
        w('| %s | %s | `%s` | %s | %s |\n' % r)
    w('\n## Ids not offered by an item (sent by code, or reserved)\n\n')
    w(', '.join('`%s`' % c for c in unoffered) + '\n')

print('inventory: %d commands, %d shortcuts, %d hints, %d help checks, %d plugin items; %d failures' %
      (len(rows_items), len(rows_keys), len(hint_rows), len(help_rows), len(pm_rows), len(fails)))
for x in fails:
    print('FAIL', x)
sys.exit(1 if fails else 0)
