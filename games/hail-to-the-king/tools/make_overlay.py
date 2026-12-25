#!/usr/bin/env python3
"""Generate a sparse *analysis-only* overlay from the user's supported 1ST_READ.BIN.
Unlisted RAM data is absent and must never be copied into the guest. Runtime literal
loads read live RAM after the original game performs its own initialization.
"""
import json, os, sys, zlib


def strict_object(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError("duplicate recipe key")
        result[key] = value
    return result


def build_overlay(recipe, image):
    if type(recipe) is not dict or list(recipe) != ["address", "size", "image_size", "image_crc32", "rows"]:
        raise ValueError("unexpected overlay recipe schema")
    def hex32(s):
        if type(s) is not str or len(s) != 8 or any(c not in "0123456789abcdefABCDEF" for c in s):
            raise ValueError("invalid overlay hexadecimal metadata")
        return int(s, 16)
    addr = hex32(recipe["address"])
    size = recipe["size"]
    imgsize = recipe["image_size"]
    if type(size) is not int or size != 3072 or addr != 0x8C00F400:
        raise ValueError("invalid analysis overlay size/address")
    if type(imgsize) is not int or imgsize != len(image) or hex32(recipe["image_crc32"]) != zlib.crc32(image) & 0xffffffff:
        raise ValueError("unsupported program size or CRC32")
    out = bytearray(size)
    used = bytearray(size)
    r = recipe["rows"]
    if type(r) is not list or not r:
        raise ValueError("missing overlay spans")
    for row in r:
        if type(row) is not list or len(row) != 3:
            raise ValueError("invalid overlay span")
        dest, kind, src = row
        if type(kind) is not str or kind not in ("bin", "bin4"):
            raise ValueError("only BYO file offsets are permitted")
        span = 16 if kind == "bin" else 4
        if type(dest) is not int or type(src) is not int or not 0 <= dest <= size-span or not 0 <= src <= len(image)-span:
            raise ValueError("overlay span outside destination/source")
        if any(used[dest:dest+span]):
            raise ValueError("overlapping overlay spans")
        out[dest:dest+span] = image[src:src+span]
        used[dest:dest+span] = b"\x01" * span
    required = bytearray(size)
    for i in (0x100, 0x400, 0x600):
        required[i:i+0x34] = b"\x01" * 0x34
    if used != required:
        raise ValueError("missing or extra analysis overlay coverage")
    return out


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    try:
        with open(os.path.join(here, "overlay_8C00F400.json")) as f:
            recipe = json.load(f, object_pairs_hook=strict_object)
        with open(sys.argv[1], "rb") as f:
            out = build_overlay(recipe, f.read())
    except (IndexError, OSError, ValueError) as exc:
        sys.exit(f"analysis overlay rejected: {exc}")
    d = os.path.join(here, "..", "notes", "overlays")
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, recipe["address"] + ".bin"), "wb") as f:
        f.write(out)
    print("offset-only analysis overlay prepared")


if __name__ == "__main__":
    main()
