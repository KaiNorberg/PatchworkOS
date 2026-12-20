#!/usr/bin/env python3

from __future__ import annotations

import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
DIRECTORIES = ("comp", "boot", "kernel", "init", "meta/doxy", "tools")
EXTENSIONS = {".h", ".c", ".S", ".dox"}

def main() -> int:
    formatter = shutil.which("clang-format")
    if not formatter:
        print("error: clang-format is not installed", file=sys.stderr)
        return 1

    files: list[Path] = []
    for directory in DIRECTORIES:
        base = ROOT / directory
        if not base.is_dir():
            continue
        for path in sorted(base.rglob("*")):
            if path.is_file() and path.suffix in EXTENSIONS:
                files.append(path)

    if not files:
        print("error: no source files found", file=sys.stderr)
        return 1
    result = subprocess.run(
        [formatter, "-style=file", "-i", *map(str, files)],
        cwd=ROOT,
    )
    if result.returncode != 0:
        print("error: clang-format failed", file=sys.stderr)
        return result.returncode
    return 0

if __name__ == "__main__":
    sys.exit(main())
