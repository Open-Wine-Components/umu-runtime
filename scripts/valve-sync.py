#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Follow a new Valve steamrt4 release: update packages.list and our forks.

Usage: valve-sync.py [--version VERSION] [--dry-run]

Run from the top of a full clone of umu-runtime (not a shallow one: the forks
are git subtrees). Does what docs/updating-from-valve.md steps 1-5 describe:

  1. Read Valve's latest steamrt4 version. If packages.list already names it,
     print "up to date" and stop.
  2. Compare the sources Valve builds itself between the old and new image:
     packages Valve dropped are removed from packages.list, new ones are
     added (stage 2 if they build-depend on one of our packages, else 1).
  3. Bump "# image-version" in packages.list.
  4. For each fork whose upstream version changed (steam-runtime-tools ->
     umu-runtime-tools/, steamrt -> umurt/): pull Valve's tag with
     "git subtree merge --squash". Conflicts are resolved by taking Valve's
     side of each conflicting hunk only (our other changes in the file stay),
     then scripts/rebrand.py renames Valve's new code. Programs that don't call
     _srt_setenv_apply_umu_aliases () get the call before they first save
     their environment. A new changelog entry goes on top.
  5. Checks, any of which stops the update: no conflict markers are left, every
     program calls the umu aliases, rebrand.py --check reports no Steam or
     Valve name it didn't report before, and every copyright, author and
     signature line naming Steam or Valve in Valve's code is still there.

