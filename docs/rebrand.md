# Rebranding: what is renamed, what is kept, and the aliases

umu-runtime is built from Valve's Steam Linux Runtime sources. Steam and
Valve branding is replaced with umu and OWC (Open-Wine-Components), except
where a name is an interface other software relies on, or names something
that really is Valve's.

The rules live in `scripts/rebrand.py` and apply to the folders imported
from upstream: `umu-runtime-tools/` (steam-runtime-tools), `umurt/`
(steamrt) and `flatdeb-umu/` (flatdeb-steam). The script is idempotent:
running it on already-rebranded files changes nothing.

## Renamed

| Upstream | umu-runtime |
|---|---|
| `steamrt`, `steamrt4`, `SteamRT` | `umurt`, `umurt4`, `UmuRT` |
| `steam-runtime-tools`, `libsteam-runtime-tools-0` | `umu-runtime-tools`, `libumu-runtime-tools-0` |
| `steam-runtime-launch-client`, `-launcher-service`, `-system-info`, `-dialog`, ... | `umu-runtime-launch-client`, ... |
| `SteamLinuxRuntime_4`, "Steam Linux Runtime", "Steam Runtime" | `UmuLinuxRuntime_4`, "Umu Linux Runtime", "Umu Runtime" |
| `STEAM_LINUX_RUNTIME_*` (LOG, VERBOSE, LOG_DIR, KEEP_LOGS) | `UMU_LINUX_RUNTIME_*` |
| `STEAM_RUNTIME_*` settings of the runtime tools (LIBRARY_PATH, DIALOG_*, VERBOSE, DEBUG, SYSTEM_INFO, USE_LIBCURL_SHIM) | `UMU_RUNTIME_*` |
| `com.valvesoftware.SteamRuntime.*` | `com.owc.UmuRuntime.*` |
| `com.steampowered.App<id>`, `com.steampowered.PressureVessel.*` | `com.owc.umu.App<id>`, `com.owc.umu.PressureVessel.*` |
| `/usr/lib/steamrt`, os-release `ID=steamrt` | `/usr/lib/umurt`, `ID=umurt` |
| gitlab.steamos.cloud repository and bug-report URLs | github.com/Open-Wine-Components/umu-runtime |
| repo.steampowered.com image and apt URLs | open-wine-components.github.io/umu-runtime |

## Kept, and why

- **Copyright and license text**, `debian/changelog` history, and upstream
  version suffixes such as `+steamrt4.1` (rewriting them would change how
  versions sort and break versioned dependencies). Required by the
  licenses, and the history is upstream's.
- **Links to specific upstream issues** (`.../-/issues/123`,
  `steamrt/tasks#341`): they describe upstream's history.
- **Interfaces used by Proton, games and the Steam client**:
  `STEAM_COMPAT_*`, `SteamAppId`, `SteamGameId`, `STEAM_ZENITY`,
  `STEAM_CLIENT_*`, `STEAMSCRIPT*`, `STEAM_RUNTIME` (the bare variable),
  `STEAM_RUNTIME_SCOUT`, `STEAM_RUNTIME_PREFER_HOST_LIBRARIES`,
  `STEAM_RUNTIME_HEAVY`. Renaming them would break GE-Proton, UMU-Proton
  and games; umu aliases are accepted instead (below).
- **Valve's Steam client**: its paths (`~/.steam`, `~/.local/share/Steam`,
  `/usr/bin/steam`, `ubuntu12_32/steam-runtime`), its Flatpak id
  `com.valvesoftware.Steam`, `steam://` links, `steam.desktop`, its legacy
  LD_LIBRARY_PATH runtime (`steam-runtime`, `steam-runtime_<version>`),
  and the code that inspects a Steam installation (`SrtSteam*`,
  `--alongside-steam`, `umu-runtime-steam-remote`). pressure-vessel can
  still run games next to a real Steam client.
- **Valve hardware and third-party names**: Steam Deck, Steam Controller
  USB ids, SteamOS detection, Vulkan `VK_*VALVE*` names.
- **Valve's public SDK container images** (`registry.gitlab.steamos.cloud`),
  which we still build pressure-vessel in.

A line containing `rebrand:keep` is never edited (used for the alias code
below, which has to name the upstream variables).

`scripts/rebrand.py --check FOLDER...` lists every steam/valve name that
no rule covers, as a review aid after an upstream merge.

## Environment variable aliases

Every umu-runtime program applies these at startup
(`_srt_setenv_apply_umu_aliases()` in
`umu-runtime-tools/umu-runtime-tools/utils.c`), and so do the shell entry
points (`_v2-entry-point`, the scout-on-soldier entry point,
`umu-runtime-dialog`, `umu-runtime-launch-options`). A variable that is
already set is never overwritten.

| If this is set | it also sets | Purpose |
|---|---|---|
| `UMU_COMPAT_<X>` | `STEAM_COMPAT_<X>` | umu name for Proton's interface |
| `UMU_APP_ID` | `SteamAppId` | umu name for the game id games read |
| `UMU_GAME_ID` | `SteamGameId` | umu name for the game id Proton and Wine read |
| `UMU_ZENITY_COMMAND` | `STEAM_ZENITY` | umu name for the zenity program to use (empty: no dialogs). Not `UMU_ZENITY`, which umu-launcher already uses as a yes/no setting |
| `STEAM_LINUX_RUNTIME_<X>` | `UMU_LINUX_RUNTIME_<X>` | upstream name of a renamed setting |
| `STEAM_RUNTIME_<X>` (not SCOUT, PREFER_HOST_LIBRARIES or HEAVY) | `UMU_RUNTIME_<X>` | upstream name of a renamed setting |

Because the aliases are applied before Proton starts, Proton running inside
umu-runtime sees the Steam names even when a launcher only sets umu names.
See `proton-umu-aliases.md` for running Proton outside umu-runtime.

## After an upstream update

```sh
git subtree pull --prefix=umu-runtime-tools <steam-runtime-tools url> <tag> --squash
python3 scripts/rebrand.py umu-runtime-tools umurt flatdeb-umu
python3 scripts/rebrand.py --check umu-runtime-tools umurt flatdeb-umu
```

The merge may conflict where upstream changed a line we rebranded;
resolving it to upstream's version and re-running the script is enough.
