#!/bin/bash
# Copyright © 2019 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

set -e
set -u
set -x

# Test that ltrace works.

case "$(dpkg --print-architecture)" in
    (amd64|i386)
        ;;
    (*)
        # ltrace is not available on several non-x86 architectures
        echo "1..0 # SKIP - not x86"
        exit 0
        ;;
esac

echo "1..2"

ltrace="$(command -v ltrace)"
echo "ok 1 - ltrace exists at $ltrace"

if [ -e /.dockerenv ] || grep docker /proc/self/cgroup >/dev/null; then
    echo "ok 2 # SKIP - we cannot usually ptrace inside Docker"
    exit 0
fi

ltrace ls / >&2

echo "ok 2 - could use ltrace"

# vim:set sw=4 sts=4 et ft=sh:
