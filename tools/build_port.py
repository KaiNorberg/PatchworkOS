#!/usr/bin/env python3

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

def merge_tree(source: Path, destination: Path) -> None:
    for entry in list(source.iterdir()):
        target = destination / entry.name
        if entry.is_dir() and not entry.is_symlink():
            target.mkdir(parents=True, exist_ok=True)
            merge_tree(entry, target)
            entry.rmdir()
        else:
            if target.is_dir() and not target.is_symlink():
                shutil.rmtree(target)
            elif target.exists() or target.is_symlink():
                target.unlink()
            shutil.move(str(entry), str(target))

def normalize_install(install_dir: Path, flatten_include: list[str]) -> None:
    for prefix in ("usr/local", "usr"):
        directory = install_dir / prefix
        if directory.is_dir():
            merge_tree(directory, install_dir)
            directory.rmdir()

    include_dir = install_dir / "include"
    for name in flatten_include:
        directory = include_dir / name
        if directory.is_dir():
            merge_tree(directory, include_dir)
            directory.rmdir()

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--name", required=True)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--install-dir", required=True, type=Path)
    parser.add_argument("--stage-dir", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--stamp", required=True, type=Path)
    parser.add_argument("--generator", required=True)
    parser.add_argument("--cmake", required=True)
    parser.add_argument("--toolchain", required=True, type=Path)
    parser.add_argument("--sysroot", required=True, type=Path)
    parser.add_argument("--build-type", required=True)
    parser.add_argument("--configure-arg", action="append", default=[])
    parser.add_argument("--flatten-include", action="append", default=[])
    args = parser.parse_args()

    if not args.source.is_dir():
        print(f"error: source directory does not exist: {args.source}", file=sys.stderr)
        return 1
    if not args.manifest.is_file():
        print(f"error: manifest does not exist: {args.manifest}", file=sys.stderr)
        return 1
    if not (args.sysroot / ".stamp").is_file():
        print(f"error: sysroot is not ready: {args.sysroot}", file=sys.stderr)
        return 1

    if args.build_type == "Debug":
        config_c_flags = "-O0 -g3 -ggdb -fno-omit-frame-pointer -fno-inline"
    elif args.build_type == "RelWithDebInfo":
        config_c_flags = "-O2 -g -DNDEBUG"
    else:
        config_c_flags = "-O2 -DNDEBUG"

    configure_command = [
        args.cmake,
        "-S",
        str(args.source),
        "-B",
        str(args.build_dir),
        "-G",
        args.generator,
        f"-DCMAKE_TOOLCHAIN_FILE={args.toolchain}",
        f"-DPATCHWORK_SYSROOT={args.sysroot}",
        f"-DCMAKE_BUILD_TYPE={args.build_type}",
        f"-DCMAKE_C_FLAGS_{args.build_type.upper()}={config_c_flags}",
        "-DCMAKE_INSTALL_PREFIX=/",
        *args.configure_arg,
    ]
    configure = subprocess.run(configure_command)
    if configure.returncode != 0:
        print(f"error: configuring port {args.name} failed", file=sys.stderr)
        return configure.returncode

    build_command = [args.cmake, "--build", str(args.build_dir)]
    build = subprocess.run(build_command)
    if build.returncode != 0:
        print(f"error: building port {args.name} failed", file=sys.stderr)
        return build.returncode

    if args.install_dir.exists():
        shutil.rmtree(args.install_dir)
    args.install_dir.mkdir(parents=True)
    environment = os.environ.copy()
    environment["DESTDIR"] = str(args.install_dir)
    install = subprocess.run(
        [args.cmake, "--install", str(args.build_dir)],
        env=environment,
    )
    if install.returncode != 0:
        print(f"error: installing port {args.name} failed", file=sys.stderr)
        return install.returncode

    normalize_install(args.install_dir, args.flatten_include)

    if args.stage_dir.exists():
        shutil.rmtree(args.stage_dir)
    args.stage_dir.parent.mkdir(parents=True, exist_ok=True)
    shutil.copytree(
        args.install_dir,
        args.stage_dir,
        symlinks=True,
        copy_function=shutil.copy2,
    )
    shutil.copy2(args.manifest, args.stage_dir / "manifest.scon")

    args.stamp.parent.mkdir(parents=True, exist_ok=True)
    args.stamp.touch()
    return 0

if __name__ == "__main__":
    sys.exit(main())
