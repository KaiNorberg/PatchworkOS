#!/usr/bin/env python3

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = Path(__file__).with_name("dependencies.json")
VENDOR = ROOT / "vendor"

def run(args: list[str], cwd: Path | None = None) -> subprocess.CompletedProcess[str]:
    return subprocess.run(args, cwd=cwd, text=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

def git_output(directory: Path, *args: str) -> str | None:
    result = subprocess.run(
        ["git", "-C", str(directory), *args],
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )
    if result.returncode != 0:
        return None
    return result.stdout.strip()

def validate(directory: Path, commit: str) -> str | None:
    if not directory.is_dir():
        return "missing"
    if not (directory / ".git").exists():
        return "not a git checkout"
    head = git_output(directory, "rev-parse", "HEAD")
    if head != commit:
        return f"checked out at {head or 'unknown'}, expected {commit}"
    status = git_output(directory, "status", "--porcelain")
    if status:
        return "checkout has local modifications"
    return None

def fetch(name: str, spec: dict[str, str], force: bool) -> None:
    directory = VENDOR / name
    print(f"fetch: {name} into {directory}...")
    commit = spec.get("commit")
    url = spec["url"]
    problem = validate(directory, commit)
    if problem is None:
        return
    if problem != "missing" and directory.exists():
        if not force:
            print(
                f"error: vendor/{name} is not usable: {problem}\n"
                f"       remove it or run with --force to re-create it",
                file=sys.stderr,
            )
            sys.exit(1)
        shutil.rmtree(directory)

    directory.parent.mkdir(parents=True, exist_ok=True)
    
    clone_ok = run(["git", "init", "-q", str(directory)]).returncode == 0
    if clone_ok:
        clone_ok = run(["git", "-C", str(directory), "remote", "add", "origin", url]).returncode == 0
    if clone_ok:
        clone_ok = (
            run(["git", "-C", str(directory), "fetch", "--depth", "1", "origin", commit]).returncode
            == 0
        )
    if clone_ok:
        clone_ok = (
            run(["git", "-C", str(directory), "checkout", "--detach", "FETCH_HEAD"]).returncode == 0
        )
    if not clone_ok:
        if directory.exists():
            shutil.rmtree(directory)
        if run(["git", "clone", "--no-checkout", url, str(directory)]).returncode != 0:
            print(f"error: failed to clone {url}", file=sys.stderr)
            sys.exit(1)
        if run(["git", "-C", str(directory), "checkout", "--detach", commit]).returncode != 0:
            print(f"error: {url} does not contain commit {commit}", file=sys.stderr)
            sys.exit(1)

    problem = validate(directory, commit)
    if problem is not None:
        print(f"error: vendor/{name} failed validation: {problem}", file=sys.stderr)
        sys.exit(1)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("names", nargs="*", help="only fetch these dependencies (default: all)")
    parser.add_argument("--force", action="store_true", help="replace non-matching checkouts")
    args = parser.parse_args()

    dependencies = json.loads(MANIFEST.read_text())
    names = args.names or list(dependencies)
    unknown = sorted(set(names) - set(dependencies))
    if unknown:
        print(f"error: unknown dependencies: {', '.join(unknown)}", file=sys.stderr)
        return 2

    VENDOR.mkdir(parents=True, exist_ok=True)
    for name in names:
        fetch(name, dependencies[name], args.force)
    return 0


if __name__ == "__main__":
    sys.exit(main())
