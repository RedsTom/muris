#!/usr/bin/env python3
"""Generate an OTA manifest JSON for a firmware binary."""
import argparse
import hashlib
import json
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--version", required=True)
    parser.add_argument("--url", required=True)
    parser.add_argument("--file", required=True, help="Path to the .bin firmware")
    parser.add_argument("--notes", default="")
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    data = Path(args.file).read_bytes()
    manifest = {
        "version": args.version.lstrip("vV"),
        "url": args.url,
        "sha256": hashlib.sha256(data).hexdigest(),
        "size": len(data),
        "notes": args.notes,
    }
    Path(args.output).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(manifest, indent=2))


if __name__ == "__main__":
    main()
