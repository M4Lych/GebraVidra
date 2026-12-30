#!/usr/bin/env python3
"""python3 tools/package.py <path/to/libdreamsgvidra.so> -> dist/DreamsGVidra-<version>.levipack"""
import json, pathlib, sys, zipfile

root = pathlib.Path(__file__).resolve().parent.parent
manifest = json.loads((root / "manifest.json").read_text())
(root / "dist").mkdir(exist_ok=True)
target = root / "dist" / f"{manifest['name']}-{manifest['version']}.levipack"
with zipfile.ZipFile(target, "w", zipfile.ZIP_DEFLATED) as z:
    z.write(sys.argv[1], manifest["entry"])
    for name in ["manifest.json", "icon.png", "config/config.schema.json", "config/dreams.json", "LICENSE", "NOTICE"]:
        z.write(root / name, name)
with zipfile.ZipFile(root / "dist" / "contoh-gacha.dlc.zip", "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted((root / "dlc" / "contoh-gacha").rglob("*")):
        if f.is_file():
            z.write(f, f.relative_to(root / "dlc" / "contoh-gacha").as_posix())
print(target)
