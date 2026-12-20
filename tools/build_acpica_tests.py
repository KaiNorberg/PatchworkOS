#!/usr/bin/env python3

from __future__ import annotations

import argparse
import re
import shutil
import subprocess
import sys
from pathlib import Path

DISABLED_METHOD = """    Method (CH04, 7, NotSerialized)
    {
"""
DISABLED_REPLACEMENT = """    Method (CH04, 7, NotSerialized)
    {
        Return (0x00) /* Disabled for iasl */"""

def patch_ehandle(work_src: Path) -> None:
    ehandle = work_src / "runtime" / "cntl" / "ehandle.asl"
    if not ehandle.is_file():
        raise FileNotFoundError(f"missing ACPICA test helper: {ehandle}")
    text = ehandle.read_text()
    if DISABLED_REPLACEMENT in text:
        return
    if DISABLED_METHOD not in text:
        raise RuntimeError(
            "the pinned ACPICA test suite no longer contains the expected "
            "CH04 method in runtime/cntl/ehandle.asl"
        )
    ehandle.write_text(text.replace(DISABLED_METHOD, DISABLED_REPLACEMENT, 1))

def slug_for(relative: Path) -> str:
    text = relative.as_posix()
    text = re.sub(r"[^A-Za-z0-9]", "_", text)
    if text.startswith("_"):
        text = "t" + text
    return f"acpica_tests_{text}_aml"

def format_array(name: str, data: bytes) -> str:
    lines = [f"static unsigned char {name}[] = {{"]
    for index in range(0, len(data), 12):
        chunk = ", ".join(f"0x{byte:02X}" for byte in data[index : index + 12])
        suffix = "," if index + 12 < len(data) else ""
        lines.append(f"    {chunk}{suffix}")
    lines.append("};")
    return "\n".join(lines)

def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--acpica-dir", required=True, type=Path)
    parser.add_argument("--work-dir", required=True, type=Path)
    parser.add_argument("--output-dir", required=True, type=Path)
    parser.add_argument("--iasl", required=True)
    args = parser.parse_args()

    source = args.acpica_dir.resolve()
    aslts_src = source / "tests" / "aslts" / "src"
    if not aslts_src.is_dir():
        print(f"error: ACPICA source does not contain the ASL test suite: {source}", file=sys.stderr)
        return 1

    if args.work_dir.exists():
        shutil.rmtree(args.work_dir)
    work_src = args.work_dir / "src"
    shutil.copytree(aslts_src, work_src, symlinks=True, copy_function=shutil.copy2)
    patch_ehandle(work_src)

    collections = work_src / "runtime" / "collections" / "functional"
    if not collections.is_dir():
        print(f"error: ACPICA functional test collection is missing: {collections}", file=sys.stderr)
        return 1
    mains = sorted(
        path for path in collections.rglob("MAIN.asl") if "FULL" not in path.parts
    )
    if not mains:
        print("error: no ACPICA test MAIN.asl files were found", file=sys.stderr)
        return 1

    if args.output_dir.exists():
        shutil.rmtree(args.output_dir)
    args.output_dir.mkdir(parents=True)

    entries: list[tuple[str, Path, bytes, str]] = []
    for main_asl in mains:
        relative = main_asl.parent.relative_to(collections)
        aml_prefix = args.work_dir / "aml" / relative / "test.aml"
        aml_prefix.parent.mkdir(parents=True, exist_ok=True)
        result = subprocess.run(
            [args.iasl, "-va", "-oa", "-f", "-p", str(aml_prefix), str(main_asl)],
            cwd=args.work_dir,
            text=True,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
        )
        if result.returncode != 0:
            print(f"error: iasl failed for {relative}/MAIN.asl", file=sys.stderr)
            print(result.stdout, file=sys.stderr)
            return result.returncode
        aml_path = aml_prefix
        if not aml_path.is_file():
            print(f"error: iasl did not produce {aml_path}", file=sys.stderr)
            print(result.stdout, file=sys.stderr)
            return 1
        data = aml_path.read_bytes()
        name = slug_for(relative)
        entries.append((relative.as_posix(), aml_path, data, name))

    header_parts = [
        "#pragma once",
        "",
        "/* Generated from the pinned ACPICA ASL test suite. Do not edit. */",
        "",
        "typedef struct",
        "{",
        "    const char* name;",
        "    unsigned int length;",
        "    unsigned char* aml;",
        "} acpica_test_t;",
        "",
        f"#define ACPICA_TEST_COUNT {len(entries)}",
        "",
    ]
    for _, _, data, name in entries:
        header_parts.append(format_array(name, data))
        header_parts.append("")
    header_parts.append("static acpica_test_t acpicaTests[ACPICA_TEST_COUNT] = {")
    for relative, _, _, name in entries:
        header_parts.append(
            f'    {{ "{relative}/MAIN.asl", sizeof({name}), {name} }},'
        )
    header_parts.append("};")
    header_parts.append("")

    output = args.output_dir / "all_tests.h"
    output.write_text("\n".join(header_parts))
    return 0

if __name__ == "__main__":
    sys.exit(main())
