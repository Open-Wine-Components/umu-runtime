#!/bin/bash
# Copyright 2026 Collabora Ltd.
# SPDX-License-Identifier: MIT

set -eux -o pipefail
export DEBIAN_FRONTEND=noninteractive
umask 022

my_apt_get () {
    apt-get \
        --no-install-recommends \
        -oAcquire::Retries=3 \
        -oDebug::pkgDepCache::AutoInstall=true \
        -oDebug::pkgDepCache::Marker=true \
        -oDebug::pkgPolicy=true \
        -oDebug::pkgProblemResolver=true \
        -oDebug::pkgProblemResolver::ShowScores=true \
        -q \
        -y \
        "$@"
}

packages=(steamrt-dev)

for a in $(dpkg-query -W -f '${Architecture}\n' steamrt-libdevel); do
    packages+=("steamrt-libdevel:$a")
done

for a in "$@"; do \
    dpkg --add-architecture "$a"
    packages+=("steamrt-crossbuild-$a" "steamrt-libdevel:$a")
done

my_apt_get install "${packages[@]}"

if [ -n "${VARIANT-}" ]; then
    sed -i -e '/^VARIANT=/d' "$(realpath /etc/os-release)"
    printf 'VARIANT="%s"\n' "$VARIANT" >> /etc/os-release
fi

if [ -n "${VARIANT_ID-}" ]; then
    sed -i -e '/^VARIANT_ID=/d' "$(realpath /etc/os-release)"
    printf 'VARIANT_ID="%s"\n' "$VARIANT_ID" >> /etc/os-release
fi

/run/flatdeb/cross-sdk/write-manifest /
