# Copyright 2021-2025 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

install_data(
    'clang.txt',
    'gcc.txt',
    'mold.txt',
    install_dir : get_option('datadir') / 'meson' / 'native',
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
            output: '@0@-@1@@2@.txt'.format(prefix, version, suffix),
            install_dir : get_option('datadir') / 'meson' / 'native',
        )
    endforeach
endforeach

# vim:set sw=4 sts=4 et:
