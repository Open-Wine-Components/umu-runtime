# Copyright © 2019-2025 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

project(
    'hello-ogg', 'c',
    default_options: [
        'c_std=c99',
        'warning_level=3',
    ],
    meson_version : '>=0.56.0',
)

foreach test_name : ['ogg', 'vorbis', 'vorbisenc', 'vorbisfile']
    deps = [dependency(test_name)]

    if test_name == 'vorbisenc'
        deps += dependency('vorbis')
    endif

    exe = executable(
        'hello-' + test_name,
        'hello-' + test_name + '.c',
        dependencies: deps,
    )
    test(test_name, exe)
endforeach
