#!/usr/bin/python3
# SPDX-License-Identifier: MIT
"""Rebrand an imported upstream folder from Steam/Valve to umu/OWC.

Usage: rebrand.py [--check] FOLDER...

Rewrites file contents and renames files/directories in place. It is meant
to be re-run after every upstream merge (git subtree pull), so the rules
must be idempotent.

Three kinds of names are deliberately left alone (see docs/rebrand.md):
  * copyright and license text, and upstream changelog history;
  * interfaces that GE-Proton, games or the real Steam client use
    (STEAM_COMPAT_*, SteamAppId, ...). Our programs accept umu aliases for
    these instead (UMU_COMPAT_*, ...);
  * names of Valve's Steam client, hardware and third-party APIs
    (~/.steam, steam://, Steam Deck, VK_LAYER_VALVE_*, SteamOS, ...).

With --check, nothing is changed; remaining steam/valve names that no rule
covers are printed and the exit status is 1 if there are any.
"""

import re
import sys
from pathlib import Path

REPO = "https://github.com/Open-Wine-Components/umu-runtime"
PAGES = "https://open-wine-components.github.io/umu-runtime"

# Files whose content is history or legal text: never edited.
SKIP_FILE = re.compile(
    r"(^|/)(LICENSES/|COPYING|LICENSE|debian/copyright$|debian/changelog$"
    r"|(AUTHORS|CREDITS|THANKS|CONTRIBUTORS|MAINTAINERS)(\.\w+)?$"
    r"|\.reuse/dep5$|NEWS$|.*\.(png|jpg|gif|ico|gpg|gz|xz|bz2|zst|tar|so|a|o|deb|pyc)$)"
)
# Lines with copyright, SPDX or author attribution are never edited: Valve's
# and Steam's names stay in copyright notices, author and maintainer credits,
# and changelog-style signatures (" -- Name <address>  date").
# Lines marked "rebrand:keep" (e.g. the umu alias code naming the upstream
# variables it maps) are never edited either.
SKIP_LINE = re.compile(
    r"(?i)copyright|SPDX-FileCopyrightText|©|rebrand:keep"
    r"|\bauthors?\b|@author|\bmaintainers?:|original-maintainer|\buploaders?:"
    r"|\bcontributors?\b|\bcredits?\b|written by|^\s*-- .*<[^>]*@[^>]*>"
)
# A copyright notice can go on over several lines (" *   2020 Valve
# Corporation"): after a copyright line, comment lines that start with a year
# or name a person or company are part of the notice too.
NOTICE_GOES_ON = re.compile(
    r"^\s*(?:\*|#|//|;|--|dnl)?\s*"
    r"(?:\d{4}\b|.*<[^>]*@[^>]*>\s*$|.*\b(?:Corporation|Corp\.|Ltd\.?|LLC|Inc\.?|GmbH)\s*$)"
)
NOTICE_START = re.compile(r"(?i)copyright|SPDX-FileCopyrightText|©")

