#!/usr/bin/env python3
"""Adds files to an APK made by aapt2 (which only holds the manifest, resources and assets).
usage: apk_add.py <in.apk> <out.apk> <path in apk>=<file> ...
Code (classes.dex) and native libraries go in compressed; the app sets extractNativeLibs."""
import re, sys, zipfile
from pathlib import Path
src, dst = sys.argv[1], sys.argv[2]
# aapt2 on Windows writes asset names with backslashes, which Android can't open: copy the
# entries under names with forward slashes, each with its own compression kept.
with zipfile.ZipFile(src) as old, zipfile.ZipFile(dst, "w", zipfile.ZIP_DEFLATED) as z:
    for entry in old.infolist():
        fixed = zipfile.ZipInfo(entry.orig_filename.replace("\\", "/"), entry.date_time)
        fixed.compress_type, fixed.external_attr = entry.compress_type, entry.external_attr
        z.writestr(fixed, old.read(entry))
    for spec in sys.argv[3:]:
        name, path = spec.split("=", 1)
        z.write(path, name)
        print("added", name)

    # The packaged license bundle is copied before zipalign/signing; no signing
    # settings or keys are read. Keep notices in a distinct, predictable folder.
    root = Path(__file__).resolve().parents[3]
    licenses = root / "licenses"
    required_dirs = ("common", "android")
    for group in required_dirs:
        files = sorted((licenses / group).glob("*.txt"))
        if not files:
            raise RuntimeError(f"Required license directory missing: {group}")
        for path in files:
            name = f"assets/licenses/{group}/{path.name}"
            if name in z.namelist():
                raise RuntimeError(f"Duplicate notice: {name}")
            z.write(path, name)
            print("added", name)

    # Include exact source notices and relinking guide even on builders which
    # did not stage these in the original aapt2 asset directory.
    extra = {
        "LICENSE.txt": root / "LICENSE",
        "LICENSE-TinyCC.txt": root / "games/hail-to-the-king/third_party/tinycc/COPYING",
        "TinyCC-UPSTREAM.txt": root / "games/hail-to-the-king/third_party/tinycc/UPSTREAM.txt",
        "THIRD_PARTY.md": root / "THIRD_PARTY.md",
        "REBUILD-AND-NOTICES.md": root / "REBUILD-AND-NOTICES.md",
    }
    for leaf, path in extra.items():
        name = f"assets/licenses/{leaf}"
        if name in z.namelist():
            raise RuntimeError(f"Duplicate notice: {name}")
        z.write(path, name)
        print("added", name)

# Reproducible build paths: the app must be the same wherever it is built, so no file in it
# may hold a path inside a user's folder (C:\Users\name, /home/name, /Users/name or this
# user's own home folder). Wide (UTF-16) text is looked at as well.
USER_PATH = re.compile(rb"(?i)(?<![a-z0-9_.])(?:[a-z]:)?[\\/]+(?:users|home)[\\/]+[^\\/\s\"'<>:;|*?\x00-\x1f]+[\\/]")
WIDE = re.compile(rb"(?:[\x20-\x7e]\0){8,}")
HOME = re.sub(r"[\\/]+", "/", str(Path.home())).rstrip("/").lower().encode() + b"/"


def user_paths(data):
    for text in (data, *(w.replace(b"\0", b"") for w in WIDE.findall(data))):
        if USER_PATH.search(text):
            return True
        if len(HOME) > 1 and HOME in re.sub(rb"[\\/]+", b"/", text).lower():
            return True
    return False


with zipfile.ZipFile(dst) as z:
    bad = [name for name in z.namelist() if user_paths(z.read(name))]
if bad:
    Path(dst).unlink()
    sys.exit("Build folder paths found in: " + ", ".join(bad) + ". The app was not packaged.")
