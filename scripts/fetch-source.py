#!/usr/bin/python3
# SPDX-License-Identifier: MIT
"""Download one source package as shipped in an upstream runtime image.

Reads <base>/<image-version>/sources/Sources.gz, finds the entry for the
requested source package and downloads every file it lists, checking each
against its SHA256. Only the standard library is used.

Usage: fetch-source.py [--base URL] IMAGE_VERSION SOURCE OUTDIR
Prints the .dsc filename on success.
"""

import argparse
import gzip
import hashlib
import sys
import urllib.parse
import urllib.request
from pathlib import Path

# Upstream (Valve) runtime images; the only place this script downloads from.
DEFAULT_BASE = "https://repo.steampowered.com/steamrt4/images"


def get(url: str) -> bytes:
    with urllib.request.urlopen(url, timeout=120) as resp:  # noqa: S310
        return resp.read()


def parse_sources(data: str, source: str) -> dict[str, str]:
    for stanza in data.split("\n\n"):
        fields: dict[str, str] = {}
        key = ""
        for line in stanza.splitlines():
            if line[:1] in (" ", "\t") and key:
                fields[key] += "\n" + line.strip()
            elif ":" in line:
                key, _, value = line.partition(":")
                fields[key] = value.strip()
        if fields.get("Package") == source:
            return fields
    msg = f"{source}: not found in Sources.gz"
    raise SystemExit(msg)


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--base", default=DEFAULT_BASE)
    ap.add_argument("image_version")
    ap.add_argument("source")
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()

    root = f"{args.base.rstrip('/')}/{args.image_version}/sources/"
    stanza = parse_sources(
        gzip.decompress(get(root + "Sources.gz")).decode(), args.source
    )
    args.outdir.mkdir(parents=True, exist_ok=True)

    dsc = ""
    for line in stanza["Checksums-Sha256"].splitlines():
        if not line.strip():
            continue
        digest, size, name = line.split()
        dest = args.outdir / name
        if not (dest.is_file() and hashlib.sha256(dest.read_bytes()).hexdigest() == digest):
            data = get(root + urllib.parse.quote(name))
            if len(data) != int(size) or hashlib.sha256(data).hexdigest() != digest:
                msg = f"{name}: checksum mismatch"
                raise SystemExit(msg)
            dest.write_bytes(data)
        print(f"ok {name}", file=sys.stderr)
        if name.endswith(".dsc"):
            dsc = name

    if not dsc:
        msg = f"{args.source}: no .dsc in Sources entry"
        raise SystemExit(msg)
    print(dsc)


if __name__ == "__main__":
    main()
