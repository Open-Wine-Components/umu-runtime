#!/bin/sh
# Copyright 2025 Collabora Ltd.
# SPDX-License-Identifier: MIT

set -eu

# Run by mmdebstrap after Essential packages have been configured.

umask 022
cd "$1"
