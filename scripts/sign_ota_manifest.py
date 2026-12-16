#!/usr/bin/env python3
"""Append an HMAC-SHA256 signature to an OTA manifest (canonical fields)."""
import argparse
import hashlib
import hmac
import json
import os
from pathlib import Path


def canonical(manifest: dict) -> bytes:
    payload = "|".join([
        str(manifest.get("version", "")),
        str(manifest.get("url", "")),
        str(manifest.get("sha256", "")),
        str(manifest.get("size", 0)),
    ])
    return payload.encode("utf-8")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("manifest")
    parser.add_argument("--output", default="")
    parser.add_argument("--key-env", default="OTA_SIGNING_KEY")
    args = parser.parse_args()

    key = os.environ.get(args.key_env, "")
    if not key:
        raise SystemExit(f"Missing signing key in ${args.key_env}")
    manifest = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
    manifest["signature"] = hmac.new(key.encode("utf-8"), canonical(manifest), hashlib.sha256).hexdigest()
    out = args.output or args.manifest
    Path(out).write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")
    print(f"Signed manifest written to {out}")


if __name__ == "__main__":
    main()
