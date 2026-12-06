#!/bin/bash
# SPDX-License-Identifier: MIT
#
# Build the umurt4 Platform (and optionally Sdk) images with flatdeb-umu.
# Runs inside a debian:trixie container with /dev/kvm available (debos
# runs its steps in a fakemachine VM).
#
# Usage: build-image.sh OUTDIR
#
# Environment:
#   ARCHES     flatdeb architectures, e.g. amd64,i386 (default) or arm64
#   SDK        1 to also build the Sdk image (default 0)
#   REVISION   our build number on top of Valve's image (default 1)
#   BUILD_ID   image version (default: Valve's image version from
#              packages.list, plus .REVISION, e.g. 4.0.20261110.268882.1)
#
# The version follows Valve's: the steamrt4 release that Steam runs Proton
# (including bleeding-edge) in, with one more number for our rebuilds of it.
# umu-launcher compares versions as dot-separated integers, so this sorts
# above Valve's version and our earlier rebuilds, and below Valve's next
# release.
#
# OUTDIR receives the *-runtime.tar.gz and mtree / manifest files that
# populate-depot.py needs.

set -euo pipefail
out=${1:?usage: build-image.sh OUTDIR}
here=$(cd "$(dirname "$0")/.." && pwd)
arches=${ARCHES:-amd64,i386}
valve_version=$(awk '$1 == "#" && $2 == "image-version" { print $3 }' "$here/packages.list")
build_id=${BUILD_ID:-$valve_version.${REVISION:-1}}
case "$build_id" in
    (*[!0-9.]* | .* | *. | *..*)
        echo "BUILD_ID must be dot-separated numbers: $build_id" >&2
        exit 1
        ;;
esac
echo "Building umurt4 image $build_id"

export DEBIAN_FRONTEND=noninteractive
apt-get update -qq
# flatdeb's documented dependencies (subprojects/flatdeb/README), with
# debos' Recommends: its fakemachine VM needs a kernel, and the build uses
# mkfs.ext4 and friends for scratch space.
apt-get install -y -qq --no-install-recommends \
    binutils ca-certificates cpp debootstrap dpkg-dev flatpak \
    flatpak-builder gir1.2-ostree-1.0 gpg libarchive-tools mmdebstrap \
    ostree pigz python3 python3-debian python3-gi python3-yaml \
    systemd-container systemd-resolved time zstd >/dev/null
apt-get install -y -qq debos "linux-image-$(dpkg --print-architecture)" >/dev/null

# Without a usable /dev/kvm (GitHub's arm64 runners have none), fakemachine
# can't start its VM: run debos' steps directly in this container instead.
# That needs root, a --privileged container and a tmpfs on /run (systemd-nspawn
# refuses a /run on disk). NO_FAKEMACHINE=1 forces it.
if [ "${NO_FAKEMACHINE:-0}" = 1 ] || ! [ -w /dev/kvm ]; then
    echo "Running debos without fakemachine"
    cat > /usr/local/bin/debos <<'EOF'
#!/bin/sh
exec /usr/bin/debos --disable-fakemachine "$@"
EOF
    # There is no systemd or D-Bus in the container either: without
    # --keep-unit, systemd-nspawn asks systemd over D-Bus for a scope unit
    # and fails with "Failed to open bus". flatdeb already passes
    # --register=no, so with --keep-unit it needs no D-Bus at all.
    cat > /usr/local/bin/systemd-nspawn <<'EOF'
#!/bin/sh
exec /usr/bin/systemd-nspawn --keep-unit "$@"
EOF
    chmod 755 /usr/local/bin/debos /usr/local/bin/systemd-nspawn
fi

export XDG_CACHE_HOME=${XDG_CACHE_HOME:-/var/cache/umurt-image}
mkdir -p "$XDG_CACHE_HOME" "$out"
cd "$here/flatdeb-umu"

# flatdeb: --platform alone builds only the Platform; neither flag builds
# both Platform and Sdk.
image_opts=(--platform)
if [ "${SDK:-0}" = 1 ]; then
    image_opts=()
fi

subprojects/flatdeb/run.py --suite=umurt4 --arch="$arches" base
subprojects/flatdeb/run.py --suite=umurt4 --arch="$arches" \
    --build-id="$build_id" \
    --no-collect-source-code \
    --no-debug-symbols \
    --no-generate-source-tarball \
    --no-ostree-commit \
    "${image_opts[@]}" \
    runtimes runtimes/umurt4.yaml

# Keep only the finished images, not the base tarballs and apt caches.
find "$XDG_CACHE_HOME/flatdeb" -maxdepth 1 -type f \
    \( -name 'com.owc.UmuRuntime.*' \) \
    -exec cp -v -t "$out" {} +
# populate-depot.py reads the version of a local image from this file, as
# published next to Valve's images.
for platform in "$out"/com.owc.UmuRuntime.Platform-*-runtime.tar.gz; do
    echo "$build_id" > "${platform%-runtime.tar.gz}-buildid.txt"
done
ls -la "$out"
