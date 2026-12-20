#!/usr/bin/env python3

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import sys
from pathlib import Path

from build_port import normalize_install

def clang_include(clang: str) -> str:
    result = subprocess.run(
        [clang, "-print-file-name=include"],
        text=True,
        stdout=subprocess.PIPE,
        check=True,
    )
    return result.stdout.strip()

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--name", required=True)
    parser.add_argument("--source", required=True, type=Path)
    parser.add_argument("--build-dir", required=True, type=Path)
    parser.add_argument("--install-dir", required=True, type=Path)
    parser.add_argument("--stage-dir", required=True, type=Path)
    parser.add_argument("--manifest", required=True, type=Path)
    parser.add_argument("--stamp", required=True, type=Path)
    parser.add_argument("--clang", required=True)
    parser.add_argument("--clang-config", required=True, type=Path)
    parser.add_argument("--sysroot", required=True, type=Path)
    parser.add_argument("--ar", required=True)
    parser.add_argument("--ranlib", required=True)
    parser.add_argument("--make", required=True)
    parser.add_argument("--build-type", required=True)
    parser.add_argument("--make-target", default="")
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

    work_dir = args.build_dir / "src"
    if args.build_dir.exists():
        shutil.rmtree(args.build_dir)
    args.build_dir.mkdir(parents=True)
    shutil.copytree(
        args.source,
        work_dir,
        symlinks=True,
        ignore=shutil.ignore_patterns(".git", "build", "build-*", ".cache", "CMakeFiles"),
    )

    include_dir = clang_include(args.clang)
    if args.build_type == "Debug":
        cflags = "-O0 -g3 -ggdb -fno-omit-frame-pointer -fno-inline"
    else:
        cflags = "-O2 -DNDEBUG"
    cflags += (
        " -ffreestanding -march=x86-64 -fno-pie -fno-stack-protector"
        " -fcf-protection=none -mno-red-zone -fPIC -Wno-unused-command-line-argument"
    )
    cc = (
        f"{args.clang} --config {args.clang_config} --sysroot={args.sysroot}"
        f" -nostdinc -isystem {include_dir} -isystem {args.sysroot}/include"
    )
    environment = os.environ.copy()
    ldflags = (
        "-nostdlib"
        f" -L{args.sysroot}/lib {args.sysroot}/lib/crt0.o {args.sysroot}/lib/crti.o"
        f" -Wl,--no-as-needed -lc {args.sysroot}/lib/crtn.o"
    )
    environment.update(
        {
            "CC": cc,
            "AR": args.ar,
            "RANLIB": args.ranlib,
            "CFLAGS": cflags,
            "LDFLAGS": ldflags,
        }
    )

    configure = subprocess.run(
        [
            "sh",
            "./configure",
            "--prefix=/",
            *args.configure_arg,
        ],
        cwd=work_dir,
        env=environment,
    )
    if configure.returncode != 0:
        print(f"error: configuring port {args.name} failed", file=sys.stderr)
        return configure.returncode

    build = subprocess.run(
        [args.make, *([args.make_target] if args.make_target else [])],
        cwd=work_dir,
        env=environment,
    )
    if build.returncode != 0:
        print(f"error: building port {args.name} failed", file=sys.stderr)
        return build.returncode

    if args.install_dir.exists():
        shutil.rmtree(args.install_dir)
    args.install_dir.mkdir(parents=True)
    install_env = environment.copy()
    install_env["DESTDIR"] = str(args.install_dir)
    install = subprocess.run(
        [args.make, "install"],
        cwd=work_dir,
        env=install_env,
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
