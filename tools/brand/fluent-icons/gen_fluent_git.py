# The Git Client's window icons (feature 449) - built on Microsoft Fluent UI System Icons (MIT), with the palettes,
# roles and duotone rule of the "Fluent 2" set (gen_fluent.py, feature 416): a duotone role draws the *_filled glyph
# underneath as a tint and the *_regular outline on top; outline-only glyphs get a thin halo.
# Writes src/plugins/gitclient/res/icons/<name>.svg (light), .../dark/<name>.svg, LICENSE-fluent.txt, and the resource
# list icons.rc2 + the ids gcicons.h. The build does not run this script and needs no network.
# Usage: python -I gen_fluent_git.py <unpacked @fluentui/svg-icons 1.1.344 folder (holds package/ and LICENSE.txt)> [<out>]
import os, re, shutil, sys

if len(sys.argv) < 2 or sys.argv[1] in ("-h", "--help"):
    print("usage: python -I gen_fluent_git.py <fluent-package-folder> [<out-folder>]\n"
          "  <fluent-package-folder>: the unpacked npm tarball of @fluentui/svg-icons 1.1.344 (package/icons/...)\n"
          "                           and the licence text as LICENSE.txt beside package/ (README.md)\n"
          "  <out-folder>: default src/plugins/gitclient/res/icons of this repository")
    sys.exit(0)
PKG = sys.argv[1]
SRC = os.path.join(PKG, "package", "icons")
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..")
OUT = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "src", "plugins", "gitclient", "res", "icons")

PAL = {
    "light": dict(ink="#242424", blue="#0F6CBD", red="#C50F1F", green="#107C10", gold="#8A6300",
                  folderFill="#FFCF5C", folderStroke="#A86F00", paper="#FFFFFF", archFill="#E3D5FA", archStroke="#7A3FC8",
                  blueFill="#CFE4FA", greenFill="#D3F1D0", redFill="#FDE7E9", goldFill="#FFF4CE"),
    "dark": dict(ink="#E8E8E8", blue="#62ABF5", red="#FF7A7A", green="#6CCB5F", gold="#D6AE2E",
                 folderFill="#E5B443", folderStroke="#FFD97A", paper="#454545", archFill="#4D3F6E", archStroke="#C3A3FF",
                 blueFill="#264A70", greenFill="#28452A", redFill="#4A1F22", goldFill="#3D3514"),
}
ROLES = {  # role -> (underlay tint token or None, outline token)
    "ink": (None, "ink"), "blue": (None, "blue"), "red": (None, "red"), "green": (None, "green"), "gold": (None, "gold"),
    "folder": ("folderFill", "folderStroke"), "doc": ("paper", "ink"), "arch": ("archFill", "archStroke"),
    "blueduo": ("blueFill", "blue"), "greenduo": ("greenFill", "green"), "redduo": ("redFill", "red"), "goldduo": ("goldFill", "gold"),
}
# name -> (fluent icon, role, source size); every name is written at the size the window uses it:
# T* = toolbar (24 px), the rest 16 px
MAP = {
    # toolbar, research 04 Rec5 / contracts/ui-layout.md
    "TCommit": ("add_circle", "greenduo", 24), "TPull": ("cloud_arrow_down", "blueduo", 24),
    "TPush": ("cloud_arrow_up", "blueduo", 24), "TFetch": ("arrow_sync", "blue", 24),
    "TBranch": ("branch", "blue", 24), "TMerge": ("merge", "blue", 24), "TStash": ("archive", "arch", 24),
    "TDiscard": ("arrow_undo", "red", 24), "TTag": ("tag", "goldduo", 24), "TRefresh": ("arrow_clockwise", "blue", 24),
    "TTerminal": ("window_console", "ink", 20), "TShowInPanel": ("panel_left", "blueduo", 24),
    "TSettings": ("settings", "ink", 24), "TMore": ("more_horizontal", "ink", 24),
    # sidebar
    "FileStatus": ("document_bullet_list", "doc", 16), "History": ("history", "blue", 16),
    "Branch": ("branch", "blue", 16), "Tag": ("tag", "goldduo", 16), "Remote": ("cloud", "blueduo", 16),
    "Stash": ("archive", "arch", 16), "Folder": ("folder", "folder", 16), "Repo": ("branch_fork", "blueduo", 16),
    # misc
    "Search": ("search", "ink", 16), "Close": ("dismiss", "ink", 16), "Add": ("add", "ink", 16),
    "Warning": ("warning", "goldduo", 16), "Error": ("error_circle", "redduo", 16), "Info": ("info", "blueduo", 16),
    "Copy": ("copy", "ink", 16), "Link": ("link", "blue", 16), "Explorer": ("open", "blue", 16),
    "Ignore": ("eye_off", "ink", 16), "Lock": ("lock_closed", "ink", 16), "Stage": ("add_circle", "greenduo", 16),
    "Unstage": ("subtract_circle", "ink", 16), "Discard": ("arrow_undo", "red", 16), "Diff": ("document_bullet_list", "doc", 16),
    "Pull": ("cloud_arrow_down", "blueduo", 16), "Push": ("cloud_arrow_up", "blueduo", 16),
    "Commit": ("add_circle", "greenduo", 16), "Settings": ("settings", "ink", 16), "Terminal": ("window_console", "ink", 20),
    "ShowInPanel": ("panel_left", "blueduo", 16), "Merge": ("merge", "blue", 16), "Checkout": ("arrow_swap", "blue", 16),
    "Refresh": ("arrow_clockwise", "blue", 16), "Fetch": ("arrow_sync", "blue", 16),
    # the progress window (feature 451): a finished step, a succeeded operation
    "Success": ("checkmark_circle", "greenduo", 16),
}
NO_PAPER = {"arrow_sync", "arrow_undo", "arrow_clockwise", "add", "dismiss", "more_horizontal", "branch", "merge", "history",
            "link", "search", "arrow_swap"}
HALO = {"light": "#FFFFFF", "dark": "#1E1E1E"}


def paths_of(fn):
    with open(os.path.join(SRC, fn), encoding="utf-8") as f:
        t = f.read()
    m = re.search(r"<svg[^>]*>(.*)</svg>", t, re.S)
    body = m.group(1)
    assert not re.search(r"<(linearGradient|radialGradient|mask|clipPath|filter|use|image|text)\b", body), fn
    return re.sub(r'\sfill="[^"]*"', "", body)


def build(name, spec, theme):
    icon, role, size = spec
    out = 24 if name.startswith("T") else 16
    tint, stroke = ROLES[role]
    P = PAL[theme]
    if tint is None and role in ("ink", "blue", "red") and icon not in NO_PAPER and os.path.exists(os.path.join(SRC, f"{icon}_{size}_filled.svg")):
        tint = "paper"
    reg = paths_of(f"{icon}_{size}_regular.svg")
    inner = ""
    if tint:
        inner += f'<g fill="{P[tint]}">{paths_of(f"{icon}_{size}_filled.svg")}</g>'
    else:
        inner += f'<g fill="{HALO[theme]}" stroke="{HALO[theme]}" stroke-width="1.5" stroke-linejoin="round">{reg}</g>'
    inner += f'<g fill="{P[stroke]}">{reg}</g>'
    if size != out:
        inner = f'<g transform="scale({out / size:.4f})">{inner}</g>'
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{out}" height="{out}" viewBox="0 0 {out} {out}">{inner}</svg>'


os.makedirs(os.path.join(OUT, "dark"), exist_ok=True)
rc = ["// Generated by tools/brand/fluent-icons/gen_fluent_git.py (feature 449) - do not edit.", ""]
ids = ["// Generated by tools/brand/fluent-icons/gen_fluent_git.py (feature 449) - do not edit.", "#pragma once", "",
       "// light icon = IDR_GCI_<name>, its dark variant = the id + GCI_DARK_OFFSET", "#define GCI_DARK_OFFSET 500", ""]
for i, (name, spec) in enumerate(MAP.items()):
    for theme in ("light", "dark"):
        s = build(name, spec, theme)
        with open(os.path.join(OUT, *([] if theme == "light" else ["dark"]), name + ".svg"), "w", encoding="utf-8", newline="") as f:
            f.write(s)
    rid = 3000 + i
    ids.append(f"#define IDR_GCI_{name.upper()} {rid}")
    rc.append(f'{rid} RCDATA "res\\\\icons\\\\{name}.svg"')
    rc.append(f'{rid + 500} RCDATA "res\\\\icons\\\\dark\\\\{name}.svg"')
ids.append(f"#define GCI_COUNT {len(MAP)}")
with open(os.path.join(OUT, "icons.rc2"), "w", encoding="utf-8", newline="\r\n") as f:
    f.write("\n".join(rc) + "\n")
with open(os.path.join(OUT, "..", "..", "gcicons.h"), "w", encoding="utf-8-sig", newline="\r\n") as f:  # C++ sources are UTF-8-BOM
    f.write("\n".join(ids) + "\n")
shutil.copy(os.path.join(PKG, "LICENSE.txt"), os.path.join(OUT, "LICENSE-fluent.txt"))
print(len(MAP), "icons")
