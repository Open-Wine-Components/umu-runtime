# Copyright 2021-2025 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

install_data(
    'clang.cmake',
    'gcc.cmake',
    install_dir : get_option('datadir') / 'steamrt' / 'cmake',
)

foreach compiler : [
    { 'prefix': 'gcc', 'versions': gcc_versions, },
    { 'prefix': 'clang', 'versions': clang_versions, },
]
    prefix = compiler['prefix']
    suffix = compiler.get('suffix', '')
    foreach version : compiler['versions']
        configure_file(
            configuration: { 'VERSION': version },
            input: '@0@-@1@@2@.in'.format(prefix, 'VERSION', suffix),
            output: '@0@-@1@@2@.cmake'.format(prefix, version, suffix),
            install_dir : get_option('datadir') / 'steamrt' / 'cmake',
        )
    endforeach
endforeach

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

            configure_file(
                configuration: {
                    'CMAKE_SYSTEM_NAME': architecture.get('CMAKE_SYSTEM_NAME', 'Linux'),
                    'CMAKE_SYSTEM_PROCESSOR': architecture['CMAKE_SYSTEM_PROCESSOR'],
                    'DEB_HOST_GNU_TYPE': architecture['DEB_HOST_GNU_TYPE'],
                    'DEB_HOST_MULTIARCH': architecture['DEB_HOST_MULTIARCH'],
                    'SUFFIX': suffix,
                },
                input: '@0@.cmake.in'.format(name),
                output: '@0@@1@@2@.cmake'.format(prefix, name, suffix),
                install_dir : get_option('datadir') / 'steamrt' / 'cmake',
            )
        endforeach
    endforeach
endforeach

# Multilib cross-compiling for i386 on amd64
if host_machine.cpu_family() in ['x86_64', 'x86']
    install_data(
        'gcc-m32.cmake',
        install_dir : get_option('datadir') / 'steamrt' / 'cmake',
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
                output: '@0@-@1@@2@.cmake'.format(prefix, version, suffix),
                install_dir : get_option('datadir') / 'steamrt' / 'cmake',
            )
        endforeach
    endforeach
endif

# vim:set sw=4 sts=4 et:
