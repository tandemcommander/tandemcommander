import subprocess, sys, os, shutil
R = sys.argv[1]; D = sys.argv[2]; VCVARS = sys.argv[3]
src = open(os.path.join(R, 'src/common/salunshrink.h'), encoding='utf-8-sig').read()
M = {
 'M1 no code-size cap': ('                if (codesize >= SAL_UNSHRINK_MAX_BITS)\n                    return SAL_UNSHRINK_BAD_CODESIZE;\n', ''),
 'M2 no stack bound': ('            if (n < 0)\n                return SAL_UNSHRINK_BAD_CHAIN;\n', ''),
 'M3 no free-node check': ('            if (parent[cur] == FREE)\n                return SAL_UNSHRINK_BAD_FREE_NODE;\n', ''),
 'M4 no full-dictionary bound': ('        while (freecode < (unsigned)HSIZE && parent[freecode] != FREE)', '        while (parent[freecode] != FREE)'),
 'M5 6.0 clear range': ('    inline void PartialClear(unsigned short* parent)\n    {\n        for (unsigned code = BOGUSCODE + 1; code < (unsigned)SAL_UNSHRINK_HSIZE; ++code)\n        {\n            unsigned cparent', '    inline void PartialClear(unsigned short* parent)\n    {\n        for (unsigned code = BOGUSCODE + 1; code < (unsigned)SAL_UNSHRINK_HSIZE / 2; ++code)\n        {\n            unsigned cparent'),
 'M6 escape at end not ending': ('            if (done)\n                break; // an escape at the end', '            if (false)\n                break; // an escape at the end'),
 'M7 unknown escape refused': ('            continue; // any other value is ignored (5.20, 6.0)', '            else return SAL_UNSHRINK_BAD_CODE;\n            continue;'),
 'M8 KwKwK last byte wrong': ('            stack[HSIZE - 1] = stack[first];', '            stack[HSIZE - 1] = stack[first + 1 < HSIZE ? first + 1 : first];'),
 'M9 first code high byte': ('writeByte((unsigned char)(oldcode & 0xFF))', 'writeByte((unsigned char)(oldcode & 0x7F))'),
 'M10 no KwKwK-of-escape check': ('        if (first > HSIZE - 1 || (kwkwk && first > HSIZE - 2))\n            return SAL_UNSHRINK_BAD_FREE_NODE;', '        if (first > HSIZE - 1)\n            return SAL_UNSHRINK_BAD_FREE_NODE;'),
}
for name, (a, b) in M.items():
    assert src.count(a) == 1, name
    md = os.path.join(D, 'mut'); os.makedirs(md, exist_ok=True)
    open(os.path.join(md, 'salunshrink.h'), 'w', encoding='utf-8-sig').write(src.replace(a, b))
    cmd = f'"{VCVARS}" >nul 2>&1 && cd /d "{D}" && cl /nologo /EHsc /O2 /MD /std:c++latest /I"{md}" /I"{R}\\src\\saltests" drv.cpp /Fe:mut.exe >nul'
    subprocess.run(cmd, shell=True)
    try:
        p = subprocess.run([os.path.join(D, 'mut.exe')], capture_output=True, text=True, timeout=120)
        tail = [l for l in p.stdout.splitlines() if l.startswith('checks')]
        fails = [l for l in p.stdout.splitlines() if l.startswith('FAIL')]
        verdict = 'CAUGHT' if p.returncode != 0 else 'SURVIVED'
        print(f'{name}: {verdict} (exit {p.returncode}; {tail[0] if tail else "no summary (crash)"}; first: {fails[0][-70:] if fails else "-"})')
    except subprocess.TimeoutExpired:
        print(f'{name}: CAUGHT (hang, killed after 120 s)')