Everything is committed locally; nothing is pushed. Prints "version=<new>"
and "changed=true|false" lines for GitHub Actions ($GITHUB_OUTPUT gets them
too). With --dry-run, the work happens on a detached HEAD and is thrown away.
"""

from __future__ import annotations

import argparse
import gzip
import os
import re
import subprocess
import sys
import tempfile
import urllib.request
from email.utils import formatdate, parsedate_to_datetime
from pathlib import Path

VALVE = "https://repo.steampowered.com/steamrt4/images"
GITLAB = "https://gitlab.steamos.cloud/steamrt"
MAINTAINER = "Open-Wine-Components <umu-runtime@users.noreply.github.com>"

# Valve project -> (our folder, our source package name, tag format)
FORKS = {
    "steam-runtime-tools": ("umu-runtime-tools", "umu-runtime-tools", "v{}"),  # rebrand:keep
    "steamrt": ("umurt", "umurt", "steamrt/{}"),  # rebrand:keep
}

# The sources Valve builds itself (docs/updating-from-valve.md, step 2)
VALVE_BUILT = re.compile(
    r"(steamrt|srt)"  # rebrand:keep
)
VALVE_PROJECTS = {
    "steamrt", "steam-runtime-tools", "steamrt-archive-keyring",  # rebrand:keep
    "steamrt-updatelevel", "deb-build-snapshot",  # rebrand:keep
}

ALIAS_CALL = "_srt_setenv_apply_umu_aliases ();"
ALIAS_ANCHORS = ("g_get_environ ()", "_srt_setenv_disable_gio_modules ();")


def log(msg: str) -> None:
    print(msg, file=sys.stderr, flush=True)


def git(*args: str, check: bool = True, capture: bool = True) -> str:
    result = subprocess.run(
        ["git", *args], check=False, text=True,
        stdout=subprocess.PIPE if capture else None,
    )
    if check and result.returncode:
        raise SystemExit(f"git {' '.join(args)} failed ({result.returncode})")
    return result.stdout or ""


def fetch(url: str) -> bytes:
    req = urllib.request.Request(url, headers={"User-Agent": "umu-runtime valve-sync"})
    with urllib.request.urlopen(req, timeout=120) as resp:
        return resp.read()


def version_key(v: str) -> list[int]:
    return [int(x) for x in v.split(".")]


def parse_sources(version: str) -> dict[str, dict[str, str]]:
    """Source package name -> its Sources fields (Version, Binary, Build-Depends)."""
    text = gzip.decompress(fetch(f"{VALVE}/{version}/sources/Sources.gz")).decode()
    sources: dict[str, dict[str, str]] = {}
    for stanza in text.split("\n\n"):
        fields: dict[str, str] = {}
        key = None
        for line in stanza.splitlines():
            if line[:1] in (" ", "\t") and key:
                fields[key] += " " + line.strip()
            elif ":" in line:
                key, _, value = line.partition(":")
                fields[key] = value.strip()
        if "Package" in fields:
            sources[fields["Package"]] = fields
    return sources


def valve_built(sources: dict[str, dict[str, str]]) -> dict[str, str]:
    return {
        name: f["Version"]
        for name, f in sources.items()
        if VALVE_BUILT.search(f.get("Version", "")) or name in VALVE_PROJECTS
    }


class PackagesList:
    """packages.list: "# image-version" plus "source stage mode  # [upstream]" lines."""

    def __init__(self, path: Path) -> None:
        self.path = path
        self.lines = path.read_text().splitlines()

    @property
    def image_version(self) -> str:
        for line in self.lines:
            if m := re.match(r"#\s*image-version\s+(\S+)", line):
                return m.group(1)
        raise SystemExit("packages.list has no '# image-version' line")

    @image_version.setter
    def image_version(self, version: str) -> None:
        self.lines = [
            re.sub(r"(#\s*image-version\s+)\S+", rf"\g<1>{version}", line)
            for line in self.lines
        ]

    def entries(self) -> list[tuple[int, str, int, str, str]]:
        """(line index, source, stage, mode, upstream name)."""
        out = []
        for i, line in enumerate(self.lines):
            body, _, comment = line.partition("#")
            parts = body.split()
            if len(parts) != 3:
                continue
            m = re.search(r"\[([^\]]+)\]", comment)
            out.append((i, parts[0], int(parts[1]), parts[2], m.group(1) if m else parts[0]))
        return out

    def save(self) -> None:
        self.path.write_text("\n".join(self.lines) + "\n")


def update_packages_list(
    plist: PackagesList, old: dict, new: dict, old_built: dict, new_built: dict
) -> list[str]:
    notes = []
    entries = plist.entries()
    upstreams = {e[4] for e in entries}

    # Valve dropped it: remove our line (forks and skipped ones stay)
    drop = [
        e for e in entries
        if e[4] in old_built and e[4] not in new_built and e[3] in ("rebuild", "patch")
    ]
    for i, source, *_ in sorted(drop, reverse=True):
        del plist.lines[i]
        notes.append(f"removed {source} (no longer in Valve's image)")

    # New in Valve's list: rebuild it, after any of our packages it build-depends on
    ours_binaries: dict[str, int] = {}
    for _, source, stage, _mode, upstream in plist.entries():
        for binary in new.get(upstream, {}).get("Binary", "").replace(",", " ").split():
            ours_binaries[binary] = stage
    for source in sorted(set(new_built) - set(old_built) - upstreams):
        deps = re.findall(r"([a-z0-9][a-z0-9+.-]+)", new[source].get("Build-Depends", ""))
        stage = max([ours_binaries[d] + 1 for d in deps if d in ours_binaries] or [1])
        plist.lines.append(f"{source:<23} {stage}  rebuild")
        notes.append(f"added {source} (stage {stage}, new in Valve's image)")
    return notes


def merge_changelogs(ours: str, theirs: str) -> str:
    """Every entry of both debian/changelogs once, sorted by date, newest first."""
    def entries(text: str) -> list[str]:
        out, current = [], []
        for line in text.splitlines(keepends=True):
            if line[:1] not in (" ", "\t", "\n") and current:
                out.append("".join(current).rstrip("\n") + "\n\n")
                current = []
            current.append(line)
        if current:
            out.append("".join(current).rstrip("\n") + "\n\n")
        return [e for e in out if e.strip()]

    def date(entry: str) -> float:
        m = re.search(r"^ -- .*?>  (.+)$", entry, re.M)
        try:
            return parsedate_to_datetime(m.group(1)).timestamp() if m else 0.0
        except (TypeError, ValueError):
            return 0.0

    seen, merged = set(), []
    for entry in entries(ours) + entries(theirs):
        if entry.splitlines()[0] not in seen:
            seen.add(entry.splitlines()[0])
            merged.append(entry)
    return "".join(sorted(merged, key=date, reverse=True)).rstrip("\n") + "\n"


def resolve_conflicts_towards_valve() -> list[str]:
    """Resolve every unmerged path: Valve's side of conflicting hunks only."""
    unmerged: dict[str, set[int]] = {}
    for line in git("ls-files", "-u", "-z").split("\0"):
        if line:
            meta, path = line.split("\t", 1)
            unmerged.setdefault(path, set()).add(int(meta.split()[2]))
    resolved = []
    for path, stages in sorted(unmerged.items()):
        if path.endswith("debian/changelog") and stages >= {2, 3}:
            # History, not code: keep every entry of both, newest first
            Path(path).write_text(merge_changelogs(
                git("show", f":2:{path}"), git("show", f":3:{path}")))
            git("add", "--", path)
            resolved.append(f"{path}: entries of both kept, newest first")
        elif stages >= {2, 3}:
            with tempfile.TemporaryDirectory() as tmp:
                files = {}
                for stage, name in ((1, "base"), (2, "ours"), (3, "theirs")):
                    files[name] = Path(tmp, name)
                    blob = git("show", f":{stage}:{path}", check=False) if stage in stages else ""
                    files[name].write_text(blob)
                merged = subprocess.run(
                    ["git", "merge-file", "-p", "--theirs",
                     str(files["ours"]), str(files["base"]), str(files["theirs"])],
                    check=False, text=True, stdout=subprocess.PIPE,
                ).stdout
            Path(path).write_text(merged)
            git("add", "--", path)
            resolved.append(f"{path}: conflicting hunks taken from Valve")
        elif 3 in stages:  # we deleted or renamed it, Valve changed it
            git("checkout", "--theirs", "--", path)
            git("add", "--", path)
            resolved.append(f"{path}: Valve's version (removed on our side)")
        else:  # Valve deleted it, we changed it
            git("rm", "-q", "--", path)
            resolved.append(f"{path}: removed (Valve deleted it)")
    return resolved


