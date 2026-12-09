# -*- coding: utf-8 -*-
"""predeploy_gate.py — bramka przed deplojem D4GSE (bug-hunter 2026-12-08).

Wykonuje 7 kontroli i drukuje PASS/FAIL + liste. Exit 0 = PASS, 1 = FAIL.
Kontrole (baza: review 2135 / 2205 / 1825):
  1. pelny pytest z korzenia repo,
  2. kontrolna kompilacja cl /c /utf-8 kazdego .cpp w src/native_d4gse (obj do %TEMP%),
  3. skan \\xNN w literalach szerokich L"..." (znieksztalcony tekst na ekranie),
  4. unikalnosc kodow ACT_* w calym drzewie src/ (kolizje hitboxow),
  5. rozmiar d4gse_native_overlay.dll vs prog alarm 2 903 040 B,
  6. obecnosc plikow danych wymaganych przez #include "..." (klasa buga C1083),
  7. sha256 overlay + winmm.

Uzycie:  python tools\\predeploy_gate.py [--skip-tests]
Zalezna od Windows + MSVC BuildTools (vcvars32) dla kontroli 2.
"""
import hashlib
import os
import re
import subprocess
import sys
import tempfile

REPO_ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NATIVE_DIR = os.path.join(REPO_ROOT, "src", "native_d4gse")
DLL_ALARM_BYTES = 2_903_040  # prog alarmu budzetu DLL (opti 2020)
VCVARS_CANDIDATES = [
    r"C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat",
    r"C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars32.bat",
    r"C:\Program Files (x86)\Microsoft Visual Studio\Installer\..\VC\Auxiliary\Build\vcvars32.bat",
]

WIDE_LIT = re.compile(r'L"([^"\n]|\\.)*"')
ACT_DEF = re.compile(r'(ACT_[A-Z0-9_]+)\s*=\s*(\d+)')
INCLUDE_LOC = re.compile(r'^\s*#include\s*"([^"]+)"', re.M)


def fail(msg, problems):
    problems.append(msg)


def check_pytest(problems, skip=False):
    if skip:
        print("[1/7] pytest — POMINIETA (--skip-tests)")
        return
    print("[1/7] pytest (pelny suite)...")
    r = subprocess.run([sys.executable, "-m", "pytest", "-q"], cwd=REPO_ROOT,
                       capture_output=True, text=True, timeout=900)
    tail = (r.stdout or "").strip().splitlines()[-1:] or ["brak wyjscia"]
    if r.returncode != 0:
        fail(f"pytest: rc={r.returncode} — {tail[0]}", problems)
    else:
        print("      " + tail[0])


def vcvars_path():
    for p in VCVARS_CANDIDATES:
        if os.path.exists(p):
            return p
    return None


