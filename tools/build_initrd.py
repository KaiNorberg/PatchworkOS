#!/usr/bin/env python3

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

def write_device_index(initrd_root: Path, name: str, version: str, devices: list[str]) -> None:
    index = initrd_root / "comp" / ".index" / "device"
    index.mkdir(parents=True, exist_ok=True)
    for device in devices:
        directory = index / device
        directory.mkdir(parents=True, exist_ok=True)
        link = directory / name
        if link.exists() or link.is_symlink():
            link.unlink()
        os.symlink(f"/comp/{name}/{version}", link)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage-root", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--components-file", required=True, type=Path)
    parser.add_argument("--tar", required=True, type=Path)
    parser.add_argument("--tar-program", required=True)
    args = parser.parse_args()

    if not args.components_file.is_file():
        print(f"error: component list does not exist: {args.components_file}", file=sys.stderr)
        return 1

    if args.output_dir.exists():
        shutil.rmtree(args.output_dir)
    (args.output_dir / "comp").mkdir(parents=True)

    for line in args.components_file.read_text().splitlines():
        if not line.strip():
            continue
        fields = line.split("|")
        if len(fields) != 3:
            print(f"error: malformed component entry: {line!r}", file=sys.stderr)
            return 1
        name, version, device_text = fields
        source = args.stage_root / "comp" / name / version
        if not source.is_dir():
            print(f"error: staged component is missing: {source}", file=sys.stderr)
            return 1
        destination = args.output_dir / "comp" / name / version
        destination.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(source, destination, symlinks=True, copy_function=shutil.copy2)
        write_device_index(args.output_dir, name, version, device_text.split())

    args.tar.parent.mkdir(parents=True, exist_ok=True)
    temporary = args.tar.with_name(args.tar.name + ".tmp")
    if temporary.exists():
        temporary.unlink()
    result = subprocess.run(
        [args.tar_program, "-cf", str(temporary), "-C", str(args.output_dir), "."]
    )
    if result.returncode != 0:
        if temporary.exists():
            temporary.unlink()
        print("error: creating initrd.tar failed", file=sys.stderr)
        return result.returncode
    os.replace(temporary, args.tar)
    return 0

if __name__ == "__main__":
    sys.exit(main())
