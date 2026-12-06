#!/bin/sh
# Copyright 2018-2025 Collabora Ltd.
# SPDX-License-Identifier: MIT

set -eux

# Run by mmdebstrap after directory creation and initial apt configuration,
# but before any packages are downloaded or installed.

umask 022
cd "$1"

install -d etc/apt/apt.conf.d
install -d etc/apt/keyrings
install -d etc/apt/sources.list.d
install -d etc/apt/trusted.gpg.d
