#!/bin/bash
# SPDX-License-Identifier: MIT
#
# Build the relocatable pressure-vessel that goes into UmuLinuxRuntime_4,
# from umu-runtime-tools/, the way steam-runtime-tools' own CI does
# (umu-runtime-tools/.gitlab-ci.yml, ci/relocatable-install.sh).
#
# pressure-vessel runs on the host, so it is built in Valve's oldest public
# SDK images to run on as many distributions as possible:
#   amd64, i386: registry.gitlab.steamos.cloud/steamrt/scout/sdk[/i386]
#                (glibc 2.15)
#   arm64:       registry.gitlab.steamos.cloud/steamrt/steamrt3c/sdk/arm64
#
# Usage, inside one of those images, with the repository at REPO:
#   build-pressure-vessel.sh deb OUTDIR
#       Build umu-runtime-tools .debs for this image's architecture into
#       OUTDIR/build, and its source package into OUTDIR/source.
#   build-pressure-vessel.sh relocatable ARCHS DEBDIR OUTDIR
#       ARCHS is amd64,i386 or arm64. Install the .debs from DEBDIR/build
#       (all ARCHS) and build pressure-vessel-bin.tar.gz (amd64,i386) or
#       pressure-vessel-arm64.tar.gz, plus its +src tarball, into OUTDIR.

set -euxo pipefail
here=$(cd "$(dirname "$0")/.." && pwd)
mode=${1:?usage: see the top of this file}
shift

export DEBIAN_FRONTEND=noninteractive
suite=$(. /usr/lib/os-release; echo "${VERSION_CODENAME-${VERSION}}")

# Same build dependencies as umu-runtime-tools/.gitlab-ci.yml.
build_deps=(
    build-essential chrpath debhelper devscripts dpkg-dev git glslang-tools
    gtk-doc-tools libcap-dev libdbus-1-dev libdrm-dev libelf-dev
    libegl1-mesa-dev libfontconfig-dev libgl1-mesa-dev libgles2-mesa-dev
    libglib2.0-dev libglib2.0-doc libjson-glib-dev libsdl2-ttf-dev
    libtheora-dev libva-dev libvdpau-dev libvulkan-dev libwaffle-dev
    libx11-dev libxau-dev libxcb1-dev libxcomposite-dev libxrandr-dev
    locales meson pandoc python3 rsync zlib1g
)

prepare() {
    # From umu-runtime-tools/ci/prepare-deb.sh, without its beta apt suite.
    printf '#!/bin/sh\nexit 101\n' > /usr/sbin/policy-rc.d
    chmod +x /usr/sbin/policy-rc.d
    echo 'Acquire::Languages "none";' > /etc/apt/apt.conf.d/90nolanguages
    echo force-unsafe-io > /etc/dpkg/dpkg.cfg.d/unsafe-io
    case "$suite" in
        (*scout*)
            update-alternatives --set g++ /usr/bin/g++-4.6
            update-alternatives --set gcc /usr/bin/gcc-4.6
            update-alternatives --set cpp-bin /usr/bin/cpp-4.6
            ;;
        (steamrt3c)
            # As in prepare-deb.sh: bullseye-security moved to the archive.
            sed -i -e '/bullseye-security/d' /etc/apt/sources.list
            echo >> /etc/apt/sources.list
            for t in deb deb-src; do
                echo "$t [signed-by=/usr/share/keyrings/debian-archive-keyring.gpg]" \
                    "http://archive.debian.org/debian-security bullseye-security main" \
                    >> /etc/apt/sources.list
            done
            ;;
    esac
    apt-get -y update
    apt-get -y upgrade
    apt-get install -y --no-install-recommends ca-certificates git "$@"
    dbus-uuidgen --ensure || :
}

# Work on a copy: the build writes into the source tree.
work=$(mktemp -d)
cp -a "$here/umu-runtime-tools" "$work/umu-runtime-tools"
cd "$work/umu-runtime-tools"

case "$mode" in
    (deb)
        out=${1:?OUTDIR}
        mkdir -p "$out/build" "$out/source"
        prepare "${build_deps[@]}"
        if [ "$suite" = scout ]; then
            apt-get -y install pkg-create-dbgsym
        fi
        # Native source package, for the +src tarball's source code.
        (cd .. && dpkg-source -b umu-runtime-tools)
        cp ../*.dsc ../*.tar.* "$out/source/"
        # Architecture-independent packages once, from amd64 only.
        if [ "$(dpkg --print-architecture)" = amd64 ]; then
            dpkg-buildpackage -us -uc -b
        else
            dpkg-buildpackage -us -uc -B
        fi
        # scout's pkg-create-dbgsym writes .ddeb; newer suites -dbgsym .deb.
        cp ../*.deb "$out/build/"
        cp ../*.ddeb "$out/build/" 2>/dev/null || :
        ls -l "$out/build" "$out/source"
        ;;

    (relocatable)
        archs=${1:?ARCHS}
        debdir=${2:?DEBDIR}
        out=${3:?OUTDIR}
        export RELOCATABLE_INSTALL_ARCHS=$archs
        IFS=, read -r -a arch_list <<< "$archs"
        for a in "${arch_list[@]}"; do
            if [ "$(dpkg --print-architecture)" != "$a" ]; then
                dpkg --add-architecture "$a"
            fi
        done
        prepare "${build_deps[@]}"
        # Valve's SDK images ship Valve's steam-runtime-tools, which shares
        # some file names with ours (srt-logger): replace it with ours. Its
        # steamrt-* metapackages go too, or apt sees unmet dependencies, but
        # not its keyring: the image still installs from Valve's apt repository.
        valve_srt=$(dpkg-query -W -f '${binary:Package}\n' \
            'libsteam-runtime-*' 'steam-runtime-tools*' 'pressure-vessel*' \
            'steamrt-*' \
            2>/dev/null | grep -v -x 'steamrt-archive-keyring' || :)
        if [ -n "$valve_srt" ]; then
            # shellcheck disable=SC2086
            dpkg --purge --force-depends $valve_srt
        fi
        sh ci/make-deb-src-available.sh
        mkdir -p debian/tmp/artifacts
        cp -a "$debdir/build" "$debdir/source" debian/tmp/artifacts/
        sh ci/relocatable-install.sh
        mkdir -p "$out"
        cp -v _build/pressure-vessel-*.tar.gz "$out/"
        ;;

    (*)
        echo "unknown mode $mode" >&2
        exit 2
        ;;
esac
