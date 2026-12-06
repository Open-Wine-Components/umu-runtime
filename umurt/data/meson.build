# Copyright 2024 Collabora Ltd.
# SPDX-License-Identifier: BSD-3-Clause

gnome = import('gnome')

schemas = [
    'org.freedesktop.ibus.engine.anthy.gschema.xml',
    'org.freedesktop.ibus.engine.hangul.gschema.xml',
    'org.freedesktop.ibus.engine.table.gschema.xml',
]

install_data(
    schemas,
    install_dir : get_option('datadir') / 'glib-2.0' / 'schemas',
)

gnome.compile_schemas(depend_files : schemas)

# vim:set sw=4 sts=4 et:
