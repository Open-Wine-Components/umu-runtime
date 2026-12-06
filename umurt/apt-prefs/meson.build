# Copyright 2023 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

install_data(
    '80steamrt-no-runtime-overlay.pref',
    install_dir: get_option('sysconfdir') / 'apt' / 'preferences.d',
)

configure_file(
    input: '90steamrt.pref.in',
    output: '90steamrt.pref',
    configuration: data_config,
    install_dir: get_option('sysconfdir') / 'apt' / 'preferences.d',
)
