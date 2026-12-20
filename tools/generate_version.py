#!/usr/bin/env python3

from __future__ import annotations

import argparse
import os
import subprocess
import sys
import tempfile
from pathlib import Path

def git_version(source_dir: Path) -> str:
    result = subprocess.run(
        ["git", "describe", "--tags", "--always", "--dirty", "--long"],
        cwd=source_dir,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )
    value = result.stdout.strip()
    return value if result.returncode == 0 and value else "unknown"

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-dir", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    args = parser.parse_args()

    content = (
        "#pragma once\n"
        "\n"
        "/**\n"
        " * @file version.h\n"
        " * @brief Generated from Git information by the build system.\n"
        " */\n"
        "\n"
        "#define OS_NAME \"PatchworkOS\"\n"
        f"#define OS_VERSION \"{git_version(args.source_dir)}\"\n"
    ).encode()

    if args.output.is_file() and args.output.read_bytes() == content:
        return 0

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=args.output.parent, delete=False) as temp:
        temp.write(content)
        temp_path = Path(temp.name)
    try:
        os.replace(temp_path, args.output)
    finally:
        if temp_path.exists():
            temp_path.unlink()
    return 0

if __name__ == "__main__":
    sys.exit(main())
