#!/usr/bin/env python3

from __future__ import annotations

import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STYLE_DIR = ROOT / "meta" / "docs" / "doxygen-awesome-css"
STYLE_TAG = "v2.3.4"

def git_version() -> str:
    result = subprocess.run(
        ["git", "describe", "--tags", "--always", "--dirty", "--long"],
        cwd=ROOT,
        text=True,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
    )
    value = result.stdout.strip()
    return value if result.returncode == 0 and value else "unknown"

def main() -> int:
    doxygen = shutil.which("doxygen")
    if not doxygen:
        print("error: doxygen is not installed", file=sys.stderr)
        return 1

    if not STYLE_DIR.is_dir():
        STYLE_DIR.parent.mkdir(parents=True, exist_ok=True)
        result = subprocess.run(
            [
                "git",
                "clone",
                "--depth",
                "1",
                "--branch",
                STYLE_TAG,
                "https://github.com/jothepro/doxygen-awesome-css.git",
                str(STYLE_DIR),
            ]
        )
        if result.returncode != 0:
            print("error: failed to clone doxygen-awesome-css", file=sys.stderr)
            return result.returncode

    configuration = (ROOT / "meta" / "doxy" / "Doxyfile").read_text()
    configuration = re.sub(
        r"^PROJECT_NUMBER\s*=.*$",
        f'PROJECT_NUMBER = "{git_version()}"',
        configuration,
        flags=re.MULTILINE,
    )
    generated_config = ROOT / "build" / "doxy" / "Doxyfile"
    generated_config.parent.mkdir(parents=True, exist_ok=True)
    generated_config.write_text(configuration)

    result = subprocess.run([doxygen, str(generated_config)], cwd=ROOT)
    if result.returncode != 0:
        print("error: doxygen failed", file=sys.stderr)
        return result.returncode

    screenshots = ROOT / "meta" / "screenshots"
    destination = ROOT / "meta" / "docs" / "html" / "meta" / "screenshots"
    if screenshots.is_dir():
        destination.mkdir(parents=True, exist_ok=True)
        for image in screenshots.iterdir():
            if image.is_file():
                shutil.copy2(image, destination / image.name)
    return 0

if __name__ == "__main__":
    sys.exit(main())
