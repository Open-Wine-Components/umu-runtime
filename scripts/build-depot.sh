#!/bin/bash
# SPDX-License-Identifier: MIT
#
# Assemble UmuLinuxRuntime_4 (the archive umu-launcher downloads) from a
# Platform image and relocatable pressure-vessel builds, with
# umu-runtime-tools' populate-depot.py, as Valve does for
# SteamLinuxRuntime_4. Runs in a debian:trixie container.
#
# Usage: build-depot.sh VARIANT IMAGEDIR PVDIR OUTDIR
#   VARIANT   x86 (amd64,i386 image: UmuLinuxRuntime_4.tar.xz) or
#             arm64 (arm64 image: UmuLinuxRuntime_4-arm64.tar.xz)
#   IMAGEDIR  build-image.sh output: Platform *-runtime.tar.gz and
#             *-buildid.txt
#   PVDIR     build-pressure-vessel.sh output: pressure-vessel-bin.tar.gz
#             (amd64,i386) and, if present, pressure-vessel-arm64.tar.gz.
#             Like Valve's, each archive carries both.
#   OUTDIR    receives the .tar.xz, its .VERSIONS.txt and a .sh launcher

set -euo pipefail
variant=${1:?usage: build-depot.sh VARIANT IMAGEDIR PVDIR OUTDIR}
imagedir=$(realpath "${2:?IMAGEDIR}")
pvdir=$(realpath "${3:?PVDIR}")
out=${4:?OUTDIR}
here=$(cd "$(dirname "$0")/.." && pwd)

case "$variant" in
    (x86)
        arches=amd64,i386
        # umu-launcher expects the top directory to match the archive name.
        archive=UmuLinuxRuntime_4.tar.xz
        pv_main=$pvdir/pressure-vessel-bin.tar.gz
        pv_foreign=(arm64="$pvdir/pressure-vessel-arm64.tar.gz")
        ;;
    (arm64)
        arches=arm64
        archive=UmuLinuxRuntime_4-arm64.tar.xz
        pv_main=$pvdir/pressure-vessel-arm64.tar.gz
        pv_foreign=(amd64="$pvdir/pressure-vessel-bin.tar.gz")
        ;;
    (*)
        echo "unknown variant $variant" >&2
        exit 2
        ;;
esac

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
apt-get install -y -qq --no-install-recommends \
    ca-certificates pigz python3 python3-vdf tar xz-utils >/dev/null

prefix=$imagedir/com.owc.UmuRuntime.Platform-$arches-umurt4
if [ -e "$prefix-buildid.txt" ]; then
    build_id=$(cat "$prefix-buildid.txt")
else
    # Images from before build-image.sh wrote -buildid.txt: the version is
    # also in the image's os-release.
    build_id=$(sed -n 's/^BUILD_ID="\{0,1\}\([^"]*\)"\{0,1\}$/\1/p' "$prefix.os-release.txt")
    echo "$build_id" > "$prefix-buildid.txt"
fi
# The entry-point scripts come from umu-runtime-tools, like pressure-vessel.
scripts_version=$(sed -n '1s/^[^(]*(\([^)]*\)).*/\1/p' "$here/umu-runtime-tools/debian/changelog")
echo "Assembling $archive $build_id"

foreign_opts=()
for f in "${pv_foreign[@]}"; do
    if [ -e "${f#*=}" ]; then
        foreign_opts+=(--pressure-vessel-foreign="$f")
    else
        echo "warning: ${f#*=} not found; leaving it out" >&2
    fi
done

mkdir -p "$out"
out=$(realpath "$out")
# populate-depot.py hard-links the image into its cache, so work next to
# the output (keep IMAGEDIR and OUTDIR on one filesystem).
work=$(mktemp -d "$out/.depot.XXXXXX")
trap 'rm -rf "$work"' EXIT
cd "$work"

python3 "$here/umu-runtime-tools/subprojects/container-runtime/populate-depot.py" \
    --architecture="$arches" \
    --cache="$work/cache" \
    --depot="$work/${archive%.tar.xz}" \
    --depot-archive="$out/$archive" \
    --depot-version="$build_id" \
    --pressure-vessel-archive="$pv_main" \
    --scripts-version="$scripts_version" \
    "${foreign_opts[@]}" \
    --toolmanifest \
    --versioned-directories \
    umurt4="{\"path\": \"$imagedir\", \"architecture\": \"$arches\", \"version\": \"$build_id\"}"

ls -la "$out"
