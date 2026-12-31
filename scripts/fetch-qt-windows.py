"""Download an official Windows Qt build with QtPdf straight from Qt's
online repository, plus the MinGW toolchain it was built with.

aqtinstall 3.3.0 can't read Qt 6.11+'s Windows repo layout (one index per
architecture, QtPdf in a separate "extensions" repo), so this reads the
Updates.xml indexes directly. Needs 7-Zip (7z) on PATH.

    python scripts/fetch-qt-windows.py 6.12.1 msvc2022_64 C:/Qt
    python scripts/fetch-qt-windows.py 6.12.1 mingw C:/Qt
    python scripts/fetch-qt-windows.py 6.12.1 llvm_mingw C:/Qt

Prints "prefix=<CMAKE_PREFIX_PATH>" and, for MinGW, "compiler_bin=<dir>",
and appends both to $GITHUB_OUTPUT when set.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request
import xml.etree.ElementTree as ET
from pathlib import Path

ROOT = "https://download.qt.io/online/qtsdkrepository/windows_x86"
# qtbase has Widgets, PrintSupport, Network and windeployqt; qtsvg renders
# the toolbar icons. Plus qtpdf from extensions.
MODULES = ("qtbase", "qtsvg")


def fetch(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read()


def packages(repo):
    root = ET.fromstring(fetch(f"{repo}/Updates.xml"))
    for p in root.findall("PackageUpdate"):
        yield {
            "name": p.findtext("Name"),
            "version": p.findtext("Version"),
            "archives": [a.strip() for a in (p.findtext("DownloadableArchives") or "").split(",") if a.strip()],
            "deps": [d.strip() for d in (p.findtext("Dependencies") or "").split(",") if d.strip()],
        }


def install(repo, pkg, archives, outdir):
    for archive in archives:
        url = f"{repo}/{pkg['name']}/{pkg['version']}{archive}"
        print(f"  {url}", flush=True)
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / archive
            with urllib.request.urlopen(url, timeout=600) as r, open(path, "wb") as f:
                shutil.copyfileobj(r, f)
            subprocess.run(["7z", "x", "-y", "-bso0", "-bsp0", f"-o{outdir}", str(path)], check=True)


def find(predicate, items, what):
    for item in items:
        if predicate(item):
            return item
    sys.exit(f"not found: {what}")


def main():
    version, arch, outdir = sys.argv[1], sys.argv[2], Path(sys.argv[3]).resolve()
    v = version.replace(".", "")
    outdir.mkdir(parents=True, exist_ok=True)

    repo = f"{ROOT}/desktop/qt6_{v}/qt6_{v}_{arch}"
    pkgs = list(packages(repo))
    base = find(lambda p: p["name"] == f"qt.qt6.{v}.win64_{arch}", pkgs, f"Qt {version} {arch}")
    print(f"Qt {version} {arch}: {base['version']}")
    qtdir, tooldir = outdir / "qt", outdir / "tools"
    install(repo, base, [a for a in base["archives"] if a.split("-")[0] in MODULES], qtdir)

    # 6.11: extensions/qtpdf/6113/<arch>. 6.12+: QtPdf carries its own
    # version too, extensions/qtpdf/6121/61401/<arch>; take the newest.
    pdf_root = f"{ROOT}/extensions/qtpdf/{v}"
    subs = sorted({int(s) for s in re.findall(r'href="(\d+)/"', fetch(f"{pdf_root}/").decode())})
    pdf_repo = f"{pdf_root}/{subs[-1]}/{arch}" if subs else f"{pdf_root}/{arch}"
    pdf = find(lambda p: p["name"].endswith(f"win64_{arch}"), packages(pdf_repo), "qtpdf")
    print(f"qtpdf: {pdf['version']}")
    install(pdf_repo, pdf, pdf["archives"], qtdir)

    outputs = {}
    # Older archives unpack under <version>/<arch>/, newer ones flat.
    marker = find(lambda m: True, sorted(qtdir.glob("**/lib/cmake/Qt6Pdf")), "Qt prefix")
    outputs["prefix"] = marker.parents[2].as_posix()

    tool = next((d for d in base["deps"] if d.startswith("qt.tools.win64_") and "mingw" in d), None)
    if tool:
        tool_repo = f"{ROOT}/desktop/tools_{tool.removeprefix('qt.tools.win64_')}"
        tpkg = find(lambda p: p["name"] == tool, packages(tool_repo), tool)
        print(f"toolchain {tool}: {tpkg['version']}")
        install(tool_repo, tpkg, tpkg["archives"], tooldir)
        cxx = find(lambda p: True, sorted(tooldir.glob("**/bin/c++.exe")), "c++.exe")
        outputs["compiler_bin"] = cxx.parent.as_posix()

    for k, val in outputs.items():
        print(f"{k}={val}")
    if os.environ.get("GITHUB_OUTPUT"):
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as f:
            for k, val in outputs.items():
                f.write(f"{k}={val}\n")


if __name__ == "__main__":
    main()
