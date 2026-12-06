# umu-runtime

A rebuilt-from-source fork of Valve's Steam Linux Runtime 4 (steamrt4) and
pressure-vessel, for [umu-launcher](https://github.com/Open-Wine-Components/umu-launcher).

umu-runtime is not affiliated with or endorsed by Valve. "Steam" is a
trademark of Valve Corporation.

## Status

Work in progress. Only the package rebuild stage exists so far.

| Stage | What | Status |
|---|---|---|
| 0. Import | Mirror upstream's sources into our release `upstream-<version>` | `import-upstream.yml` |
| 1. Packages | Rebuild Valve's patched Debian packages (`packages.list`) | `build-packages.yml` |
| 2. Apt repository | Sign and publish the rebuilt packages on GitHub Pages | `publish-apt.yml` |
| 3. Images | Platform/Sdk images with flatdeb-umu (fork of flatdeb-steam) | planned |
| 4. pressure-vessel | Relocatable build from umu-runtime-tools (fork of steam-runtime-tools) | planned |
| 5. Runtime archive | `populate-depot.py` → `UmuLinuxRuntime_4.tar.xz`, published to Releases | planned |

## How it fits together

The upstream runtime (steamrt4) is Debian 13 (trixie) plus a small set of
source packages that Valve patches or writes. Everything else comes unchanged from
deb.debian.org. `packages.list` names those sources and the Valve image
version they are taken from; the `mode` column says whether a package is
rebuilt unchanged (`rebuild`), needs our own fork for branding, keys and apt
pins (`fork`), or is not built yet (`skip`).

Rebuilt packages keep Valve's version and gain a `+umu4.1` suffix, so they
sort above Valve's `+bsrt4.N` builds of the same source.

Branding is renamed throughout, including the runtime's internal names:
Steam/steam becomes umu and Valve/valve becomes OWC/owc. The runtime
codename `steamrt` becomes `umurt` (`umurt4_platform_*`, `/usr/lib/umurt`,
`os-release ID=umurt`, archive `UmuLinuxRuntime_4.tar.xz`), with matching
changes in umu-runtime-tools (our pressure-vessel fork) and in umu-launcher's
`umu-runtime` branch. Proton builds that ask for the upstream runtime
appids 4183110 and 4185400 are mapped to umurt4 by umu-launcher.

Names that point at upstream (Valve's servers, source package names we
download, the upstream version history in package versions, and the
trademark notice above) are left as they are.

## Building a package locally

Needs podman or docker. For example, to build `bash` for amd64 with its
source package:

```sh
podman run --rm -v "$PWD:/work:Z" -w /work -e BUILD_SOURCE=1 \
    docker.io/library/debian:trixie scripts/build-package.sh bash
```

Results land in `out/<source>/<arch>/`. Use `--platform linux/386` for
i386. Packages in stage 2 build-depend on newer packages from stage 1
(SDL3): put those `.deb`s in a directory and pass
`-e LOCAL_REPO=/work/<dir>`.

## Where sources come from

Builds never download from upstream. The **Import upstream sources**
workflow copies the upstream source packages we build into this
repository's release `upstream-<image-version>`, checking each file
against upstream's SHA256. Assets are named by SHA256 because release
assets can't keep characters like `~` and `:` from Debian file names;
`MANIFEST.txt` in the release maps them back, and `Sources.gz` is a normal
Debian index of them. `scripts/fetch-source.py` reads from that release
(override with `SOURCE_BASE`).

To move to a new upstream release: change the `image-version` line in
`packages.list`, run **Import upstream sources**, then **Build packages**.

## Apt repository

```
deb [signed-by=/usr/share/keyrings/umurt-archive-keyring.gpg] https://open-wine-components.github.io/umu-runtime/umurt4/apt umurt4 main
```

**Publish apt repository** runs after every successful **Build packages**
run (or by hand with a run id). It adds the new packages to the
`gh-pages` branch, keeps one version of each package, and signs the
Release file with the key in the `UMURT_APT_SIGNING_KEY` secret. Debug
symbol packages are not published yet. The public key is
`keys/umurt-archive-keyring.asc` (fingerprint
`8156 F020 1F02 C14E 12C6  C45A AC33 8D6E 8D5A 1B47`, expires 2031-12-05).

## Building in GitHub Actions

Run **Import upstream sources** once per upstream version, then
**Build packages** from the Actions tab. `packages` takes a
space-separated list or `all`. Each package is built for amd64, i386 (both
on x86_64 runners) and arm64 (on ARM runners), and uploaded as the artifact
`pkg-<source>-<arch>`.

## Licenses

The scripts and workflows in this repository are MIT licensed (`LICENSE`).
The packages built from them keep their own licenses; their complete
corresponding source is published alongside the binaries.
