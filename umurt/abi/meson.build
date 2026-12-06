# Copyright 2021 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

abi_json = custom_target(
    'steam-runtime-abi.json',
    output : 'steam-runtime-abi.json',
    input : 'steam-runtime-abi.yaml',
    command : [
        python,
        files('yaml-to-json.py'),
        '@INPUT@',
        '@OUTPUT@',
    ],
    depend_files : [files('yaml-to-json.py')],
    install : true,
    install_dir : 'lib/steamrt',
)

custom_target(
    'libcapsule-knowledge.keyfile',
    output : 'libcapsule-knowledge.keyfile',
    input : abi_json,
    command : [
        python,
        files('generate-libcapsule-knowledge.py'),
        '@INPUT@',
        '@OUTPUT@',
    ],
    depend_files : [files('generate-libcapsule-knowledge.py')],
    install : true,
    install_dir : 'lib/steamrt',
)

install_subdir(
    'expectations',
    install_dir : 'lib/steamrt',
)

# vim:set sw=4 sts=4 et:
