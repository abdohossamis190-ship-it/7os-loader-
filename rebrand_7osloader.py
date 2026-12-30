#!/usr/bin/env python3
"""Safely rebrand user-facing VIModLoader text and build output as 7os Loader.

Run from the repository root:
    py rebrand_7osloader.py

This deliberately preserves upstream copyright notices, URLs, internal C symbols,
and build target names to avoid breaking compatibility.
"""
from pathlib import Path
import sys

ROOT = Path(__file__).resolve().parent

def edit(path, replacements):
    file = ROOT / path
    if not file.exists():
        raise SystemExit(f"Missing expected file: {path}")
    original = file.read_text(encoding="utf-8")
    updated = original
    for old, new in replacements:
        if old not in updated:
            print(f"NOTE: text not found in {path}: {old!r}")
        updated = updated.replace(old, new)
    if updated != original:
        file.write_text(updated, encoding="utf-8", newline="")
        print(f"Updated {path}")
    else:
        print(f"No change needed: {path}")

# Console notifications only. Keep upstream attribution comments and URL intact.
loader = ROOT / "payload/loader.c"
if not loader.exists():
    raise SystemExit("Run this script from the 7os-loader repository root.")
original = loader.read_text(encoding="utf-8")
lines = original.splitlines(keepends=True)
updated_lines = []
for line in lines:
    if line.lstrip().startswith("//"):
        updated_lines.append(line)
    else:
        updated_lines.append(line.replace("VIModLoader", "7os Loader")
                                 .replace("GoodLoader", "7os Loader"))
updated = "".join(updated_lines)
if updated != original:
    loader.write_text(updated, encoding="utf-8", newline="")
    print("Updated payload/loader.c")
else:
    print("No change needed: payload/loader.c")

edit("payload/vimodloader.c", [
    ('"/VIModLoader.log"', '"/7osLoader.log"'),
])

edit("payload/screen/page.html", [
    ("VIModLoader", "7os Loader"),
    ("GoodLoader", "7os Loader"),
])

# Rename the generated ELF and output directory, but keep the Make target and
# internal variable names stable because CI/build scripts may depend on them.
edit("payload/Makefile", [
    ("VImodloader-beta-0.35.elf", "7osLoader-beta-0.35.elf"),
    ("out/consola/vimodloader", "out/consola/7osloader"),
])
edit("Makefile", [
    ("out/consola/vimodloader/*.elf", "out/consola/7osloader/*.elf"),
])
edit("build.yml", [
    ("out/consola/vimodloader/VImodloader-*.elf",
     "out/consola/7osloader/7osLoader-*.elf"),
])

print("\nRebrand edits complete.")
print("Review them with: git diff")
print("Then build and test before loading the new ELF.")
