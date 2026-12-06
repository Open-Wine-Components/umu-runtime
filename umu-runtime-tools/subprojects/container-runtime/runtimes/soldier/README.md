Umu Linux Runtime 2.0 (soldier)
=================================

This container-based release of the Umu Runtime is used for Proton 5.13,
6.3 and 7.0, and as part of *Umu Linux Runtime 1.0 (scout)*.

For general information please see
<https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/main/docs/container-runtime.md>
and
<https://gitlab.steamos.cloud/steamrt/steamrt/-/blob/steamrt/soldier/README.md>

Release notes
-------------

Please see
<https://github.com/Open-Wine-Components/umu-runtime/-/wikis/Soldier-release-notes>

Known issues
------------

Please see
<https://github.com/ValveSoftware/steam-runtime/blob/master/doc/steamlinuxruntime-known-issues.md>

Reporting bugs
--------------

Please see
<https://github.com/ValveSoftware/steam-runtime/blob/master/doc/reporting-steamlinuxruntime-bugs.md>

Development and debugging
-------------------------

The runtime's behaviour can be changed by running the Steam client with
environment variables set.

`UMU_LINUX_RUNTIME_LOG=1` will enable logging. Log files appear in
`UmuLinuxRuntime_soldier/var/slr-*.log`, with filenames containing the app ID.
`slr-latest.log` is a symbolic link to whichever one was created most
recently.

`UMU_LINUX_RUNTIME_VERBOSE=1` produces more detailed log output,
either to a log file (if `UMU_LINUX_RUNTIME_LOG=1` is also used) or to
the same place as `steam` output (otherwise).

`PRESSURE_VESSEL_SHELL=instead` runs an interactive shell in the
container instead of running the game.

Please see
<https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/main/docs/distro-assumptions.md>
for details of assumptions made about the host operating system, and some
advice on debugging the container runtime on new Linux distributions.

Umu Runtime 2 'soldier' is not intended to be used directly for native
Linux games. Native Linux games should either target Umu Runtime 1
'scout', or target Umu Runtime 3 'sniper' and be specifically marked
to run under sniper. For more information, please see
<https://gitlab.steamos.cloud/steamrt/steam-runtime-tools/-/blob/main/docs/slr-for-game-developers.md#soldier>.

Licensing and copyright
-----------------------

The Umu Runtime contains many third-party software packages under
various open-source licenses.

For full source code, please see the version-numbered subdirectories of
<https://open-wine-components.github.io/umu-runtime/umurt1/images/>
<https://open-wine-components.github.io/umu-runtime/umurt2/images/>
corresponding to the version numbers listed in VERSIONS.txt.
