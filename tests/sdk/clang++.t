#!/bin/bash
# Copyright © 2019 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

set -e
set -u
set -x

# Test that we can compile a simple C++ project using make and clang++.

echo "1..1"

tmpdir="$(mktemp -d)"
cleanup () {
    rm -fr "$tmpdir"
}
trap cleanup 0 INT QUIT ABRT PIPE TERM

cp -a examples/cxx/* "$tmpdir"

clang++ --version >&2

make -C "$tmpdir" V=1 CC=clang CXX=clang++
file "$tmpdir/hello"
./tests/assert-correct-ldso.sh "$(dpkg --print-architecture)" "$tmpdir/hello"
"$tmpdir/hello"
make -C "$tmpdir" V=1 CC=clang CXX=clang++ clean

echo "ok 1"

# vim:set sw=4 sts=4 et ft=sh:
