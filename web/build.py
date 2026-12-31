#!/usr/bin/env python3
"""Compila el nucleo PRIM a WebAssembly y arma web/dist/.

Uso:  pip install ziglang==0.17.1
      python web/build.py
"""
import gzip, json, pathlib, re, shutil, subprocess, sys

WEB = pathlib.Path(__file__).resolve().parent
ROOT = WEB.parent
DIST = WEB / "dist"
SOURCES = ["src/prim_core.cpp", "src/sim_types.h", "src/alerts.cpp", "src/main.cpp",
           "src/ui_panels.cpp", "web/bridge.cpp", "README.md", "AUDIO_IMPLEMENTATION.txt"]

shutil.rmtree(DIST, ignore_errors=True)
DIST.mkdir()

subprocess.run([sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor",
                "-Os", "-s", "-std=c++20", "-fno-exceptions", "-Wall", "-Wextra", "-Wno-unused-parameter",
                "-Wno-unused-but-set-variable", "-Wno-unused-variable", "-Wl,--export-dynamic",
                f"-I{ROOT / 'src'}", str(WEB / "bridge.cpp"), str(ROOT / "src/prim_core.cpp"),
                str(ROOT / "src/alerts.cpp"), "-o", str(DIST / "sim.wasm")], check=True)

# Codigo que muestra el visor, sin la matricula
code = []
for name in SOURCES:
    raw = (ROOT / name).read_text(encoding="utf-8")
    raw = re.sub(r"\s*\(?\bA0\d{7}\b\)?", "", raw)
    code.append({"f": pathlib.PurePosixPath(name).name, "lines": raw.split("\n")})
(DIST / "code.json").write_text(json.dumps(code, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")

shutil.copy(WEB / "src/index.html", DIST / "index.html")
if (WEB / "fonts").is_dir():
    shutil.copytree(WEB / "fonts", DIST / "fonts")

total = 0
for f in sorted(p for p in DIST.rglob("*") if p.is_file()):
    n = len(gzip.compress(f.read_bytes(), 9))
    total += n
    print(f"{f.relative_to(DIST)!s:24} {f.stat().st_size:>8} B   gzip {n:>7} B")
print(f"{'total':24} {'':>8}     gzip {total:>7} B")
