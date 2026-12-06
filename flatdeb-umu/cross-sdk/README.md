Cross SDK
=========

This is not part of the main flatdeb build.
Instead, it needs to be built in an environment with Docker or Podman.

Build options:

* **APT_TARBALL**:
    *Required.*
    The apt tarball produced by the `base` stage,
    for example
    `base-steamrt4-amd64,arm64,i386.flatdeb-build-apt.tar.gz`.
    It must be placed in the `cross-sdk/` directory.
    Must contain apt lists for all of the architectures supported by
    the *BASE_IMAGE*,
    plus all of the *CROSS_ARCHITECTURES*.
* **BASE_IMAGE**:
    *Required.*
    The base SDK image,
    for example
    `registry.gitlab.steamos.cloud/steamrt/steamrt4/sdk:beta`.
* **CROSS_ARCHITECTURES**:
    *Required.*
    A whitespace-separated list of cross architectures to be added,
    for example `arm64`.
* **VARIANT**:
    *Optional.*
    A human-readable variant name which will be edited into /etc/os-release,
    for example
    `arm64-on-amd64 cross-SDK`.
* **VARIANT_ID**:
    *Optional.*
    A machine-readable variant name which will be edited into /etc/os-release,
    for example
    `registry.gitlab.steamos.cloud_steamrt_steamrt4_sdk_arm64-on-amd64`.

Examples
--------

Most commonly this cross-SDK will be used to build arm64 software on an x86
build machine:

```sh
cp \
    ~/.cache/flatdeb/base-steamrt4-amd64,arm64,i386.flatdeb-build-apt.tar.gz \
    cross-sdk/flatdeb-build-apt.tar.gz
VARIANT="arm64-on-amd64 cross-SDK"
VARIANT_ID="localhost_steamrt_steamrt4_sdk_arm64-on-amd64"
podman build \
    --build-arg=APT_TARBALL=flatdeb-build-apt.tar.gz \
    --build-arg=BASE_IMAGE=registry.gitlab.steamos.cloud/steamrt/steamrt4/sdk \
    --build-arg=CROSS_ARCHITECTURES=arm64 \
    --build-arg=VARIANT="$VARIANT" \
    --build-arg=VARIANT_ID="$VARIANT_ID" \
    --file=cross-sdk/Dockerfile \
    --format=docker \
    --label=os_release.variant="$VARIANT" \
    --label=os_release.variant_id="$VARIANT_ID" \
    --platform=linux/amd64 \
    --pull=always \
    --tag=localhost/steamrt/steamrt4/sdk/arm64-on-amd64 \
    cross-sdk
```

In theory you could also build x86 software on an arm64 build machine:

```sh
cp \
    ~/.cache/flatdeb/base-steamrt4-amd64,arm64,i386.flatdeb-build-apt.tar.gz \
    cross-sdk/flatdeb-build-apt.tar.gz
podman build \
    --build-arg=APT_TARBALL=flatdeb-build-apt.tar.gz \
    --build-arg=BASE_IMAGE=registry.gitlab.steamos.cloud/steamrt/steamrt4/sdk/arm64 \
    --build-arg=CROSS_ARCHITECTURES="amd64 i386" \
    --file=cross-sdk/Dockerfile \
    --format=docker \
    --platform=linux/arm64 \
    --pull=always \
    --tag=localhost/steamrt/steamrt4/sdk/amd64-i386-on-arm64 \
    cross-sdk
```
