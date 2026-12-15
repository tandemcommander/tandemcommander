"""503 negative control: each mutation of the pure rules must make TestGit503 fail.
Usage: python neg.py <harness dir> <repo src/common/salgitprogress.h>"""
import os, subprocess, sys

d, orig = sys.argv[1], sys.argv[2]
src = open(orig, 'rb').read().decode('utf-8')
vcvars = r'C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat'
mutations = [
    ('none (the harness itself)', None, None),
    ('bar may go back', '        if (o > Value)\r\n            Value = o;', '        if (o >= 0)\r\n            Value = o;'),
    ('no pace', '        if (!Has || urgent || now < Since || now - Since >= minMs)', '        if (true)'),
    ('no hold', '        if (ShownAt != 0 && now >= ShownAt && now - ShownAt < SALGIT_MIN_SHOWN_MS)\r\n            return true; // held',
     '        if (false)\r\n            return true; // held'),
    ('strip at 0.4 s', '#define SALGIT_STRIP_DELAY_MS 300', '#define SALGIT_STRIP_DELAY_MS 400'),
    ('bands overlap', '    case sgphCompressing:\r\n        *lo = 5, *hi = 10;', '    case sgphCompressing:\r\n        *lo = 0, *hi = 100;'),
    ('bands from 0 % always', '                SegLo = lo;', '                SegLo = 0;'),
    ('no new pack sequence', '                restart = lo < clo;', '                restart = false;'),
]
ok = True
for name, a, b in mutations:
    text = src
    if a is not None:
        if text.count(a) != 1:
            print('MUTATION NOT APPLIED:', name)
            ok = False
            continue
        text = text.replace(a, b)
    open(os.path.join(d, 'salgitprogress.h'), 'wb').write(text.encode('utf-8'))
    cmd = 'call "%s" >nul && cd /d "%s" && cl /nologo /std:c++latest /EHsc /utf-8 main.cpp /Fe:neg.exe >build.log 2>&1 && .\\neg.exe' % (vcvars, d)
    p = subprocess.run(cmd, shell=True, capture_output=True, text=True)
    last = [l for l in p.stdout.splitlines() if l.startswith('neg:')]
    res = last[-1] if last else 'BUILD FAILED: ' + open(os.path.join(d, 'build.log'), errors='replace').read()[-400:]
    want_fail = a is not None
    failed = p.returncode != 0 and bool(last)
    verdict = 'OK' if (failed == want_fail and bool(last)) else 'WRONG'
    ok = ok and verdict == 'OK'
    print('%-28s %-40s %s' % (name, res, verdict))
open(os.path.join(d, 'salgitprogress.h'), 'wb').write(src.encode('utf-8'))
sys.exit(0 if ok else 1)
