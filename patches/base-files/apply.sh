#!/bin/bash
# SPDX-License-Identifier: MIT
# Rebrand base-files: os-release, dpkg vendor, issue and motd say umurt.
# Run from the unpacked source tree by scripts/build-package.sh.
set -euo pipefail

repo=https://github.com/Open-Wine-Components/umu-runtime

git_mv() { if [ -e "$1" ]; then mv "$1" "$2"; fi; }
git_mv origins/steamrt origins/umurt

# Upstream CI and git-buildpackage settings point at Valve's infrastructure.
rm -f debian/gitlab-ci.yml debian/gbp.conf

# debian/changelog keeps upstream history; everything else is rebranded.
grep -rlI -i -E 'steam|valve' . --exclude=changelog | while read -r f; do
    sed -i -E \
        -e "s#https?://(www|store)\.steampowered\.com/?#$repo#g" \
        -e "s#https?://help\.steampowered\.com/?#$repo/issues#g" \
        -e "s#https://github\.com/ValveSoftware/steam-runtime/issues#$repo/issues#g" \
        -e 's/SteamRT/UmuRT/g; s/steamrt/umurt/g; s/STEAMRT/UMURT/g' \
        -e 's/Steam Runtime/Umu Runtime/g' \
        -e 's/Steam/Umu/g; s/steam/umu/g; s/STEAM/UMU/g' \
        -e 's/ValveSoftware/Open-Wine-Components/g' \
        -e 's/Valve/OWC/g; s/valve/owc/g; s/VALVE/OWC/g' \
        "$f"
done

if grep -rnI -i -E 'steam|valve' . --exclude=changelog; then
    echo "base-files: steam/valve references left after rebranding" >&2
    exit 1
fi
