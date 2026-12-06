#!/bin/bash
# SPDX-License-Identifier: MIT
#
# Rebuild one umu-runtime source package. Runs as root inside a Debian 13
# (trixie) container of the target architecture, e.g.
#   podman run --rm -v "$PWD:/work" -w /work debian:trixie \
#       scripts/build-package.sh bash
#
# Environment:
#   OUT              output directory (default: out/<source>/<arch>)
#   LOCAL_REPO       directory of .debs from earlier stages, used for build-deps
#   SOURCE_BASE      override where sources come from (default: our
#                    upstream-<image-version> release; see fetch-source.py)
#   UMU_SUFFIX       version suffix appended to the upstream version (default +umu4.1);
#                    not used for 'fork' packages, which are versioned in their
#                    own debian/changelog
#   BUILD_SOURCE     1 = also build the source package (do this on one arch only)
#   DEB_BUILD_OPTIONS  passed through (default "nocheck parallel=<nproc>")
set -euo pipefail

src=${1:?usage: build-package.sh SOURCE}
here=$(cd "$(dirname "$0")/.." && pwd)
image_version=$(awk '$1=="#" && $2=="image-version" {print $3}' "$here/packages.list")
arch=$(dpkg --print-architecture)
out=${OUT:-$here/out/$src/$arch}
suffix=${UMU_SUFFIX:-+umu4.1}
export DEBIAN_FRONTEND=noninteractive
export DEB_BUILD_OPTIONS=${DEB_BUILD_OPTIONS:-nocheck parallel=$(nproc)}
export DEBFULLNAME=${DEBFULLNAME:-umu-runtime builder}
export DEBEMAIL=${DEBEMAIL:-umu-runtime@users.noreply.github.com}

# Debian's container images ship without deb-src lines; we don't need them.
apt-get update -qq
apt-get install -y -qq --no-install-recommends \
    build-essential debhelper devscripts equivs fakeroot python3 ca-certificates \
    apt-utils >/dev/null

if [ -n "${LOCAL_REPO:-}" ] && compgen -G "$LOCAL_REPO/*.deb" >/dev/null; then
    (cd "$LOCAL_REPO" && apt-ftparchive packages . > Packages)
    echo "deb [trusted=yes] file:$LOCAL_REPO ./" > /etc/apt/sources.list.d/umu-local.list
fi
apt-get update -qq

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mode=$(awk -v src="$src" '{ sub(/#.*/, "") } $1 == src { print $3 }' "$here/packages.list")

if [ "$mode" = fork ]; then
    # Our own fork, kept in a folder of this repository; its
    # debian/changelog already carries the umu-runtime version.
    cp -a "$here/$src" "$work/src"
    cd "$work/src"
    echo "Building $src $(dpkg-parsechangelog -S Version) (fork) for $arch"
else
    dsc=$(python3 -I "$here/scripts/fetch-source.py" ${SOURCE_BASE:+--base "$SOURCE_BASE"} \
        "$image_version" "$src" "$work/dl")
    dpkg-source -x "$work/dl/$dsc" "$work/src" >/dev/null
    cd "$work/src"

    if [ -x "$here/patches/$src/apply.sh" ]; then
        echo "Applying patches/$src/apply.sh"
        "$here/patches/$src/apply.sh"
    fi

    version=$(dpkg-parsechangelog -S Version)
    dch --force-distribution -D umurt4 -v "$version$suffix" \
        "Rebuild of upstream $src $version for umu-runtime 4."
    echo "Building $src $version$suffix for $arch"
fi

if [ "${BUILD_SOURCE:-0}" != 1 ] && [ -z "$(dh_listpackages -a 2>/dev/null)" ]; then
    echo "$src has no packages for $arch; nothing to do"
    exit 0
fi

mk-build-deps -i -r -t "apt-get -y -qq --no-install-recommends" debian/control >/dev/null

if [ "${BUILD_SOURCE:-0}" = 1 ]; then
    dpkg-buildpackage -us -uc -F --source-option=--auto-commit
else
    dpkg-buildpackage -us -uc -B
fi

mkdir -p "$out"
find "$work" -maxdepth 1 -type f \( -name '*.deb' -o -name '*.ddeb' -o -name '*.dsc' \
    -o -name '*.tar.*' -o -name '*.diff.gz' -o -name '*.buildinfo' -o -name '*.changes' \) \
    -exec cp -t "$out" {} +
ls -l "$out"
