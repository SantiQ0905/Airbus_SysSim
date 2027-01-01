#!/usr/bin/env python3
"""Compila el nucleo PRIM a WebAssembly, arma web/dist/ y lo empaqueta en syssim-web.zip.

Uso:  pip install ziglang==0.17.1
      python web/build.py
"""
import datetime, gzip, hashlib, json, pathlib, re, shutil, subprocess, sys, zipfile

VERSION = "1.2"
MAX_GZIP = 80 * 1024  # sin contar code.json ni fuentes
WEB = pathlib.Path(__file__).resolve().parent
ROOT = WEB.parent
DIST = WEB / "dist"
SOURCES = ["src/prim_core.cpp", "src/sim_types.h", "src/alerts.cpp", "src/main.cpp",
           "src/ui_panels.cpp", "web/bridge.cpp", "README.md", "AUDIO_IMPLEMENTATION.txt"]
STUDENT_ID = r"\bA0\d{7}\b"
WINDOWS_PATH = rb"(?<![A-Za-z])[A-Za-z]:[\\/]+\w"  # D:\... o D:/..., pero no https://


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, check=True, capture_output=True, text=True).stdout.strip()


shutil.rmtree(DIST, ignore_errors=True)
DIST.mkdir()

subprocess.run([sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-mexec-model=reactor",
                "-Os", "-s", "-std=c++20", "-fno-exceptions", "-Wall", "-Wextra", "-Wno-unused-parameter",
                "-Wno-unused-but-set-variable", "-Wno-unused-variable", "-Wl,--export-dynamic",
                f"-I{ROOT / 'src'}", str(WEB / "bridge.cpp"), str(ROOT / "src/prim_core.cpp"),
                str(ROOT / "src/alerts.cpp"), "-o", str(DIST / "sim.wasm")], check=True)

# Codigo que muestra el visor, sin la matricula
code = {}
for name in SOURCES:
    raw = (ROOT / name).read_text(encoding="utf-8")
    code[pathlib.PurePosixPath(name).name] = re.sub(rf"\s*\(?{STUDENT_ID}\)?", "", raw).split("\n")
(DIST / "code.json").write_text(json.dumps([{"f": f, "lines": lines} for f, lines in code.items()],
                                           ensure_ascii=False, separators=(",", ":")), encoding="utf-8")


def line_of(match):
    """{{archivo: ancla}} -> numero de la unica linea de ese archivo que contiene el ancla."""
    name, anchor = match.groups()
    hits = [i for i, line in enumerate(code[name], 1) if anchor in line]
    if len(hits) != 1:
        sys.exit(f"Ancla con {len(hits)} coincidencias en {name} (debe ser 1): {anchor}")
    return str(hits[0])


html = (WEB / "src/index.html").read_text(encoding="utf-8")
html = html.replace("{{I18N}}", (WEB / "src/i18n.js").read_text(encoding="utf-8")).replace("{{VERSION}}", VERSION)
html = re.sub(r"\{\{([\w.]+): (.+?)\}\}", line_of, html)
(DIST / "index.html").write_text(html, encoding="utf-8", newline="\n")
shutil.copytree(WEB / "fonts", DIST / "fonts")

# Reglas del contrato
errors = []
if "{{" in html:
    errors.append("quedo un ancla sin resolver en index.html")
# Solo se permiten URL externas en enlaces <a> a GitHub y a la ATSB
rest = re.sub(r'<a href="https://(github\.com|www\.atsb\.gov\.au)/[^"]*"', "", html)
errors += [f"URL externa en index.html: {u}" for u in re.findall(r"""https?://[^\s"')]+|["'(]//\w[^\s"')]*""", rest)]
files = sorted(p for p in DIST.rglob("*") if p.is_file())
errors += [f"matricula en {p.name}" for p in files if re.search(STUDENT_ID.encode(), p.read_bytes())]
# Las woff2 estan comprimidas: ahi una coincidencia solo puede ser azar
errors += [f"ruta de Windows en {p.name}" for p in files if p.suffix != ".woff2" and re.search(WINDOWS_PATH, p.read_bytes())]

weight = 0
for p in files:
    rel, n = p.relative_to(DIST).as_posix(), len(gzip.compress(p.read_bytes(), 9))
    if rel != "code.json" and not rel.startswith("fonts/"):
        weight += n
    print(f"{rel:38} {p.stat().st_size:>8} B   gzip {n:>7} B")
print(f"{'peso (sin code.json ni fuentes)':38} {'':>8}     gzip {weight:>7} B de {MAX_GZIP}")
if weight > MAX_GZIP:
    errors.append(f"peso {weight} B, maximo {MAX_GZIP} B")
if errors:
    sys.exit("\n".join(errors))

dirty = "-dirty" if git("status", "--porcelain", "--", "web", *SOURCES, "src") else ""
manifest = {
    "version": VERSION,
    "commit": git("rev-parse", "HEAD") + dirty,
    "builtAt": datetime.datetime.now(datetime.timezone.utc).isoformat(timespec="seconds"),
    "abi": int(re.search(r"ABI_VERSION = (\d+)", (WEB / "bridge.cpp").read_text(encoding="utf-8"))[1]),
    "files": {p.relative_to(DIST).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest() for p in files},
}
(DIST / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
with zipfile.ZipFile(ROOT / "syssim-web.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for p in [*files, DIST / "manifest.json"]:
        z.write(p, p.relative_to(DIST).as_posix())
print(f"syssim-web.zip {(ROOT / 'syssim-web.zip').stat().st_size} B, commit {manifest['commit']}")
