#!/usr/bin/python3
# SPDX-License-Identifier: MIT
"""Mirror the upstream sources we build into a local release directory.

For every 'rebuild' or 'patch' entry in packages.list, downloads the source
package from the upstream runtime image named by its image-version line and
checks it. Writes to OUTDIR:

  Sources, Sources.gz  index of just those packages (upstream's stanzas)
  <sha256>             each listed file, named by its SHA256
  MANIFEST.txt         sha256, size and real file name, for humans

OUTDIR is then uploaded as the release upstream-<image-version>; see
.github/workflows/import-upstream.yml.

Usage: import-upstream.py [--image-version V] OUTDIR
"""

import argparse
import gzip
import hashlib
import shutil
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import importlib  # noqa: E402

fs = importlib.import_module("fetch-source")

HERE = Path(__file__).resolve().parent.parent


def read_packages_list() -> tuple[str, list[str]]:
    version = ""
    pkgs = []
    for line in (HERE / "packages.list").read_text().splitlines():
        words = line.split()
        if words[:2] == ["#", "image-version"]:
            version = words[2]
            continue
        fields = line.split("#")[0].split()
        if len(fields) == 3 and fields[2] in ("rebuild", "patch"):
            pkgs.append(fields[0])
    return version, pkgs


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument("--image-version")
    ap.add_argument("outdir", type=Path)
    args = ap.parse_args()

    listed_version, pkgs = read_packages_list()
    version = args.image_version or listed_version
    root = fs.index_url(fs.UPSTREAM_BASE, version, from_upstream=True)
    raw = gzip.decompress(fs.get(root + "Sources.gz")).decode()
    # Keep upstream's stanza text verbatim, keyed by source package name.
    blocks = {}
    by_name = {}
    for block in raw.split("\n\n"):
        parsed = fs.parse_stanzas(block)
        if parsed:
            blocks[parsed[0]["Package"]] = block.strip("\n")
            by_name[parsed[0]["Package"]] = parsed[0]
    missing = [p for p in pkgs if p not in by_name]
    if missing:
        msg = f"not in upstream {version}: {' '.join(missing)}"
        raise SystemExit(msg)

    out = args.outdir
    out.mkdir(parents=True, exist_ok=True)
    manifest = []
    with tempfile.TemporaryDirectory() as tmp:
        for pkg in pkgs:
            print(f"== {pkg}", file=sys.stderr)
            fs.fetch(fs.UPSTREAM_BASE, version, pkg, Path(tmp), from_upstream=True)
            for digest, size, name in fs.checksums(by_name[pkg]):
                src = Path(tmp) / name
                assert hashlib.sha256(src.read_bytes()).hexdigest() == digest
                shutil.copyfile(src, out / digest)
                manifest.append(f"{digest}  {size:>10}  {name}")

    index = "\n\n".join(blocks[p] for p in pkgs) + "\n"
    (out / "Sources").write_text(index)
    (out / "Sources.gz").write_bytes(gzip.compress(index.encode(), mtime=0))
    (out / "MANIFEST.txt").write_text(
        f"# Upstream runtime image {version}, imported from {root}\n"
        + "\n".join(manifest) + "\n"
    )
    print(version)


if __name__ == "__main__":
    main()
