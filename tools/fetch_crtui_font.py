#!/usr/bin/env python3
"""Stage the pinned CRTUI CJK fallback font and its unmodified license."""

import argparse
import json
import shutil
import tempfile
from pathlib import Path

from fetch_lvgl import download, sha256_of


def matches(path: Path, metadata: dict) -> bool:
    return (path.is_file() and path.stat().st_size == metadata["size"]
            and sha256_of(path) == metadata["sha256"])


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--recipe", required=True, type=Path)
    parser.add_argument("--dest", required=True, type=Path)
    parser.add_argument("--cache", required=True, type=Path)
    args = parser.parse_args()

    recipe = json.loads(args.recipe.read_text(encoding="utf-8"))
    base = f"https://raw.githubusercontent.com/notofonts/noto-cjk/{recipe['commit']}"
    args.cache.mkdir(parents=True, exist_ok=True)
    args.dest.mkdir(parents=True, exist_ok=True)
    for name, metadata in recipe["files"].items():
        output = args.dest / name
        if matches(output, metadata):
            continue
        cached = args.cache / f"{metadata['sha256']}-{name}"
        if not matches(cached, metadata):
            with tempfile.TemporaryDirectory(dir=args.cache) as work:
                path = Path(work) / name
                download(f"{base}/{metadata['upstream_path']}", path)
                if not matches(path, metadata):
                    raise SystemExit(f"CJK fallback asset failed verification: {name}")
                path.replace(cached)
        with tempfile.TemporaryDirectory(dir=args.dest) as work:
            path = Path(work) / name
            shutil.copyfile(cached, path)
            path.replace(output)
    print(f"Verified CRTUI CJK font {recipe['version']} at {args.dest}")


if __name__ == "__main__":
    main()
