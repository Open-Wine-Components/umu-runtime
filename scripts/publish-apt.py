#!/usr/bin/python3
# SPDX-License-Identifier: MIT
"""Add built packages to the umurt4 apt repository tree and regenerate it.

Usage: publish-apt.py REPO_ROOT INCOMING_DIR...

REPO_ROOT is the served directory (e.g. the gh-pages checkout's
umurt4/apt). Every .deb and source package (.dsc plus the files it lists)
found under INCOMING_DIR is copied to pool/main/<prefix>/<source>/. Older
versions of the same binary package and architecture, and older source
packages, are removed, so the pool holds one version of each. Debug symbol
packages (*-dbgsym) are skipped to save space.

Then dists/umurt4 is regenerated with apt-ftparchive (Packages, Sources,
Release). Signing the Release file is left to the caller.

Needs dpkg-deb and apt-ftparchive (Debian packages dpkg and apt-utils).
"""

import shutil
import subprocess
import sys
from pathlib import Path

SUITE = "umurt4"
COMPONENT = "main"
ARCHES = ["amd64", "i386", "arm64"]
RELEASE_FIELDS = {
    "Origin": "Open-Wine-Components",  # must match umurt/apt-prefs
    "Label": "umu-runtime",
    "Suite": SUITE,
    "Codename": SUITE,
    "Architectures": " ".join(ARCHES),
    "Components": COMPONENT,
    "Description": "umu-runtime 4, based on Debian 13",
}
# GitHub Pages refuses files over 100 MB and sites over 1 GB.
PAGES_FILE_LIMIT = 100 * 1024 * 1024
PAGES_SITE_WARN = 900 * 1024 * 1024


def pool_dir(root: Path, source: str) -> Path:
    prefix = source[:4] if source.startswith("lib") else source[0]
    return root / "pool" / COMPONENT / prefix / source


def deb_fields(path: Path) -> dict[str, str]:
    out = subprocess.run(
        ["dpkg-deb", "-f", str(path), "Package", "Version", "Architecture", "Source"],
        check=True, capture_output=True, text=True,
    ).stdout
    fields = {}
    for line in out.splitlines():
        key, _, value = line.partition(":")
        fields[key] = value.strip()
    # Source may be "name (version)" when it differs from the binary version.
    fields["Source"] = (fields.get("Source") or fields["Package"]).split()[0]
    return fields


def dsc_info(path: Path) -> tuple[str, list[str]]:
    source = ""
    files = []
    in_files = False
    for line in path.read_text().splitlines():
        if line.startswith("Source:"):
            source = line.split(":", 1)[1].strip()
        in_files = line.startswith("Files:") or (in_files and line.startswith(" "))
        if in_files and line.startswith(" "):
            files.append(line.split()[2])
    return source, files


def add_binaries(root: Path, incoming: list[Path]) -> None:
    for deb in sorted(p for d in incoming for p in d.rglob("*.deb")):
        f = deb_fields(deb)
        if f["Package"].endswith("-dbgsym"):
            continue
        dest = pool_dir(root, f["Source"])
        dest.mkdir(parents=True, exist_ok=True)
        # Drop other versions of this package for this architecture.
        for old in dest.glob(f"{f['Package']}_*_{f['Architecture']}.deb"):
            if old.name != deb.name:
                print(f"remove {old.relative_to(root)}")
                old.unlink()
        shutil.copy2(deb, dest / deb.name)
        print(f"add    {(dest / deb.name).relative_to(root)}")


def add_sources(root: Path, incoming: list[Path]) -> None:
    for dsc in sorted(p for d in incoming for p in d.rglob("*.dsc")):
        source, files = dsc_info(dsc)
        dest = pool_dir(root, source)
        dest.mkdir(parents=True, exist_ok=True)
        keep = {dsc.name, *files}
        # One source version per package: drop files of older versions.
        for old in dest.iterdir():
            is_source_file = not old.name.endswith(".deb")
            if is_source_file and old.name not in keep:
                print(f"remove {old.relative_to(root)}")
                old.unlink()
        for name in keep:
            shutil.copy2(dsc.parent / name, dest / name)
        print(f"add    {(dest / dsc.name).relative_to(root)}")


def run(cmd: list[str], out: Path, cwd: Path) -> None:
    with out.open("w") as fh:
        subprocess.run(cmd, check=True, stdout=fh, cwd=cwd)


def regenerate(root: Path) -> None:
    dists = root / "dists" / SUITE
    if dists.exists():
        shutil.rmtree(dists)
    for arch in ARCHES:
        d = dists / COMPONENT / f"binary-{arch}"
        d.mkdir(parents=True)
        run(["apt-ftparchive", "--arch", arch, "packages", f"pool/{COMPONENT}"],
            d / "Packages", root)
        subprocess.run(["gzip", "-9nk", str(d / "Packages")], check=True)
    d = dists / COMPONENT / "source"
    d.mkdir(parents=True)
    run(["apt-ftparchive", "sources", f"pool/{COMPONENT}"], d / "Sources", root)
    subprocess.run(["gzip", "-9nk", str(d / "Sources")], check=True)

    opts = [f"-oAPT::FTPArchive::Release::{k}={v}" for k, v in RELEASE_FIELDS.items()]
    release = dists / "Release"
    tmp = root / "Release.tmp"
    run(["apt-ftparchive", *opts, "release", f"dists/{SUITE}"], tmp, root)
    tmp.rename(release)


def check_sizes(root: Path) -> None:
    total = 0
    for p in root.rglob("*"):
        if p.is_file():
            size = p.stat().st_size
            total += size
            if size > PAGES_FILE_LIMIT:
                msg = f"{p.relative_to(root)} is over GitHub Pages' 100 MB file limit"
                raise SystemExit(msg)
    print(f"repository size: {total / 1024 / 1024:.0f} MiB")
    if total > PAGES_SITE_WARN:
        print("warning: close to GitHub Pages' 1 GB site limit", file=sys.stderr)


def main() -> None:
    if len(sys.argv) < 3:
        raise SystemExit(__doc__)
    root = Path(sys.argv[1]).resolve()
    incoming = [Path(p).resolve() for p in sys.argv[2:]]
    root.mkdir(parents=True, exist_ok=True)
    add_binaries(root, incoming)
    add_sources(root, incoming)
    regenerate(root)
    check_sizes(root)


if __name__ == "__main__":
    main()
