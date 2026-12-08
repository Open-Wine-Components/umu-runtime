# THIS IS A PROOF OF CONCEPT AND IS NOT CURRENTLY USED IN UMU
In the event that the steam linux runtime should need to be adopted and used
in other non-steam commercial software or otherwise remove the steam branding, 
this repo serves as an example of how one would do so. We decided against using
it with umu as it would require hosting and regular maintenance for something 
we currently have no urgent or major reasons to make changes to, so for us, 
for the time being, we rely on retrieving and using Valve's runtime releases 
directly. If used, it should be paired alongside the work in this PR for 
umu-launcher:
https://github.com/Open-Wine-Components/umu-launcher/pull/749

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
Steam/steam becomes umu and Valve/valve becomes OWC/owc, and the runtime
codename `steamrt` becomes `umurt`. Interfaces that GE-Proton, games and
the Steam client use (`STEAM_COMPAT_*`, `SteamAppId`, ...) keep their
names, and umu-runtime also accepts umu aliases for them
(`UMU_COMPAT_*`, `UMU_APP_ID`, ...). See [docs/rebrand.md](docs/rebrand.md)
for the full rules, and
[docs/proton-umu-aliases.md](docs/proton-umu-aliases.md) for what Proton
itself would need to accept the umu names outside umu-runtime.

## Updating to a new Valve release

See [docs/updating-from-valve.md](docs/updating-from-valve.md) for the
step-by-step procedure.

## Building the runtime images

"Build images" (`.github/workflows/build-images.yml`) runs
`scripts/build-image.sh` in a Debian trixie container with KVM, which uses
flatdeb-umu to build `com.owc.UmuRuntime.Platform-amd64,i386-umurt4` (and
arm64) from Debian plus our apt repository, and uploads it as an artifact.
Locally:

    podman run --rm --device /dev/kvm -v "$PWD:/work:Z" \
        docker.io/library/debian:trixie /work/scripts/build-image.sh /work/out/image

## Building UmuLinuxRuntime_4

"Build runtime" (`.github/workflows/build-runtime.yml`) takes the run id of
a "Build images" run and:

1. builds umu-runtime-tools in Valve's public scout (amd64, i386) and
   steamrt3c (arm64) SDK images with `scripts/build-pressure-vessel.sh`, so
   pressure-vessel, which runs on the host, needs only glibc 2.15 on x86;
2. makes the relocatable `pressure-vessel-bin.tar.gz` and
   `pressure-vessel-arm64.tar.gz` (with `+src` tarballs of their source);
3. assembles `UmuLinuxRuntime_4.tar.xz` and `UmuLinuxRuntime_4-arm64.tar.xz`
   with `scripts/build-depot.sh` (populate-depot.py);
4. with "publish": uploads them with `SHA256SUMS`, `BUILD_ID.txt` and
   `VERSION.txt` to the release `umurt4-<version>`, and writes the version
   to `umurt4/images/latest-public-beta.txt` on GitHub Pages.

## Folders

| Folder | Upstream | What it is |
|---|---|---|
| `umu-runtime-tools/` | steam-runtime-tools v0.20261110.0 | pressure-vessel, the launcher service, system-info, `populate-depot.py` |
| `umurt/` | steamrt steamrt/4.20261029.0 | metapackages, apt preferences and hooks that define the runtime |
| `flatdeb-umu/` | flatdeb-steam v0.20261005.0 | builds the Platform and Sdk images |
| `umurt-archive-keyring/` | steamrt-archive-keyring 0.20250818.0 | our apt signing key as a package (Valve's keys removed) |

`umurt`, `umurt-archive-keyring` and `umu-runtime-tools` are built as
packages by "Build packages" (mode `fork` in `packages.list`), straight
from these folders. The first three are git subtrees: `git subtree pull --prefix=<folder> <upstream> <tag> --squash`
brings in a new upstream version, then `scripts/rebrand.py` is re-run.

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
