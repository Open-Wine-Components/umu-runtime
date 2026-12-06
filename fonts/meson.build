# Copyright 2021 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Tell fontconfig where to look for host's fonts
install_data(
    '50-flatpak.conf',
    install_dir : get_option('sysconfdir') / 'fonts/conf.avail',
)
# We rely on debian/steamrt-container-host-compat to create the conf.d
# symlink (Meson didn't get install_symlink until 0.61)

# vim:set sw=4 sts=4 et:
