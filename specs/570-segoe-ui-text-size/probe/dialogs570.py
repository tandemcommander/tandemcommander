"""Feature 570: builds dialogs570.cpp and runs it on the hidden desktop for every module of a built tree.

    python dialogs570.py <folder of the built program, e.g. build/tandemcommander/Debug_x64> --out <folder below %TEMP%>
           [--sizes 100,125,150,225] [--sfx <sfxbig.exe>,<sfx7zip.exe>]

One process per text size, side by side. Writes dialogs_<size>.txt into --out; exit code 0 = no finding.
"""
import argparse
import os
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[2]


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('tree')
    ap.add_argument('--out', required=True)
    ap.add_argument('--sizes', default='100,125,150,225')
    ap.add_argument('--sfx', default='')
    a = ap.parse_args()
    out = Path(a.out).resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / 'dialogs570.exe'
    vs = subprocess.run([os.path.expandvars(r'%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe'), '-latest', '-property', 'installationPath'],
                        capture_output=True, text=True).stdout.strip()
    bat = out / 'build.cmd'
    bat.write_text(f'@call "{vs}\\VC\\Auxiliary\\Build\\vcvars64.bat" >nul\n@cl /nologo /utf-8 /std:c++20 /EHsc /MTd /Od /DUNICODE /D_UNICODE /W3 '
                   f'"/Fo{out}\\\\" "/Fe{exe}" "{HERE / "dialogs570.cpp"}" user32.lib gdi32.lib comctl32.lib /link /INCREMENTAL:NO\n', encoding='mbcs')
    r = subprocess.run(['cmd', '/c', str(bat)], capture_output=True, text=True, errors='replace')
    if not exe.exists():
        print(r.stdout, r.stderr)
        return 2

    def one(size):
        log = out / f'dialogs_{size}.txt'
        mods = ' '.join(f'"{Path(p).resolve()}"' for p in [a.tree, *filter(None, a.sfx.split(','))])
        env = dict(os.environ, TC_PROBE_TEXT_SIZE=size)
        subprocess.run(['powershell', '-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', str(ROOT / 'tools/run_on_hidden_desktop.ps1'), '-Log', str(log),
                        '-WaitSeconds', '300', '-CommandLine', f'"{exe}" {mods}'], env=env, capture_output=True)
        return size, log.read_text(encoding='utf-8', errors='replace').splitlines()

    bad = 0
    with ThreadPoolExecutor(4) as pool:
        for size, lines in pool.map(one, a.sizes.split(',')):
            print(f'== text size {size} %: ' + (lines[-1] if lines else 'NO RESULT'))
            print('\n'.join(l for l in lines if l.startswith(('dialogs', '  largest'))))
            bad += not lines or lines[-1] != 'FINDINGS 0'
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
