# Copyright © 2019 Collabora Ltd
# SPDX-License-Identifier: BSD-3-Clause
# (See debian/copyright)

ACLOCAL_AMFLAGS = -I m4

AM_CPPFLAGS = \
	-include config.h \
	$(NULL)

AM_CFLAGS = \
	$(GLIB_CFLAGS) \
	$(NULL)

bin_PROGRAMS = hello

hello_LDADD = $(GLIB_LIBS)
