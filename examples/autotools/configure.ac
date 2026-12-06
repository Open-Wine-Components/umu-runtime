dnl Copyright © 2019 Collabora Ltd
dnl SPDX-License-Identifier: BSD-3-Clause
dnl (See debian/copyright)

AC_PREREQ([2.60])
AC_INIT([hello], [0.0])
AC_CONFIG_AUX_DIR([build-aux])
AC_CONFIG_MACRO_DIR([m4])

AM_INIT_AUTOMAKE([-Wno-portability foreign])
AM_MAINTAINER_MODE([enable])
AM_SILENT_RULES([yes])

AC_CONFIG_SRCDIR([hello.c])
AC_CONFIG_HEADERS([config.h])
AC_USE_SYSTEM_EXTENSIONS
AC_SYS_LARGEFILE

PKG_CHECK_MODULES([GLIB], [glib-2.0])

LT_INIT

AC_CONFIG_FILES([Makefile])
AC_OUTPUT
