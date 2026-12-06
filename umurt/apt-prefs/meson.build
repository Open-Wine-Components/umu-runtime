# Copyright 2023 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

install_data(
    '80umurt-no-runtime-overlay.pref',
    install_dir: get_option('sysconfdir') / 'apt' / 'preferences.d',
)

configure_file(
    input: '90umurt.pref.in',
    output: '90umurt.pref',
    configuration: data_config,
    install_dir: get_option('sysconfdir') / 'apt' / 'preferences.d',
)
