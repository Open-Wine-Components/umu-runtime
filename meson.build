# Copyright 2021-2025 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

project(
    'steamrt', 'c',
    default_options: [
        'c_std=c99',
        'warning_level=3',
    ],
    meson_version : '>=0.56.0',
)

major_version = '4'
codename = 'steamrt' + major_version
debian_codename = 'trixie'

gcc_major = run_command('gcc', '-dumpversion', check: true).stdout().strip()
clang_major = run_command(
    'clang', '-dumpversion',
    check: true,
).stdout().strip().split('.')[0]

gcc_versions = [gcc_major]
clang_versions = [clang_major]

# https://wiki.debian.org/ArchitectureSpecificsMemo#Summary
steamrt_cross_architectures = [
    {
        # In practice the same as uname -m
        'CMAKE_SYSTEM_PROCESSOR': 'aarch64',
        # dpkg-architecture -aarm64 | grep '^DEB_HOST'
        'DEB_HOST_ARCH': 'arm64',
        'DEB_HOST_ARCH_ABI': 'base',
        'DEB_HOST_ARCH_BITS': '64',
        'DEB_HOST_ARCH_CPU': 'arm64',
        'DEB_HOST_ARCH_ENDIAN': 'little',
        'DEB_HOST_ARCH_LIBC': 'gnu',
        'DEB_HOST_ARCH_OS': 'linux',
        'DEB_HOST_GNU_CPU': 'aarch64',
        'DEB_HOST_GNU_SYSTEM': 'linux-gnu',
        'DEB_HOST_GNU_TYPE': 'aarch64-linux-gnu',
        'DEB_HOST_MULTIARCH': 'aarch64-linux-gnu',
        # https://mesonbuild.com/Reference-tables.html#cpu-families
        'MESON_CPU_FAMILY': 'aarch64',
    },
    {
        # In practice the same as uname -m
        'CMAKE_SYSTEM_PROCESSOR': 'i686',
        # dpkg-architecture -ai386 | grep '^DEB_HOST'
        'DEB_HOST_ARCH': 'i386',
        'DEB_HOST_ARCH_ABI': 'base',
        'DEB_HOST_ARCH_BITS': '32',
        'DEB_HOST_ARCH_CPU': 'i386',
        'DEB_HOST_ARCH_ENDIAN': 'little',
        'DEB_HOST_ARCH_LIBC': 'gnu',
        'DEB_HOST_ARCH_OS': 'linux',
        'DEB_HOST_GNU_CPU': 'i686',
        'DEB_HOST_GNU_SYSTEM': 'linux-gnu',
        'DEB_HOST_GNU_TYPE': 'i686-linux-gnu',
        'DEB_HOST_MULTIARCH': 'i386-linux-gnu',
        # https://mesonbuild.com/Reference-tables.html#cpu-families
        'MESON_CPU_FAMILY': 'x86',
    },
    {
        # In practice the same as uname -m
        'CMAKE_SYSTEM_PROCESSOR': 'x86_64',
        # dpkg-architecture -aamd64 | grep '^DEB_HOST'
        'DEB_HOST_ARCH': 'amd64',
        'DEB_HOST_ARCH_ABI': 'base',
        'DEB_HOST_ARCH_BITS': '64',
        'DEB_HOST_ARCH_CPU': 'amd64',
        'DEB_HOST_ARCH_ENDIAN': 'little',
        'DEB_HOST_ARCH_LIBC': 'gnu',
        'DEB_HOST_ARCH_OS': 'linux',
        'DEB_HOST_GNU_CPU': 'x86_64',
        'DEB_HOST_GNU_SYSTEM': 'linux-gnu',
        'DEB_HOST_GNU_TYPE': 'x86_64-linux-gnu',
        'DEB_HOST_MULTIARCH': 'x86_64-linux-gnu',
        # https://mesonbuild.com/Reference-tables.html#cpu-families
        'MESON_CPU_FAMILY': 'x86_64',
    },
]

data_config = configuration_data()
data_config.set('codename', codename)
data_config.set('debian_codename', debian_codename)
data_config.set('major_version', major_version)
data_config.set('gcc_major', gcc_major)
data_config.set('clang_major', clang_major)

python = find_program('python3', required : true)

subdir('abi')
subdir('apt-prefs')
subdir('cmake')
subdir('data')
subdir('dpkg')
subdir('fonts')
subdir('hooks')
subdir('meson')
subdir('pulseaudio')
subdir('tests')

# vim:set sw=4 sts=4 et:
