# Copyright 2019-2026 Collabora Ltd.
# SPDX-License-Identifier: MIT

ARG BASE_IMAGE

# --------
# This helper image lets us use the build-time apt configuration
# (not necessarily the same as the final apt configuration!)
# without leaking it into the final image.
#
# It also gives us an expendable /var/cache/apt and /var/log
# which will not end up in the final image.
FROM ${BASE_IMAGE} AS apt
ARG APT_TARBALL

ADD ${APT_TARBALL} /
RUN \
find /etc/apt /var/lib/apt; \
cat /etc/apt/sources.list; \
install -d /var/cache/apt/archives/partial; \
install -d /var/log; \
:

# --------
FROM ${BASE_IMAGE}
ARG CROSS_ARCHITECTURES
ARG VARIANT=""
ARG VARIANT_ID=""

RUN \
--mount=type=bind,source=.,target=/run/flatdeb/cross-sdk,ro \
--mount=type=bind,from=apt,source=/etc/apt,target=/etc/apt,ro \
--mount=type=bind,from=apt,source=/var/cache/apt,target=/var/cache/apt,rw \
--mount=type=bind,from=apt,source=/var/lib/apt,target=/var/lib/apt,rw \
--mount=type=bind,from=apt,source=/var/log,target=/var/log,rw \
set -eux; \
/run/flatdeb/cross-sdk/install.sh $CROSS_ARCHITECTURES

# vim:set sw=4 sts=4 et:
