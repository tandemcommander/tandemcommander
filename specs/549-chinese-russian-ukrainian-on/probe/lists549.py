"""Feature 549: the texts of the closed lists (CBS_DROPDOWNLIST) against the width of their control, in every language.

    python lists549.py [<language> ...]

A list gets its texts while the program runs, so layout549.py cannot see them. The texts of each list are named here (an
expression over the names of the texts); the geometry is that of the .slt files, measured in the dialog fonts of fit.py.
"""
import os, re, sys
sys.path.insert(0, os.path.dirname(__file__))
from texts549 import rows, ROOT, TRANSLATIONS_DIR
from translate import fit
from translate.config import load_enabled_modules, load_languages
from translate.slt import load
from pathlib import Path
sys.stdout.reconfigure(encoding='utf-8')
LISTS = [('salamand', 'IDC_C_SCHEME', 'IDS_COLORSCHEME_'), ('salamand', 'IDC_C_ITEM', 'IDS_COLORITEM_'),
         ('salamand', 'IDC_CMDSHELL_PRESET', 'IDS_CMDSHELL_PRESET_'),
         ('salamand', 'IDC_UPDATELEVEL', 'IDS_UPDATE_LEVEL_'),
         ('ftp', 'IDC_KEEPALIVESEND', r'IDS_KEEPALIVECMD(NOOP|PWD|NLST|LIST)$'), ('ftp', 'IDC_TRANSFERMODE', 'IDS_TRANSFMODE'),
         ('ftp', 'IDC_COL_ALIGNMENT', 'IDS_SRVTYPECOL_ALIGN'), ('ftp', 'IDC_PROXYSERVER', 'IDS_PROXYSERVER_(DEFAULT|NOTUSED|NONE)'),
         ('ftp', 'IDC_PRXSRV_TYPE', r'IDS_PROXYSERVER_(SOCKS|HTTP|SITE|OPEN|TRANSPAR|USER\d)'),
         ('salamand', 'IDC_NAMEMANGLE', 'IDS_NAMEMANGLE_'), ('salamand', 'IDC_SIZEFORMAT', 'IDS_SIZEMODE_'),
         ('salamand', 'IDC_TITLEBAR_MODE', 'IDS_TITLEBAR_'), ('salamand', 'IDC_VIEW_TYPE', 'IDS_VIEWER_(EX|IN)TERNAL'),
         ('salamand', 'IDC_CM_SPEEDLIMITUNITS', r'IDS_SPEED_\w+_per_s'), ('salamand', 'IDC_SETSPLIMUNITS', r'IDS_SPEED_\w+_per_s'),
         ('salamand', 'IDC_FFA_SIZEMIN_UNITS', 'IDS_FFA_BYTES|IDS_SIZE_[KMGTPE]B'),
         ('salamand', 'IDC_FFA_SIZEMAX_UNITS', 'IDS_FFA_BYTES|IDS_SIZE_[KMGTPE]B'),
         ('salamand', 'IDC_FFA_TIMEDURING_UNITS', 'IDS_FFA_(SECONDS|MINUTES|HOURS|DAYS|WEEKS|MONTHS|YEARS)'),
         ('salamand', 'IDC_P1_TYPE', 'IDS_PUT_'), ('salamand', 'IDC_P2_TYPE', 'IDS_PUT_'), ('salamand', 'IDC_P4_VIEW', 'IDS_PUT_'),
         ('salamand', 'IDC_P4_EDIT', 'IDS_PUT_'), ('salamand', 'IDC_UPDN_LEVEL', 'IDS_UPDATE_LEVEL_'),
         ('filecomp', 'IDC_ITEMS', 'IDS_(COMMON|LEFT|RIGHT)COLORS'), ('ftp', 'IDC_COL_TYPE', 'IDS_STC_TYPE_'),
         ('pictview', 'IDC_SAVE_BIT_DEPTH', 'IDS_CLRS_'), ('pictview', 'IDC_SAVE_ROTATION', 'IDS_ROT_'),
         ('pictview', 'IDC_SAVE_FLIP', 'IDS_FLIP_'), ('renamer', 'IDC_NAMECASE', 'IDS_CASE_'), ('renamer', 'IDC_EXTCASE', 'IDS_CASE_'),
         ('renamer', 'IDC_CASE', 'IDS_CASE_'), ('renamer', 'IDC_START', 'IDS_(LEFT|RIGHT)$'), ('renamer', 'IDC_END', 'IDS_(LEFT|RIGHT)$'),
         ('renamer', 'IDC_BASE', 'IDS_(DECIMAL|HEX_LOWER|HEX_UPPER)$'), ('renamer', 'IDC_FILL', 'IDS_FILL_'),
         ('renamer', 'IDC_CUTFROM', 'IDS_VAR_(ORIGINALNAME|DRIVE|PATH|RELATIVEPATH|NAME|NAMEPART|EXTPART)$'),
         ('zip', 'IDC_UNITS', 'IDS_SIZE_[KM]B'), ('zip', 'IDC_MBOXBUTTONS', r'IDS_MB(OK|YESNO|AGREE)'),
         ('zip', 'IDC_MBOXICON', r'IDS_MB(NOICON|EXCL|INFO|QUEST)|IDS_LONGMESSAGE'),
         ('7zip', 'IDC_CFG_COMPRESS_LEVEL', r'IDS_(STORE|FASTEST|FAST|NORMAL|MAXIMUM|ULTRA)$'), ('pictview', 'IDC_PRINT_LEFT_UNITS', 'IDS_UNIT_'),
         ('pictview', 'IDC_PRINT_WIDTH_UNITS', 'IDS_UNIT_')]