# Interfaces and real-Steam/Valve names that keep their spelling. Matched
# text is shielded from the rename rules below.
KEEP = [
    # People's and teams' e-mail addresses
    r"[\w.+-]+@(?:[\w-]+\.)*(?:valvesoftware|steampowered)\.com",
    # Interfaces used by Proton, games and the Steam client.
    r"STEAM_COMPAT_\w+", r"\bSteam(App|Game)Id\b", r"\bSteamAppUser\b",
    r"\bSTEAM_ZENITY\w*", r"\bSTEAM_CLIENT_\w+", r"\bSTEAMSCRIPT\w*",
    r"\bSTEAM_RUNTIME\b(?!_)", r"\bSTEAM_RUNTIME_(SCOUT|PREFER_HOST_LIBRARIES|HEAVY)\w*",
    r"\bSTEAM_GAME\b", r"\bSteamGameId\b", r"\bSTEAM_LD_\w+",
    # The real Steam client, its files and its packaging.
    r"\.steam(?![\w-])", r"\bshare/Steam\b", r"/(usr/bin|usr/games|app/bin)/steam(?![\w-])",
    r"\bsteam\.(desktop|sh|pipe)\b", r"\bsteam://", r"x-scheme-handler/steam",
    r"\bsteamapps\b", r"\bSteamApps\b", r"\bubuntu12_(32|64)(/steam-runtime\w*)?",
    # The Steam client's own LD_LIBRARY_PATH runtime ("scout"): the bare name
    # steam-runtime (not steam-runtime-tools etc.) and its version prefix.
    r"(?<![\w-])steam-runtime(?![\w-])", r"\bsteam-runtime_(?=[\d\"])",
    r"\bsteamwebhelper\b", r"\bsteam-launch-wrapper\b", r"\bsteam-launcher\b",
    # Valve's key files, kept for upstream suites (umurt4 uses ours instead).
    r"\b[0-9a-f]{8}-(steam-runtime|valve-archive|valve-steam)[\w-]*\.gpg\b",
    r"\bvalve-(archive|steam)-keyring\.gpg\b",
    r"\bcom\.valvesoftware\.Steam\b(?![A-Za-z])", r"\bsteam-snap\b", r"STEAMSNAP\w*",
    r"\bsteam_appid\b", r"\bsteam_api\w*", r"gameoverlayrenderer", r"steam_gameoverlay\w*",
    r"\bSteamworks\b", r"steamgames\.com", r"(store|help|partner)\.steampowered\.com",
    r"ValveSoftware/steam-(for-linux|devices)", r"\bsteam-(for-linux|devices)\b",
    # Valve hardware, SteamOS and third-party API names.
    r"\bSteamOS\b", r"\bsteamos\b(?!\.cloud)", r"\bSteam ?Deck\b", r"\bsteam_deck\w*",
    r"\bVK_\w*VALVE\w*", r"\b(VENDOR|PRODUCT)_VALVE\w*", r"\bSteam Controller\b",
    # Upstream infrastructure we still build with (Valve's public SDK images).
    r"registry\.gitlab\.steamos\.cloud/\S*", r"docker\.internal\.steamos\.cloud/\S*",
    # Version suffixes from upstream's version history, e.g. 1.2-3+steamrt4.1
    # or 6.5ubuntu6.8+steamrt1.2: rewriting them would change how versions
    # sort and break versioned dependencies.
    r"(?<=[\w.])[+~](b?srt|steamrt)\d[\w.~+]*",
    # Upstream documentation and history: links to specific upstream issues
    # and merge requests, and short references such as steamrt/tasks#341.
    r"github\.com/ValveSoftware/steam-runtime/blob/\S*",
    r"https?://gitlab\.steamos\.cloud/\S*/-/(issues|merge_requests|commit|blob|tree)/\S+",
    r"https?://github\.com/ValveSoftware/\S*/(issues|pull)/\d+\S*",
    r"[\w./-]*(?i:steam)[\w./-]*[#!]\d+",
]

# Ordered rewrite rules applied outside KEEP matches.
RULES = [
    # URLs first, before the generic name rules touch them.
    (r"https://gitlab\.steamos\.cloud/steamrt/[\w./-]*?/-/issues\b", f"{REPO}/issues"),
    (r"https://gitlab\.steamos\.cloud/steamrt/[\w.-]+(\.git)?", REPO),
    (r"gitlab\.steamos\.cloud/steamrt/[\w.-]+", REPO.removeprefix("https://")),
    (r"https://github\.com/ValveSoftware/steam-runtime/issues\b", f"{REPO}/issues"),
    (r"https?://repo\.steampowered\.com/steamrt(\w*)", rf"{PAGES}/umurt\1"),
    (r"repo\.steampowered\.com", PAGES.removeprefix("https://")),
    (r"debuginfod\.steamos\.cloud", "debuginfod.invalid"),
    # Reverse-DNS names (D-Bus, Flatpak, OCI).
    (r"com\.valvesoftware\.SteamRuntime", "com.owc.UmuRuntime"),
    (r"com\.valvesoftware\.steamruntime", "com.owc.umuruntime"),
    (r"com\.steampowered\.PressureVessel", "com.owc.umu.PressureVessel"),
    (r"com\.steampowered\.App", "com.owc.umu.App"),
    (r"com\.steampowered", "com.owc.umu"),
    (r"com\.valvesoftware", "com.owc"),
    # Product names.
    (r"SteamLinuxRuntime", "UmuLinuxRuntime"),
    (r"Steam Linux Runtime", "Umu Linux Runtime"),
    (r"steam-linux-runtime", "umu-linux-runtime"),
    (r"STEAM_LINUX_RUNTIME", "UMU_LINUX_RUNTIME"),
    (r"Steam Runtime", "Umu Runtime"),
    (r"SteamRT", "UmuRT"), (r"Steamrt", "Umurt"), (r"steamrt", "umurt"), (r"STEAMRT", "UMURT"),
    (r"steam-runtime", "umu-runtime"), (r"steam_runtime", "umu_runtime"),
    (r"SteamRuntime", "UmuRuntime"), (r"STEAM_RUNTIME", "UMU_RUNTIME"),
    (r"flatdeb-steam", "flatdeb-umu"),
    (r"Valve Software LLC", "Open-Wine-Components"),
]

