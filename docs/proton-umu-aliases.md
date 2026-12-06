# What UMU-Proton and GE-Proton need patched for umu names

umu-runtime accepts umu names next to the Steam interfaces Proton reads
(`UMU_COMPAT_<X>` for `STEAM_COMPAT_<X>`, `UMU_APP_ID` for `SteamAppId`,
`UMU_GAME_ID` for `SteamGameId`; see `rebrand.md`). This page lists what
Proton itself would need to change, checked against:

- GE-Proton: `proton-ge-custom` at `7addf3c18` (2026-12-06)
- UMU-Proton: `umu-proton` at `3240600a` (2026-11-18)

Line numbers below are GE-Proton's `proton` script, with UMU-Proton's in
brackets where they differ.

## Summary

**Inside umu-runtime, no Proton patch is needed.** umu-runtime's entry
point and pressure-vessel set the Steam names from the umu names before
Proton starts, so Proton, protonfixes and Wine all see `STEAM_COMPAT_*`,
`SteamAppId` and `SteamGameId` as usual.

Patches are only needed for these cases:

1. **Proton started without umu-runtime** (no container, e.g. run directly
   by a launcher) with only umu names set. Fix: one alias block at the top
   of `proton` (patch 1).
2. **Proton failing when Steam-only variables are missing.** A launcher
   that isn't Steam may not set them. Fix: patch 2.
3. **Branding in Proton's own output.** Optional: patch 3.

Nothing else needs to change. Wine reads `SteamGameId` (50 places) and
`SteamAppId` (11 places) for game-specific workarounds across 46 files
in `wine/dlls`, `wine/loader` and `wine/programs`. It inherits the
environment Proton sets up, so patch 1 covers it too; patching Wine
itself is not needed.

## Patch 1: alias block (needed for case 1)

Put this directly after `import os` near the top of `proton`, **before
`import protonfixes`** (line 44 [45]): protonfixes reads
`STEAM_COMPAT_DATA_PATH` and `STEAM_COMPAT_CLIENT_INSTALL_PATH` when it is
imported (`protonfixes/__init__.py:46`, `protonfixes/util.py:149, 1021,
1143`).

```python
# umu aliases: accept umu names for Steam's interfaces. A variable that is
# already set is never overwritten.
for _key, _value in list(os.environ.items()):
    if _key.startswith("UMU_COMPAT_") and len(_key) > len("UMU_COMPAT_"):
        os.environ.setdefault("STEAM_COMPAT_" + _key[len("UMU_COMPAT_"):], _value)
for _alias, _name in (("UMU_APP_ID", "SteamAppId"), ("UMU_GAME_ID", "SteamGameId")):
    if _alias in os.environ:
        os.environ.setdefault(_name, os.environ[_alias])
```

Writing to `os.environ` also covers everything Proton reads later and
everything it starts (protonfixes, Wine, the game), because Proton copies
`os.environ` into `g_session.env`.

Interfaces this makes available under umu names:

| Steam name | umu name | Where Proton reads it |
|---|---|---|
| `STEAM_COMPAT_DATA_PATH` | `UMU_COMPAT_DATA_PATH` | required: 3156, 3165 [2396] |
| `STEAM_COMPAT_CLIENT_INSTALL_PATH` | `UMU_COMPAT_CLIENT_INSTALL_PATH` | required by two code paths: 1374, 1725 [1154, 1403]; 511-514 |
| `STEAM_COMPAT_INSTALL_PATH` | `UMU_COMPAT_INSTALL_PATH` | 137, 176, 498-505 |
| `STEAM_COMPAT_LIBRARY_PATHS` | `UMU_COMPAT_LIBRARY_PATHS` | 499-503 |
| `STEAM_COMPAT_APP_ID` | `UMU_COMPAT_APP_ID` | 1898 |
| `STEAM_COMPAT_CONFIG` | `UMU_COMPAT_CONFIG` | 1997 |
| `STEAM_COMPAT_MEDIA_PATH` | `UMU_COMPAT_MEDIA_PATH` | 2247-2252 |
| `STEAM_COMPAT_TRANSCODED_MEDIA_PATH` | `UMU_COMPAT_TRANSCODED_MEDIA_PATH` | 2254-2256 |
| `STEAM_COMPAT_FEX_CONFIG` | `UMU_COMPAT_FEX_CONFIG` | 2371 (arm64/FEX) |
| `SteamAppId` | `UMU_APP_ID` | 143-200, 1748, 3040-3047 |
| `SteamGameId` | `UMU_GAME_ID` | about 30 game-specific checks, 2309 (log name) |

Not aliased, because they are Steam-client or Steam Deck specific and
optional: `STEAM_BASE_FOLDER` (Steam Deck compatdata/shadercache paths,
146-200, only when that path exists), `STEAM_FEX_TSOENABLED`,
`STEAM_FEX_MULTIBLOCK` (2361-2365), `PROTON_SET_STEAM_DRIVE` (2472).

## Patch 2: don't fail without Steam's client path (case 2)

`os.environ["STEAM_COMPAT_CLIENT_INSTALL_PATH"]` at 1374 and 1725 [1154,
1403] raises `KeyError` when the variable is missing, which a launcher that
isn't Steam may not set. umu-launcher sets it today. Use
`os.environ.get("STEAM_COMPAT_CLIENT_INSTALL_PATH", "")` and skip the
Steam-client-specific step when it is empty, as the helper at 511-514
already does.

## Patch 3: branding in Proton's output (optional, case 3)

- Log file name: `"/steam-" + SteamGameId + ".log"` at 2309 [1839]. Could
  become `umu-<id>.log` when started by umu (for example when
  `UMU_GAME_ID` or umu-launcher's `UMU_ID` is set). Tools that collect
  `steam-*.log` would need to know about it.
- The log header line `SteamGameId: <id>` at 2931 is diagnostic only.

## What umu-launcher needs (for reference)

umu-launcher currently sets the Steam names itself (`umu/umu_run.py`
279-324). With umu-runtime it can keep doing that, or set the umu names
and rely on the aliases. Its `umu-runtime` branch also has to follow the
renamed runtime: `UmuLinuxRuntime_4` archive, `umurt4_platform_*`,
`umu-runtime-launch-client`, the `com.owc.umu.App<id>` bus name and
`UMU_RUNTIME_LIBRARY_PATH` (the old `STEAM_RUNTIME_LIBRARY_PATH` keeps
working through the alias).