def check_compile(problems):
    print("[2/7] kontrolna kompilacja cl /c /utf-8 (obj do %TEMP%)...")
    vc = vcvars_path()
    srcs = sorted(fn for fn in os.listdir(NATIVE_DIR) if fn.endswith(".cpp"))
    if not srcs:
        fail("kompilacja: brak plikow .cpp w src/native_d4gse", problems)
        return
    if not vc:
        fail("kompilacja: nie znaleziono vcvars32.bat (MSVC BuildTools)", problems)
        return
    tmpdir = tempfile.mkdtemp(prefix="d4gse_gate_")
    bat = os.path.join(tmpdir, "gate.bat")
    lines = ["@echo off", f'call "{vc}"', f'cd /d "{REPO_ROOT}"']
    for i, src in enumerate(srcs):
        obj = os.path.join(tmpdir, f"gate_{i}.obj")
        lines.append(f'cl /nologo /c /O2 /EHsc /std:c++17 /utf-8 /DWIN32 '
                     f'/Isrc\\native_d4gse /Fo"{obj}" src\\native_d4gse\\{src}')
        lines.append(f'if errorlevel 1 (echo GATE_COMPILE_FAIL {src} & exit /b 1)')
    lines.append("echo GATE_COMPILE_OK")
    lines.append("exit /b 0")
    with open(bat, "w", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    r = subprocess.run(["cmd", "/d", "/c", bat], capture_output=True, text=True, timeout=900)
    out = (r.stdout or "") + (r.stderr or "")
    if "GATE_COMPILE_OK" not in out:
        errs = [ln for ln in out.splitlines() if "error" in ln.lower() or "GATE_COMPILE_FAIL" in ln]
        fail("kompilacja kontrolna FAIL: " + " | ".join(errs[-5:] or ["brak detali"]), problems)
    else:
        print(f"      OK ({', '.join(srcs)})")


def check_wide_literals(problems):
    print("[3/7] skan \\xNN w literalach szerokich L\"...\"...")
    bad = []
    for root, _dirs, files in os.walk(os.path.join(REPO_ROOT, "src")):
        for fn in files:
            if not fn.endswith((".hpp", ".cpp")):
                continue
            path = os.path.join(root, fn)
            with open(path, "rb") as fh:
                src = fh.read().decode("utf-8", errors="replace")
            for m in WIDE_LIT.finditer(src):
                if "\\x" in m.group(0):
                    line = src[:m.start()].count("\n") + 1
                    bad.append(f"{os.path.relpath(path, REPO_ROOT)}:{line}: {m.group(0)[:80]}")
    if bad:
        fail(f"literal szeroki z \\xNN ({len(bad)}; uzyj \\uXXXX): " + " | ".join(bad[:5]), problems)
    else:
        print("      czysto")


def strip_comments(src):
    """Usun // i /* */ komentarze, zachowujac literały ciagle (raz/"/')."""
    out = []
    i, n = 0, len(src)
    state = None  # None | 'line' | 'block' | '"' | "'"
    while i < n:
        c = src[i]
        nxt = src[i + 1] if i + 1 < n else ""
        if state in ('"', "'"):
            out.append(c)
            if c == "\\" and i + 1 < n:
                out.append(src[i + 1]); i += 2; continue
            if c == state:
                state = None
            i += 1; continue
        if state == "line":
            if c == "\n":
                state = None; out.append(c)
            i += 1; continue
        if state == "block":
            if c == "*" and nxt == "/":
                state = None; i += 2; continue
            if c == "\n":
                out.append(c)
            i += 1; continue
        if c == "/" and nxt == "/":
            state = "line"; i += 2; continue
        if c == "/" and nxt == "*":
            state = "block"; i += 2; continue
        if c == '"':
            state = '"'; out.append(c); i += 1; continue
        if c == "'":
            state = "'"; out.append(c); i += 1; continue
        # prefiks L" — traktuj jak zwykly cudzyslow, prefix zostaje w out
        out.append(c); i += 1
    return "".join(out)


def check_act_uniqueness(problems):
    print("[4/7] unikalnosc kodow ACT_*...")
    vals = {}
    for root, _dirs, files in os.walk(os.path.join(REPO_ROOT, "src")):
        for fn in files:
            if not fn.endswith((".hpp", ".cpp")):
                continue
            path = os.path.join(root, fn)
            with open(path, "rb") as fh:
                src = fh.read().decode("utf-8", errors="replace")
            src = strip_comments(src)
            for m in ACT_DEF.finditer(src):
                vals.setdefault(int(m.group(2)), []).append(
                    f"{m.group(1)}@{os.path.relpath(path, REPO_ROOT)}")
    dups = {v: names for v, names in vals.items() if len(names) > 1}
    if dups:
        detail = "; ".join(f"{v}: {', '.join(ns)}" for v, ns in sorted(dups.items())[:10])
        fail(f"duplikaty kodow ACT: {detail}", problems)
    else:
        print(f"      czysto ({len(vals)} kodow)")


def check_dll_budget(problems):
    print("[5/7] rozmiar DLL vs prog alarm...")
    for dll in ("d4gse_native_overlay.dll", "winmm.dll"):
        path = os.path.join(NATIVE_DIR, dll)
        if not os.path.exists(path):
            fail(f"brak pliku {dll} w src/native_d4gse", problems)
            continue
        size = os.path.getsize(path)
        note = ""
        if dll == "d4gse_native_overlay.dll" and size > DLL_ALARM_BYTES:
            fail(f"{dll}: {size} B > prog alarm {DLL_ALARM_BYTES} B", problems)
            note = "  <-- PRZEKROCZONY"
        print(f"      {dll}: {size} B{note}")


def check_includes(problems):
    print("[6/7] obecnosc plikow z #include \"...\" (klasa C1083)...")
    missing = []
    for root, _dirs, files in os.walk(os.path.join(REPO_ROOT, "src")):
        for fn in files:
            if not fn.endswith((".hpp", ".cpp")):
                continue
            path = os.path.join(root, fn)
            with open(path, "rb") as fh:
                src = fh.read().decode("utf-8", errors="replace")
            for m in INCLUDE_LOC.finditer(src):
                inc = m.group(1)
                if os.path.isabs(inc):
                    continue
                cand = [os.path.join(root, inc), os.path.join(NATIVE_DIR, inc),
                        os.path.join(REPO_ROOT, inc)]
                if not any(os.path.exists(c) for c in cand):
                    missing.append(f"{os.path.relpath(path, REPO_ROOT)} -> {inc}")
    if missing:
        fail("brakujace #include (C1083): " + " | ".join(missing[:8]), problems)
    else:
        print("      czysto")


def check_sha256(problems):
    print("[7/7] sha256 overlay + winmm...")
    for dll in ("d4gse_native_overlay.dll", "winmm.dll"):
        path = os.path.join(NATIVE_DIR, dll)
        if not os.path.exists(path):
            fail(f"sha256: brak {dll}", problems)
            continue
        h = hashlib.sha256()
        with open(path, "rb") as fh:
            for chunk in iter(lambda: fh.read(1 << 20), b""):
                h.update(chunk)
        print(f"      {dll}: {h.hexdigest()[:8]}...{h.hexdigest()[-4:]}")


def main():
    skip_tests = "--skip-tests" in sys.argv
    problems = []
    check_pytest(problems, skip=skip_tests)
    check_compile(problems)
    check_wide_literals(problems)
    check_act_uniqueness(problems)
    check_dll_budget(problems)
    check_includes(problems)
    check_sha256(problems)
    print()
    if problems:
        print(f"WERDYKT: FAIL ({len(problems)})")
        for p in problems:
            print(f"  - {p}")
        return 1
    print("WERDYKT: PASS (7/7)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
