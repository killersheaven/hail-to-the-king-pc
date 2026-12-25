"""Disc-free packaging regression; creates only synthetic unsigned APK data."""
from pathlib import Path
import subprocess
import sys
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[3]
GAME = ROOT / "games/hail-to-the-king"
LICENSES = ROOT / "licenses"

with tempfile.TemporaryDirectory(prefix="httk-notices-") as tmp:
    tmp = Path(tmp)
    base, output, payload = tmp / "base.apk", tmp / "unsigned.apk", tmp / "classes.dex"
    payload.write_bytes(b"not-a-real-dex")
    with zipfile.ZipFile(base, "w") as archive:
        archive.writestr("AndroidManifest.xml", "synthetic")
        archive.writestr("assets/existing.txt", "keep")
        # aapt2 on Windows writes asset names with backslashes
        windows = zipfile.ZipInfo("assets/x"); windows.filename = "assets/textures\\prompts\\icons.png"
        archive.writestr(windows, "icons")
    subprocess.run([sys.executable, str(GAME / "tools/apk_add.py"), str(base),
                    str(output), f"classes.dex={payload}"], check=True)
    with zipfile.ZipFile(output) as archive:
        assert archive.testzip() is None
        assert len(archive.namelist()) == len(set(archive.namelist()))
        assert archive.read("assets/existing.txt") == b"keep"
        assert archive.read("assets/textures/prompts/icons.png") == b"icons"
        assert archive.read("classes.dex") == payload.read_bytes()
        for group in ("common", "android"):
            for notice in (LICENSES / group).glob("*.txt"):
                assert archive.read(f"assets/licenses/{group}/{notice.name}") == notice.read_bytes()
        for name in ("LICENSE.txt", "LICENSE-TinyCC.txt", "TinyCC-UPSTREAM.txt",
                     "THIRD_PARTY.md", "REBUILD-AND-NOTICES.md"):
            assert f"assets/licenses/{name}" in archive.namelist()
    # a file that holds a user folder path stops the packaging
    lib = tmp / "libmain.so"
    for text in (r"C:\Users\someone\src\main.c", "C:/Users/someone/src/main.c", "/home/someone/src/main.c",
                 "/Users/someone/src/main.c", str(Path.home() / "main.c")):
        for data in (text.encode(), text.encode("utf-16-le")):
            lib.write_bytes(b"\x7fELF\0\0" + data + b"\0")
            run = subprocess.run([sys.executable, str(GAME / "tools/apk_add.py"), str(base), str(output),
                                  f"lib/arm64-v8a/libmain.so={lib}"], capture_output=True, text=True)
            assert run.returncode and "libmain.so" in run.stderr and not output.exists(), text
for name in ("README.txt", "README-oneclick.txt"):
    text = (GAME / "dist" / name).read_text(encoding="utf-8")
    for group in ("common", "windows"):
        for notice in (LICENSES / group).glob("*.txt"):
            assert notice.read_text(encoding="utf-8") in text, (name, notice)
print("PASS: build path check, unsigned APK notice contents and both Windows README appendices")
