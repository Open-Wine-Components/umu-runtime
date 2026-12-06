#!/bin/sh
# Copyright 2025 Collabora Ltd.
# SPDX-License-Identifier: MIT

set -eu

# Run by mmdebstrap after all packages have been installed.

umask 022
cd "$1"

# Remove cached tarballs
chroot . apt-get clean

# Remove bootstrap apt configuration
rm -frv \
    etc/apt/*~ \
    etc/apt/keyrings \
    etc/apt/sources.list \
    etc/apt/sources.list.d \
    etc/apt/trustdb.gpg \
    etc/apt/trusted.gpg \
    var/lib/apt/lists \
    ${NULL+}

# Recreate blank apt configuration
install -d -m755 \
    etc/apt/apt.conf.d \
    etc/apt/auth.conf.d \
    etc/apt/keyrings \
    etc/apt/preferences.d \
    etc/apt/sources.list.d \
    etc/apt/trusted.gpg.d \
    var/lib/apt/lists \
    ${NULL+}

# Normalize files copied from host by mmdebstrap
rm -frv \
    etc/hostname \
    etc/resolv.conf \
    etc/hosts \
    ${NULL+}
echo host > etc/hostname
