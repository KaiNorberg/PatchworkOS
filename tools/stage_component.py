#!/usr/bin/env python3

from __future__ import annotations

import argparse
import shutil
import sys
from pathlib import Path

def copy_tree(source: Path, destination: Path) -> None:
    if not source.is_dir():
        raise FileNotFoundError(f"source directory does not exist: {source}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(
        source,
        destination,
        symlinks=True,
        dirs_exist_ok=True,
        copy_function=shutil.copy2,
    )

def copy_file(source: Path, destination: Path) -> None:
    if not source.is_file():
        raise FileNotFoundError(f"source file does not exist: {source}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source, destination)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--stage-dir", required=True, type=Path)
    parser.add_argument("--stamp", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--artifact", nargs=2, action="append", default=[], metavar=("SRC", "DEST"))
    parser.add_argument("--copy-dir", nargs=2, action="append", default=[], metavar=("SRC", "DEST"))
    parser.add_argument("--copy-file", nargs=2, action="append", default=[], metavar=("SRC", "DEST"))
    args = parser.parse_args()

    if not args.manifest.is_file():
        print(f"error: manifest does not exist: {args.manifest}", file=sys.stderr)
        return 1

    if args.stage_dir.exists():
        shutil.rmtree(args.stage_dir)
    args.stage_dir.mkdir(parents=True)

    copy_file(args.manifest, args.stage_dir / "manifest.scon")

    for source, destination in args.artifact:
        copy_file(Path(source), args.stage_dir / destination)
    for source, destination in args.copy_dir:
        copy_tree(Path(source), args.stage_dir / destination)
    for source, destination in args.copy_file:
        copy_file(Path(source), args.stage_dir / destination)

    args.stamp.parent.mkdir(parents=True, exist_ok=True)
    args.stamp.touch()
    return 0

if __name__ == "__main__":
    sys.exit(main())