KEEP_RE = re.compile("|".join(f"(?:{k})" for k in KEEP))
RULES_RE = [(re.compile(p), r) for p, r in RULES]
LEFTOVER = re.compile(r"(?i)steam|valve")


def rewrite(text: str) -> str:
    out = []
    in_notice = False
    for line in text.splitlines(keepends=True):
        in_notice = bool(NOTICE_START.search(line)) or (
            in_notice and bool(NOTICE_GOES_ON.match(line))
        )
        if in_notice or SKIP_LINE.search(line) or not LEFTOVER.search(line):
            out.append(line)
            continue
        pieces = []
        pos = 0
        for m in KEEP_RE.finditer(line):
            pieces.append((line[pos:m.start()], True))
            pieces.append((m.group(0), False))
            pos = m.end()
        pieces.append((line[pos:], True))
        new = []
        for chunk, editable in pieces:
            if editable:
                for rx, repl in RULES_RE:
                    chunk = rx.sub(repl, chunk)
            new.append(chunk)
        out.append("".join(new))
    return "".join(out)


def rename_path(rel: str) -> str:
    """New basename for the file at relative path rel (same rules as text)."""
    return Path(rewrite(rel)).name


def leftovers(text: str) -> list[str]:
    found = []
    in_notice = False
    for line in text.splitlines():
        in_notice = bool(NOTICE_START.search(line)) or (
            in_notice and bool(NOTICE_GOES_ON.match(line))
        )
        if in_notice or SKIP_LINE.search(line):
            continue
        stripped = KEEP_RE.sub("", line)
        found += re.findall(r"[\w.:/-]*(?i:steam|valve)[\w.-]*", stripped)
    return found


def main() -> None:
    args = sys.argv[1:]
    check = "--check" in args
    folders = [Path(a) for a in args if a != "--check"]
    counts: dict[str, int] = {}
    changed = 0
    for folder in folders:
        for path in sorted(folder.rglob("*")):
            if ".git" in path.parts:
                continue
            if path.is_symlink():
                target = str(path.readlink())
                new_target = rewrite(target)
                if new_target != target and not check:
                    path.unlink()
                    path.symlink_to(new_target)
                    changed += 1
                continue
            if not path.is_file():
                continue
            rel = path.as_posix()
            if SKIP_FILE.search(rel):
                continue
            try:
                text = path.read_text(encoding="utf-8")
            except (UnicodeDecodeError, OSError):
                continue
            if check:
                for tok in leftovers(text):
                    counts[tok] = counts.get(tok, 0) + 1
                continue
            new = rewrite(text)
            if new != text:
                path.write_text(new, encoding="utf-8")
                changed += 1
        if not check:
            # Rename deepest paths first so parents are renamed after children.
            for path in sorted(folder.rglob("*"), key=lambda p: -len(p.parts)):
                new_name = rename_path(path.as_posix())
                if new_name != path.name:
                    target = path.with_name(new_name)
                    if target.exists():
                        msg = f"cannot rename {path}: {target} exists"
                        raise SystemExit(msg)
                    path.rename(target)
                    changed += 1
    if check:
        for tok, n in sorted(counts.items(), key=lambda kv: -kv[1]):
            print(f"{n:6} {tok}")
        sys.exit(1 if counts else 0)
    print(f"{changed} files/paths changed", file=sys.stderr)


if __name__ == "__main__":
    main()