def rebrand_names(folders: list[str]) -> set[str]:
    out = subprocess.run(
        [sys.executable, "scripts/rebrand.py", "--check", *folders],
        check=False, text=True, stdout=subprocess.PIPE,  # exits 1 if any name is left
    ).stdout
    return {m.group(1) for m in re.finditer(r"^\s*\d+\s+(.+?)\s*$", out, re.M)}


ATTRIBUTION = re.compile(
    r"(?i)copyright|©|spdx-filecopyrighttext|\bauthors?\b|@author|written by"
    r"|^\s*-- .*<[^>]*@[^>]*>"
)


def attribution_lines(tree: str) -> dict[str, int]:
    """Copyright, author and signature lines naming Steam or Valve in tree."""
    counts: dict[str, int] = {}
    for path in git("ls-tree", "-r", "--name-only", "-z", tree).split("\0"):
        if not path:
            continue
        blob = subprocess.run(["git", "cat-file", "blob", f"{tree}:{path}"],
                              stdout=subprocess.PIPE, check=False).stdout
        try:
            text = blob.decode()
        except UnicodeDecodeError:
            continue
        for line in text.splitlines():
            if ATTRIBUTION.search(line) and re.search(r"(?i)steam|valve", line):
                counts[line.strip()] = counts.get(line.strip(), 0) + 1
    return counts


