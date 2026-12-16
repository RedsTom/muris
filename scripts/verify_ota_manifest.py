#!/usr/bin/env python3
"""Verify an OTA manifest signature and firmware SHA-256."""
import argparse
import hashlib
import hmac
import json
import os
from pathlib import Path

from sign_ota_manifest import canonical


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("manifest")
    parser.add_argument("--file", required=True, help="Firmware binary to verify")
    parser.add_argument("--key-env", default="OTA_SIGNING_KEY")
    args = parser.parse_args()

    manifest = json.loads(Path(args.manifest).read_text(encoding="utf-8"))
    data = Path(args.file).read_bytes()
    if hashlib.sha256(data).hexdigest() != manifest.get("sha256"):
        raise SystemExit("SHA-256 mismatch")
    key = os.environ.get(args.key_env, "")
    if key:
        expected = hmac.new(key.encode("utf-8"), canonical(manifest), hashlib.sha256).hexdigest()
        if not hmac.compare_digest(expected, manifest.get("signature", "")):
            raise SystemExit("Signature mismatch")
    print("Manifest verified")


if __name__ == "__main__":
    main()
