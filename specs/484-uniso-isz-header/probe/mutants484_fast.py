"""Feature 484: saltests mutants of src/common/salisz.h, compiled fast.

Each mutant weakens one check of the header (the table of mutants484.ps1). For each, the script copies the
header (mutated) and src/saltests/isz484_tests.inc into a fresh folder under %TEMP%, compiles them with
mutants484_driver.cpp by cl.exe (x64, /std:c++latest, /W3) and runs the result: a caught mutant reports
failed checks. The unmutated header runs first and must report 0 failed. The repository is never written.

  python -I mutants484_fast.py <repo root> <vcvars64.bat> [<header to mutate>]

The third argument (default: the repository's src/common/salisz.h) lets the run use a committed copy
(git show HEAD:src/common/salisz.h) while the working tree's header is in use.
"""

import os
import shutil
import subprocess
import sys
import tempfile

MUTANTS = [
    ("sector size 0 allowed", "    if (sectSize == 0 || blockSize == 0 ||", "    if (blockSize == 0 ||"),
    ("chunk size 0 allowed", "    if (sectSize == 0 || blockSize == 0 ||", "    if (sectSize == 0 ||"),
    ("no chunk size cap", "blockSize > SAL_ISZ_MAX_BLOCK ||", ""),
    ("no divisibility", " || blockSize % sectSize != 0)", ")"),
    ("width 0 allowed", "    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    if (nBlocks",
     "    if (ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    if (nBlocks"),
    ("no width cap", "    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    if (nBlocks",
     "    if (ptrLen == 0)\n        return false;\n    if (nBlocks"),
    ("count 0 allowed", "    if (nBlocks == 0 || nBlocks > SAL_ISZ_MAX_CHUNKS)", "    if (nBlocks > SAL_ISZ_MAX_CHUNKS)"),
    ("no count cap", "    if (nBlocks == 0 || nBlocks > SAL_ISZ_MAX_CHUNKS)", "    if (nBlocks == 0)"),
    ("table start not checked", "    if (ptrOffs > fileSize || tableBytes > fileSize - ptrOffs)",
     "    if (tableBytes > fileSize - ptrOffs)"),
    ("table end not checked", "    if (ptrOffs > fileSize || tableBytes > fileSize - ptrOffs)", "    if (ptrOffs > fileSize)"),
    ("image 0 allowed", "    if (totalSectors == 0 || totalSectors > full / sectSize)",
     "    if (totalSectors > full / sectSize)"),
    ("image above chunks allowed", "    if (totalSectors == 0 || totalSectors > full / sectSize)", "    if (totalSectors == 0)"),
    ("extra chunks allowed", "    if (imageSize <= full - blockSize)", "    if (false)"),
    ("pointer width 0 decoded", "    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    unsigned long long size",
     "    if (ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    unsigned long long size"),
    ("pointer width 5 decoded", "    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    unsigned long long size",
     "    if (ptrLen == 0)\n        return false;\n    unsigned long long size"),
    ("pointer size bits 0x7F", "(p[ptrLen - 1] & 0x3F)", "(p[ptrLen - 1] & 0x7F)"),
    ("no compressed chunk cap", "&& storedSize > SAL_ISZ_MAX_CHUNK_IN)", "&& false)"),
    ("bzip2 chunk not capped", "(type == SAL_ISZ_CHUNK_ZLIB || type == SAL_ISZ_CHUNK_BZIP2)", "(type == SAL_ISZ_CHUNK_ZLIB)"),
    ("search: start not inclusive", "        if (blocks[mid].outPos <= pos)", "        if (blocks[mid].outPos < pos)"),
    ("search: end inclusive", "pos - blocks[cand].outPos < blocks[cand].outSize)", "pos - blocks[cand].outPos <= blocks[cand].outSize)"),
    ("search: no end check", "    if (cand >= 0 && pos - blocks[cand].outPos < blocks[cand].outSize)", "    if (cand >= 0)"),
    ("out written on refusal", "    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    if (nBlocks",
     "    if (out != NULL)\n        out->tableBytes = 0;\n    if (ptrLen == 0 || ptrLen > SAL_ISZ_MAX_PTR_LEN)\n        return false;\n    if (nBlocks"),
]


def run(repo, vcvars, header_text, label):
    d = tempfile.mkdtemp(prefix="tc484mut_")
    try:
        here = os.path.dirname(os.path.abspath(__file__))
        with open(os.path.join(d, "salisz.h"), "w", encoding="utf-8-sig", newline="\n") as f:
            f.write(header_text)
        shutil.copy(os.path.join(repo, "src", "saltests", "isz484_tests.inc"), d)
        shutil.copy(os.path.join(here, "mutants484_driver.cpp"), d)
        with open(os.path.join(d, "run.bat"), "w", encoding="ascii") as f:
            f.write('@echo off\r\ncd /d "%%~dp0"\r\ncall "%s" >nul\r\ncl /nologo /EHsc /W3 /std:c++latest /Fe:drv.exe mutants484_driver.cpp >build.txt 2>&1\r\n'
                    'exit /b %%errorlevel%%\r\n' % vcvars)
        p = subprocess.run(["cmd", "/d", "/c", os.path.join(d, "run.bat")], cwd=d, capture_output=True, text=True)
        exe = os.path.join(d, "drv.exe")
        if p.returncode == 0 and os.path.exists(exe):
            p = subprocess.run([exe], cwd=d, capture_output=True, text=True)
            if p.returncode < 0 or p.returncode > 0x7FFFFFFF:
                p.stdout += "\nsaltests driver ended abnormally (exit 0x%08X)" % (p.returncode & 0xFFFFFFFF)
        out = p.stdout.strip().splitlines()
        bt = os.path.join(d, "build.txt")
        last = out[-1] if out else "<no output> " + (open(bt, errors="replace").read()[-300:] if os.path.exists(bt) else p.stderr[-300:])
        nfail = sum(1 for l in out if l.startswith("FAIL"))
        return "%s : %s (failed lines %d)" % (label, last, nfail)
    finally:
        shutil.rmtree(d, ignore_errors=True)


def main(argv):
    repo, vcvars = argv[1], argv[2]
    src = argv[3] if len(argv) > 3 else os.path.join(repo, "src", "common", "salisz.h")
    text = open(src, encoding="utf-8-sig").read().replace("\r\n", "\n")
    print(run(repo, vcvars, text, "unmutated"))
    for name, a, b in MUTANTS:
        if text.count(a) < 1:
            print("%s : NOT APPLIED" % name)
            continue
        print(run(repo, vcvars, text.replace(a, b, 1), name))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