def add_missing_alias_calls(folder: str) -> list[str]:
    """Programs (they call _srt_setenv_disable_gio_modules) must apply the aliases."""
    programs = [
        p for p in git("grep", "-l", "_srt_setenv_disable_gio_modules ();", "--", folder,
                       check=False).split()
        if "/tests/" not in p
    ]
    fixed = []
    for path in programs:
        text = Path(path).read_text()
        if ALIAS_CALL in text:
            continue
        # In main (), before the program first saves its environment
        m = re.search(r"^main\s*\(", text, re.M)
        start = m.end() if m else 0
        positions = [i for a in ALIAS_ANCHORS if (i := text.find(a, start)) >= 0]
        if not positions:
            continue  # reported by the check below
        first = min(positions)
        line_start = text.rfind("\n", 0, first) + 1
        indent = re.match(r"[ \t]*", text[line_start:]).group(0)
        Path(path).write_text(text[:line_start] + indent + ALIAS_CALL + "\n" + text[line_start:])
        fixed.append(path)
    return fixed


def update_fork(project: str, new_version: str, names_before: set[str]) -> list[str]:
    folder, package, tag_format = FORKS[project]
    tag = tag_format.format(new_version)
    notes = [f"{folder}: updated to upstream {project} {tag}"]
    log(f":: {folder}: merging {project} {tag}")
    git("fetch", "-q", f"{GITLAB}/{project}.git", f"refs/tags/{tag}")
    upstream = git("rev-parse", "FETCH_HEAD^{commit}").strip()
    message = f"Update {folder} to upstream {project} {tag}"

    # What "git subtree merge --squash" does, without needing git-subtree: a
    # squash commit with Valve's tree, on top of the previous squash commit for
    # this folder (so "git subtree pull" keeps working), merged into the folder.
    previous = git("log", "-1", "--format=%H", f"--grep=^git-subtree-dir: {folder}/*$",
                   "HEAD").strip()
    if not previous:
        raise SystemExit(f"no earlier git subtree squash commit for {folder}")
    old_split = re.search(r"git-subtree-split: (\w+)",
                          git("log", "-1", "--format=%B", previous)).group(1)
    squash = git(
        "commit-tree", f"{upstream}^{{tree}}", "-p", previous, "-m",
        f"Squashed '{folder}/' changes from {old_split[:10]}..{upstream[:10]}\n\n"
        f"git-subtree-dir: {folder}\ngit-subtree-split: {upstream}\n",
    ).strip()
    merged = subprocess.run(
        ["git", "merge", "-q", "--no-ff", f"-Xsubtree={folder}", "-m", message, squash],
        check=False, text=True,
    )
    if merged.returncode:
        if not git("ls-files", "-u"):
            raise SystemExit(f"merging {project} {tag} into {folder} failed without conflicts")
        resolved = resolve_conflicts_towards_valve()
        for r in resolved:
            log(f"   conflict: {r}")
        notes += [f"  conflict resolved: {r}" for r in resolved]
        git("commit", "-q", "--no-edit", "-m",
            message + "\n\nConflicts resolved towards Valve:\n" +
            "\n".join(f"- {r}" for r in resolved))

    # Rename Valve's new code, apply the aliases everywhere
    subprocess.run([sys.executable, "scripts/rebrand.py", folder], check=True)
    for path in add_missing_alias_calls(folder):
        notes.append(f"  added the umu alias call to {path}")

    # Changelog entry on top
    changelog = Path(folder, "debian/changelog")
    changelog.write_text(
        f"{package} ({new_version}+umu4.1) umurt4; urgency=medium\n\n"
        f"  * Update to upstream {project} {tag}.\n\n"  # rebrand:keep
        f" -- {MAINTAINER}  {formatdate(localtime=False, usegmt=False)}\n\n"
        + changelog.read_text()
    )

    # Checks
    markers = git("grep", "-n", "-E", "^(<<<<<<<|>>>>>>>) ", "--", folder, check=False)
    if markers:
        raise SystemExit(f"conflict markers left in {folder}:\n{markers}")
    missing = [p for p in git("grep", "-l", "_srt_setenv_disable_gio_modules ();", "--",
                              folder, check=False).split()
               if "/tests/" not in p and ALIAS_CALL not in Path(p).read_text()]
    if missing:
        raise SystemExit(f"programs without the umu alias call: {missing}")
    new_names = rebrand_names([folder]) - names_before
    if new_names:
        raise SystemExit(f"{folder}: Steam/Valve names no rename rule covers: "
                         f"{sorted(new_names)}; add rules to scripts/rebrand.py")

    git("add", "-A", "--", folder)
    valve_tree = attribution_lines(f"{squash}^{{tree}}")
    our_tree = attribution_lines(git("write-tree", f"--prefix={folder}/").strip())
    lost = sorted(line for line, n in valve_tree.items() if our_tree.get(line, 0) < n)
    if lost:
        raise SystemExit(f"{folder}: copyright or author lines naming Steam/Valve were "
                         "changed or lost:\n  " + "\n  ".join(lost[:20]))
    git("commit", "-q", "-m", f"{folder}: rename Valve's new code, changelog {new_version}+umu4.1")
    return notes


