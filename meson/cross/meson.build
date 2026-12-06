# Copyright 2021-2025 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Multiarch cross-compiling
foreach architecture : steamrt_cross_architectures
    prefix = architecture['DEB_HOST_GNU_TYPE'] + '-'

    foreach compiler : [
        { 'name': 'gcc', 'versions': [''] + gcc_versions, },
        { 'name': 'clang', 'versions': [''] + clang_versions, },
    ]
        name = compiler['name']

        foreach version : compiler['versions']
            if version == ''
                suffix = ''
            else
                suffix = '-' + version
            endif

            if (
                host_machine.cpu_family() == architecture['MESON_CPU_FAMILY']
                or (
                    host_machine.cpu_family() == 'x86_64'
                    and architecture['MESON_CPU_FAMILY'] == 'x86'
                )
            )
                maybe_set_exe_wrapper = 'exe_wrapper = \'env\''
            else
                maybe_set_exe_wrapper = ''
            endif

            configure_file(
                configuration: {
                    'CMAKE_SYSTEM_NAME': architecture.get('CMAKE_SYSTEM_NAME', 'Linux'),
                    'CMAKE_SYSTEM_PROCESSOR': architecture['CMAKE_SYSTEM_PROCESSOR'],
                    'DEB_HOST_ARCH': architecture['DEB_HOST_ARCH'],
                    'DEB_HOST_ARCH_ABI': architecture['DEB_HOST_ARCH_ABI'],
                    'DEB_HOST_ARCH_BITS': architecture['DEB_HOST_ARCH_BITS'],
                    'DEB_HOST_ARCH_CPU': architecture['DEB_HOST_ARCH_CPU'],
                    'DEB_HOST_ARCH_ENDIAN': architecture['DEB_HOST_ARCH_ENDIAN'],
                    'DEB_HOST_ARCH_LIBC': architecture['DEB_HOST_ARCH_LIBC'],
                    'DEB_HOST_ARCH_OS': architecture['DEB_HOST_ARCH_OS'],
                    'DEB_HOST_GNU_CPU': architecture['DEB_HOST_GNU_CPU'],
                    'DEB_HOST_GNU_SYSTEM': architecture['DEB_HOST_GNU_SYSTEM'],
                    'DEB_HOST_GNU_TYPE': architecture['DEB_HOST_GNU_TYPE'],
                    'DEB_HOST_MULTIARCH': architecture['DEB_HOST_MULTIARCH'],
                    'MAYBE_SET_EXE_WRAPPER': maybe_set_exe_wrapper,
                    'MESON_CPU_FAMILY': architecture['MESON_CPU_FAMILY'],
                    'SUFFIX': suffix,
                },
                input: '@0@.in'.format(name),
                output: '@0@@1@@2@.txt'.format(prefix, name, suffix),
                install_dir : get_option('datadir') / 'meson' / 'cross',
            )
        endforeach
    endforeach
endforeach

install_data(
    'mold.txt',
    install_dir : get_option('datadir') / 'meson' / 'cross',
)

# Multilib cross-compiling for i386 on amd64
if host_machine.cpu_family() in ['x86_64', 'x86']
    install_data(
        'gcc-m32.txt',
        install_dir : get_option('datadir') / 'meson' / 'cross',
    )

    foreach compiler : [
        { 'prefix': 'gcc', 'suffix': '-m32', 'versions': gcc_versions, },
    ]
        prefix = compiler['prefix']
        suffix = compiler.get('suffix', '')
        foreach version : compiler['versions']
            configure_file(
                configuration: { 'VERSION': version },
                input: '@0@-@1@@2@.in'.format(prefix, 'VERSION', suffix),
                output: '@0@-@1@@2@.txt'.format(prefix, version, suffix),
                install_dir : get_option('datadir') / 'meson' / 'cross',
            )
        endforeach
    endforeach
endif

# vim:set sw=4 sts=4 et:
