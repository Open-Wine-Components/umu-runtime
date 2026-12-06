#!/bin/sh
# Copyright 2022 Collabora Ltd.
# SPDX-License-Identifier: MIT

set -eux

if [ -n "${RELOCATABLE_INSTALL_ARCHS-}" ]; then
    oldIFS="$IFS"
    IFS=,
    for arch in $RELOCATABLE_INSTALL_ARCHS; do
        if [ "$(dpkg --print-architecture)" != "$arch" ]; then
            dpkg --add-architecture "$arch"
        fi
    done
    IFS="$oldIFS"
fi

echo "#!/bin/sh" > /usr/sbin/policy-rc.d
echo "exit 101" >> /usr/sbin/policy-rc.d
chmod +x /usr/sbin/policy-rc.d
echo "Acquire::Languages \"none\";" > /etc/apt/apt.conf.d/90nolanguages
echo 'force-unsafe-io' > /etc/dpkg/dpkg.cfg.d/autopkgtest

if [ -e "$UMURT_CI_APT_AUTH_CONF" ]; then
    # We can't use /etc/apt/auth.conf.d in scout, only in >= soldier.
    # It can be root:root in apt >= 1.5~beta2 (>= soldier) or in
    # apt << 1.1~exp8 (scout).
    chown root:root "$UMURT_CI_APT_AUTH_CONF"
    chmod 0600 "$UMURT_CI_APT_AUTH_CONF"

    # shellcheck source=/dev/null
    case "$(. /usr/lib/os-release; echo "${VERSION_CODENAME-${VERSION}}")" in
        (*scout*)
            ln -fns "$UMURT_CI_APT_AUTH_CONF" /etc/apt/auth.conf
            ;;
        (*)
            install -d /etc/apt/auth.conf.d
            ln -fns "$UMURT_CI_APT_AUTH_CONF" /etc/apt/auth.conf.d/ci.conf
            ;;
    esac
fi

add_beta=yes
trust_ci_key_globally=

# shellcheck source=/dev/null
suite="$(. /usr/lib/os-release; echo "${VERSION_CODENAME-${VERSION}}")"
umurt_n="$suite"

case "$suite" in
    (soldier)
        if [ -n "${SOLDIER_APT_SOURCES_FILE-}" ]; then
            cp "${SOLDIER_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        umurt_n=umurt2
        trust_ci_key_globally=1
        ;;

    (sniper)
        if [ -n "${SNIPER_APT_SOURCES_FILE-}" ]; then
            cp "${SNIPER_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        umurt_n=umurt3
        trust_ci_key_globally=1
        ;;

    (umurt3c)
        if [ -n "${UMURT3C_APT_SOURCES_FILE-}" ]; then
            cp "${UMURT3C_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        trust_ci_key_globally=1
        ;;

    (umurt4)
        if [ -n "${UMURT4_APT_SOURCES_FILE-}" ]; then
            cp "${UMURT4_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        ;;

    (umurt5)
        if [ -n "${UMURT5_APT_SOURCES_FILE-}" ]; then
            cp "${UMURT5_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        ;;

    (*scout*)
        if [ -n "${SCOUT_APT_SOURCES_FILE-}" ]; then
            cp "${SCOUT_APT_SOURCES_FILE}" /etc/apt/sources.list
        fi
        # scout needs some special-cases for its beta suite,
        # but the beta is configured in ci/scout.sources.list anyway
        add_beta=
        umurt_n=umurt1
        suite=scout
        trust_ci_key_globally=1

        # Go back to Ubuntu 12.04's default gcc/g++/cpp
        update-alternatives --set g++ /usr/bin/g++-4.6
        update-alternatives --set gcc /usr/bin/gcc-4.6
        update-alternatives --set cpp-bin /usr/bin/cpp-4.6
        ;;

    (umurt[0-9]*)
        ;;

    (*)
        # Assumed to be Debian or Ubuntu rather than the Umu Runtime
        add_beta=
        umurt_n=
        ;;
esac

case "$suite" in
    (umurt3c)
        # Workaround for https://bugs.debian.org/1147093
        sed -i -e '/bullseye-security/d' /etc/apt/sources.list
        # If the file contents came from a CI variable,
        # it might not end with a newline
        echo >> /etc/apt/sources.list
        for t in deb deb-src; do
            echo "$t" \
                "[" \
                "signed-by=/usr/share/keyrings/debian-archive-keyring.gpg" \
                "]" \
                "http://archive.debian.org/debian-security" \
                "bullseye-security main" \
                >> /etc/apt/sources.list
        done
        ;;
esac

# Because we're using beta Docker images, we won't necessarily be able to
# install build-dependencies without multiarch skew unless we add the beta
# apt sources as well
if [ -n "$add_beta" ] && [ -n "$umurt_n" ]; then
    echo "deb" \
        "[signed-by=/usr/share/keyrings/umurt-archive-keyring.gpg]" \
        "https://open-wine-components.github.io/umu-runtime/$umurt_n/apt" \
        "${suite}_beta main contrib non-free" \
        > /etc/apt/sources.list.d/umurt-beta.list
fi

if [ -n "$umurt_n" ] && [ -n "${UMURT_CI_APT_PGP_TRUSTED_FILE}" ]; then
    if [ -n "$trust_ci_key_globally" ]; then
        mkdir -p /etc/apt/trusted.gpg.d/
        gpg --dearmor \
            < "${UMURT_CI_APT_PGP_TRUSTED_FILE}" \
            > /etc/apt/trusted.gpg.d/umurt-ci.gpg
    fi

    # UMURT4_APT_SOURCES_FILE, etc. are assumed to use
    # [signed-by=/etc/apt/keyrings/umurt-ci.gpg]
    # where necessary
    mkdir -p /etc/apt/keyrings/
    gpg --dearmor \
        < "${UMURT_CI_APT_PGP_TRUSTED_FILE}" \
        > /etc/apt/keyrings/umurt-ci.gpg
fi

apt-get -y update
apt-get -y upgrade

apt-get install -y --no-install-recommends \
    ca-certificates \
    git \
    "$@"
# Optional
apt-get install -y --no-install-recommends eatmydata || :
apt-get install -y --no-install-recommends python3-tap || :
dbus-uuidgen --ensure || :
