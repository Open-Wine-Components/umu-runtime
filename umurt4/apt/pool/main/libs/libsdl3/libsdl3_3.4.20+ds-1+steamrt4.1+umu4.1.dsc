Format: 3.0 (quilt)
Source: libsdl3
Binary: libsdl3-0, libsdl3-dev, libsdl3-tests
Architecture: any
Version: 3.4.20+ds-1+steamrt4.1+umu4.1
Maintainer: Debian SDL packages maintainers <pkg-sdl-maintainers@lists.alioth.debian.org>
Uploaders:  Manuel A. Fernandez Montecelo <mafm@debian.org>, Felix Geyer <fgeyer@debian.org>, Simon McVittie <smcv@debian.org>,
Homepage: https://www.libsdl.org/
Description: Simple DirectMedia Layer, version 3
 SDL is a cross-platform library designed to make it easy to write
 multimedia software such as games and emulators.
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/sdl-team/libsdl3
Vcs-Git: https://salsa.debian.org/sdl-team/libsdl3.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, clang, cmake, gnome-desktop-testing, pkgconf
Build-Depends: debhelper-compat (= 13), dh-sequence-dlopenlibdeps, dpkg-build-api (= 1), cmake, glslang-tools (>= 12), libasound2-dev [linux-any], libdbus-1-dev, libdecor-0-dev (>= 0.2.0) [linux-any], libdrm-dev [linux-any], libegl-dev, libfribidi-dev, libgbm-dev [linux-any], libgl-dev, libgles-dev, libibus-1.0-dev, libopengl-dev, libpipewire-0.3-dev (>= 0.3.44) [linux-any], libpulse-dev, libthai-dev, libudev-dev [linux-any], liburing-dev [linux-any], libvulkan-dev, libwayland-dev [linux-any], libx11-dev, libxcursor-dev, libxext-dev, libxfixes-dev, libxi-dev, libxinerama-dev, libxkbcommon-dev, libxrandr-dev, libxss-dev, libxt-dev, libxtst-dev, libxv-dev, libxxf86vm-dev, ninja-build, pkgconf, wayland-protocols, xxd
Package-List:
 libsdl3-0 deb libs optional arch=any
 libsdl3-dev deb libdevel optional arch=any
 libsdl3-tests deb misc optional arch=any profile=!noinsttest
Checksums-Sha1:
 34667bf69816db2feeede7672cc1219c621bfa81 11564220 libsdl3_3.4.20+ds.orig.tar.xz
 6eb5fa093af99edd0af06e2739565c5b63f41a4f 55260 libsdl3_3.4.20+ds-1+steamrt4.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 c13666bc0c01f6090b646b3cdcf1f2cda9ff35ad0f18e7aeb5bcd0c2c30ca9f8 11564220 libsdl3_3.4.20+ds.orig.tar.xz
 a65c34ca9c3985dff8de21529b422cfd412f4b25f4bc47b1d07758ae277e137a 55260 libsdl3_3.4.20+ds-1+steamrt4.1+umu4.1.debian.tar.xz
Files:
 b120cae02e98ae05cd651e01b5417d3e 11564220 libsdl3_3.4.20+ds.orig.tar.xz
 d53f47f8c9fbb5d90ea9e960a7fa8ee4 55260 libsdl3_3.4.20+ds-1+steamrt4.1+umu4.1.debian.tar.xz