src = (Path(ROOT) / 'src/plugins/ftp/dialogs7.cpp').read_text(encoding='utf-8-sig')
arrays = {m[1]: re.findall(r'IDS_\w+', m[2]) for m in re.finditer(r'int (\w+)\[\] = \{([^}]*)\}', src)}
for m in re.finditer(r'HandleOperationsCombo\(&[\w.]+, ti, (IDC_\w+),\s*(\w+)\)', src):
    LISTS.append(('ftp', m[1], '(' + '|'.join(arrays[m[2]]) + ')$'))


def forms(text):
    """Every form of a text with plurals ('{!}day{s|0||1|s}'), else the text itself."""
    if not text.startswith('{!}'):
        return [text]
    out = ['']
    for part in re.split(r'(\{[^}]*\})', text[3:]):
        words = part[1:-1].split('|')[::2] if part.startswith('{') else [part]
        out = [a + b for a in out for b in words]
    return out


def main():
    langs = sys.argv[1:] or [l.folder for l in load_languages()]
    kinds = {}
    for m in load_enabled_modules():
        if m.name in {x[0] for x in LISTS}:
            d = Path(ROOT) / ('src/lang' if m.name == 'salamand' else f'src/plugins/{m.name}/lang')
            kinds[m.name] = fit.load_kinds(d)
    n = checked = 0
    for l in langs:
        texts = {}
        for r in rows(l, only=set(kinds)):
            if r[1] == 'STRINGTABLE' and r[3]:
                texts.setdefault(r[0], {})[r[3]] = r[5]
        for mod, control, names in sorted(set(LISTS)):
            seen = checked
            shown = [t for s, t in texts[mod].items() if re.match(names, s)]
            if not shown:
                print('NO SUCH TEXTS', mod, control)
            for s in load(TRANSLATIONS_DIR / l / f'{mod}.slt').sections:
                if s.kind != 'DIALOG' or s.number not in kinds[mod]:
                    continue
                for row, kind in zip(s.rows[1:], kinds[mod][s.number]):
                    if kind.closed != control:
                        continue
                    checked += 1
                    room = row.numbers[3] - 15  # the arrow and the edges
                    for t in shown:
                        need = max(fit.need_width(f, 'text', fit.FACES.get(l, fit.SHELL_FACES)) for f in forms(t))
                        if need > room:
                            n += 1
                            print('LIST', l, mod, s.number, control, need, '>', room, '|', next(k for k, v in texts[mod].items() if v == t), '|', t)
            if seen == checked:
                print('NO SUCH CONTROL', mod, control)
    print('TOTAL:', n, 'texts too wide,', checked, 'lists')


main()
