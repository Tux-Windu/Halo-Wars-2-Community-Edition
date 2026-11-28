#!/usr/bin/env python3
"""make-release.py - builds the release: "Halo Wars 2 CE.zip" and its SHA256SUMS.txt.

    make -C shim
    python3 tools/make-release.py [--dlls shim/build] [--out dist]

The zip has the setups and the READMEs at the top, and "Game files" with the three uwpshim DLLs
and hw2server.py - what a player copies into their Halo Wars 2 folder. The DLLs go in stripped
(their debug information holds the build machine's folder names). Microsoft's runtime files are
never in it: the Windows setup copies them from the player's own Windows.

Only Python's standard library is used (and mingw-w64's strip, for the DLLs).
"""

import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import time
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "Halo Wars 2 CE.zip"
DLLS = ("uwpshim.dll", "dxgi.dll", "vcruntime140_app.dll")
STRIP = "x86_64-w64-mingw32-strip"


def fail(text):
    print("make-release: " + text, file=sys.stderr)
    sys.exit(1)


def hosts_text(markdown):
    """docs/hosts.md as plain text for "README for hosts.txt" (headings in capitals)"""
    out = []
    for line in markdown.splitlines():
        m = re.match(r"(#+)\s*(.*)", line)
        out.append(m.group(2).upper() if m else line)
    return "\n".join(out).strip("\n") + "\n"


def main():
    ap = argparse.ArgumentParser(description='builds "Halo Wars 2 CE.zip" and SHA256SUMS.txt')
    ap.add_argument("--dlls", default=os.path.join(ROOT, "shim", "build"),
                    help="the folder with the built DLLs (default: shim/build, after make -C shim)")
    ap.add_argument("--out", default=os.path.join(ROOT, "dist"), help="where the release goes (default: dist)")
    a = ap.parse_args()

    missing = [d for d in DLLS if not os.path.isfile(os.path.join(a.dlls, d))]
    if missing:
        fail("not in %s: %s - build them first: make -C shim" % (a.dlls, ", ".join(missing)))
    if not shutil.which(STRIP):
        fail("%s isn't installed (it comes with mingw-w64, which builds the DLLs too)" % STRIP)

    work = tempfile.mkdtemp(prefix="hw2-release-")
    try:
        files = {}                                   # path in the zip -> (bytes, executable?)
        for d in DLLS:
            copy = os.path.join(work, d)
            shutil.copy2(os.path.join(a.dlls, d), copy)
            subprocess.run([STRIP, "--strip-all", copy], check=True)
            data = open(copy, "rb").read()
            for leak in (os.path.abspath(a.dlls).encode(), ROOT.encode(), b"/home/", b"/tmp/"):
                if leak in data:
                    fail("%s still has a folder name in it (%r) after stripping" % (d, leak.decode()))
            files["Game files/" + d] = (data, False)
        files["Game files/hw2server.py"] = (open(os.path.join(ROOT, "server", "hw2server.py"), "rb").read(), False)
        bat = open(os.path.join(ROOT, "setup", "setup-windows.bat"), "rb").read().replace(b"\r\n", b"\n")
        files["setup-windows.bat"] = (bat.replace(b"\n", b"\r\n"), False)
        files["setup-linux.sh"] = (open(os.path.join(ROOT, "setup", "setup-linux.sh"), "rb").read().replace(b"\r\n", b"\n"), True)
        readme = open(os.path.join(ROOT, "setup", "README.txt"), "rb").read().replace(b"\r\n", b"\n")
        files["README.txt"] = (readme.replace(b"\n", b"\r\n"), False)
        hosts = hosts_text(open(os.path.join(ROOT, "docs", "hosts.md"), encoding="utf-8").read())
        files["README for hosts.txt"] = (hosts.replace("\n", "\r\n").encode("utf-8"), False)

        os.makedirs(a.out, exist_ok=True)
        part = os.path.join(work, NAME)
        stamp = time.localtime()[:6]
        with zipfile.ZipFile(part, "w", zipfile.ZIP_DEFLATED) as z:
            for path in sorted(files):
                data, executable = files[path]
                info = zipfile.ZipInfo(path, stamp)
                info.compress_type = zipfile.ZIP_DEFLATED
                info.external_attr = (0o755 if executable else 0o644) << 16
                z.writestr(info, data)
        final = os.path.join(a.out, NAME)
        os.replace(part, final)
        digest = hashlib.sha256(open(final, "rb").read()).hexdigest()
        with open(os.path.join(a.out, "SHA256SUMS.txt"), "w", encoding="utf-8") as f:
            f.write("%s  %s\n" % (digest, NAME))
    finally:
        shutil.rmtree(work, ignore_errors=True)

    print("Made:")
    print("    %s" % final)
    print("    %s" % os.path.join(a.out, "SHA256SUMS.txt"))
    print("Attach both to the GitHub release.")


if __name__ == "__main__":
    main()
