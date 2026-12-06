# umu-runtime

A rebuilt-from-source fork of Valve's Steam Linux Runtime 4 (steamrt4) and
pressure-vessel, for [umu-launcher](https://github.com/Open-Wine-Components/umu-launcher).

umu-runtime is not affiliated with or endorsed by Valve. "Steam" is a
trademark of Valve Corporation.

## Status

Work in progress. Only the package rebuild stage exists so far.

| Stage | What | Status |
|---|---|---|
| 1. Packages | Rebuild Valve's patched Debian packages (`packages.list`) | `build-packages.yml` |
| 2. Apt repository | Sign and publish the rebuilt packages | planned |
| 3. Images | Platform/Sdk images with flatdeb (fork of flatdeb-steam) | planned |
| 4. pressure-vessel | Relocatable build from steam-runtime-tools | planned |
| 5. Runtime archive | `populate-depot.py` → `UmuRuntime_4.tar.xz`, published to Releases | planned |

## How it fits together

steamrt4 is Debian 13 (trixie) plus a small set of source packages that
Valve patches or writes. Everything else comes unchanged from
deb.debian.org. `packages.list` names those sources and the Valve image
version they are taken from; the `mode` column says whether a package is
rebuilt unchanged (`rebuild`), needs our own fork for branding, keys and apt
pins (`fork`), or is not built yet (`skip`).

Rebuilt packages keep Valve's version and gain a `+umu4.1` suffix, so they
sort above Valve's `+bsrt4.N` builds of the same source.

The runtime keeps the internal names umu-launcher and pressure-vessel rely
on (`steamrt4_platform_*`, `/usr/lib/steamrt`, `os-release ID=steamrt`,
`_v2-entry-point`, appids 4183110 and 4185400), so existing Proton builds
work with it unchanged. Only user-visible branding is renamed.

## Building a package locally

Needs podman or docker. For example, to build `bash` for amd64 with its
source package:

```sh
podman run --rm -v "$PWD:/work:Z" -w /work -e BUILD_SOURCE=1 \
    docker.io/library/debian:trixie scripts/build-package.sh bash
```

Results land in `out/<source>/<arch>/`. Use `--platform linux/386` for
i386. Packages in stage 2 build-depend on newer packages from stage 1
(SDL3); pass `-e VALVE_BOOTSTRAP=1` to take those from Valve's apt suite, or
`-e LOCAL_REPO=/work/<dir>` with our own stage-1 builds.

## Building in GitHub Actions

Run **Build packages** from the Actions tab. `packages` takes a
space-separated list or `all`. Each package is built for amd64, i386 (both
on x86_64 runners) and arm64 (on ARM runners), and uploaded as the artifact
`pkg-<source>-<arch>`.

## Licenses

The scripts and workflows in this repository are MIT licensed (`LICENSE`).
The packages built from them keep their own licenses; their complete
corresponding source is published alongside the binaries. The public keys
in `keys/valve/` come from
[flatdeb-steam](https://gitlab.steamos.cloud/steamrt/flatdeb-steam) (MIT)
and are only used to verify Valve's apt suite during bootstrapping.