def output(**values: str) -> None:
    for key, value in values.items():
        print(f"{key}={value}")
    if path := os.environ.get("GITHUB_OUTPUT"):
        with open(path, "a") as f:
            for key, value in values.items():
                f.write(f"{key}={value}\n")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--version", help="Valve version to follow (default: latest)")
    parser.add_argument("--dry-run", action="store_true",
                        help="do everything on a detached HEAD, then throw it away")
    args = parser.parse_args()

    if git("status", "--porcelain", "--untracked-files=no"):
        raise SystemExit("the working tree has uncommitted changes")
    if git("rev-parse", "--is-shallow-repository").strip() == "true":
        raise SystemExit("needs a full clone (the forks are git subtrees)")

    plist = PackagesList(Path("packages.list"))
    current = plist.image_version
    latest = args.version or fetch(f"{VALVE}/latest-public-beta.txt").decode().strip()
    log(f":: ours {current}, Valve's {latest}")
    if version_key(latest) <= version_key(current):
        log(":: up to date")
        output(changed="false", version=current)
        return

    start = git("rev-parse", "HEAD").strip()
    branch = git("symbolic-ref", "-q", "--short", "HEAD", check=False).strip() or start
    if args.dry_run:
        git("checkout", "-q", "--detach")
    try:
        old, new = parse_sources(current), parse_sources(latest)
        old_built, new_built = valve_built(old), valve_built(new)
        names_before = rebrand_names(["umu-runtime-tools", "umurt", "flatdeb-umu"])

        notes = []
        for project, (folder, _package, _tag) in FORKS.items():
            ours = Path(folder, "debian/changelog").read_text().split("(", 1)[1].split("+umu")[0]
            theirs = new.get(project, {}).get("Version")
            if theirs and theirs != ours:
                notes += update_fork(project, theirs, names_before)
            else:
                log(f":: {folder}: upstream {project} {ours} unchanged")

        plist = PackagesList(Path("packages.list"))
        notes += update_packages_list(plist, old, new, old_built, new_built)
        plist.image_version = latest
        plist.save()
        git("commit", "-q", "-a", "-m",
            f"Follow Valve steamrt4 {latest}\n\n" + "\n".join(f"- {n}" for n in notes or
                                                              ["no package or fork changes"]))
        log(git("log", "--oneline", f"{start}..HEAD"))
        for n in notes:
            log(f"   {n}")
        output(changed="true", version=latest)
    finally:
        if args.dry_run:
            subprocess.run(["git", "merge", "--abort"], check=False,
                           stderr=subprocess.DEVNULL)
            git("checkout", "-q", "-f", branch, check=False)


if __name__ == "__main__":
    main()
