#!/usr/bin/python3
# SPDX-License-Identifier: MIT
"""Download one source package for an umu-runtime build.

By default the source comes from our own release
upstream-<image-version> in Open-Wine-Components/umu-runtime, which
import-upstream.py fills. That release holds a Sources.gz index plus every
file it lists, each uploaded under its SHA256 as the asset name (Debian
file names contain characters such as '~' and ':' that release assets
cannot keep).

With --from-upstream the files are read from the upstream runtime image's
sources/ directory instead; only import-upstream.py needs that.

Every file is checked against the SHA256 in the index.

Usage: fetch-source.py [--from-upstream] [--base URL] IMAGE_VERSION SOURCE OUTDIR
Prints the .dsc filename on success.
"""

import argparse
import gzip
import hashlib
import sys
import urllib.parse
import urllib.request
from pathlib import Path

# Our mirror: GitHub release assets of the umu-runtime repository.
RELEASE_BASE = "https://github.com/Open-Wine-Components/umu-runtime/releases/download"
# Upstream runtime images; only used when importing a new upstream release.
UPSTREAM_BASE = "https://repo.steampowered.com/steamrt4/images"


def get(url: str) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": "umu-runtime-fetch"})
    with urllib.request.urlopen(req, timeout=300) as resp:  # noqa: S310
        return resp.read()


def parse_stanzas(data: str) -> list[dict[str, str]]:
    stanzas = []
    for block in data.split("\n\n"):
        fields: dict[str, str] = {}
        key = ""
        for line in block.splitlines():
            if line[:1] in (" ", "\t") and key:
                fields[key] += "\n" + line.strip()
            elif ":" in line:
                key, _, value = line.partition(":")
                fields[key] = value.strip()
        if fields.get("Package"):
            stanzas.append(fields)
    return stanzas


def checksums(stanza: dict[str, str]) -> list[tuple[str, int, str]]:
    out = []
    for line in stanza["Checksums-Sha256"].splitlines():
        if line.strip():
            digest, size, name = line.split()
            out.append((digest, int(size), name))
    return out


def index_url(base: str, image_version: str, from_upstream: bool) -> str:
    if from_upstream:
        return f"{base}/{image_version}/sources/"
    return f"{base}/upstream-{image_version}/"


def fetch(base: str, image_version: str, source: str, outdir: Path,
          from_upstream: bool) -> str:
    root = index_url(base.rstrip("/"), image_version, from_upstream)
    stanzas = parse_stanzas(gzip.decompress(get(root + "Sources.gz")).decode())
    matches = [s for s in stanzas if s["Package"] == source]
    if not matches:
        msg = f"{source}: not found in {root}Sources.gz"
        raise SystemExit(msg)

    outdir.mkdir(parents=True, exist_ok=True)
    dsc = ""
    for digest, size, name in checksums(matches[0]):
        dest = outdir / name
        ok = dest.is_file() and hashlib.sha256(dest.read_bytes()).hexdigest() == digest
        if not ok:
            asset = urllib.parse.quote(name) if from_upstream else digest
            data = get(root + asset)
            if len(data) != size or hashlib.sha256(data).hexdigest() != digest:
                msg = f"{name}: checksum mismatch"
                raise SystemExit(msg)
            dest.write_bytes(data)
        print(f"ok {name}", file=sys.stderr)
        if name.endswith(".dsc"):
            dsc = name
    if not dsc:
        msg = f"{source}: no .dsc in Sources entry"
        raise SystemExit(msg)
    return dsc


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--from-upstream", action="store_true")
    ap.add_argument("--base", help="override the release or upstream base URL")
    ap.add_argument("image_version")
    ap.add_argument("source")
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()
    base = args.base or (UPSTREAM_BASE if args.from_upstream else RELEASE_BASE)
    print(fetch(base, args.image_version, args.source, args.outdir, args.from_upstream))


if __name__ == "__main__":
    main()
