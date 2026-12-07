Format: 3.0 (quilt)
Source: sdl2-compat
Binary: libsdl2-2.0-0, libsdl2-compat, libsdl2-dev, libsdl2-compat-dev, libsdl2-compat-shim, libsdl2-compat-tests
Architecture: any
Version: 2.32.74+ds-1~steamrt3.1+umu4.1
Maintainer: Debian SDL packages maintainers <pkg-sdl-maintainers@lists.alioth.debian.org>
Uploaders:  Simon McVittie <smcv@debian.org>, Stephen Kitt <skitt@debian.org>,
Homepage: https://github.com/libsdl-org/sdl2-compat
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/sdl-team/sdl2-compat
Vcs-Git: https://salsa.debian.org/sdl-team/sdl2-compat.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, clang, cmake, gnome-desktop-testing, libsdl2-ttf-dev
Build-Depends: debhelper-compat (= 13), dh-sequence-dlopenlibdeps, cmake, libgl-dev <!nocheck> <!noinsttest>, libgles-dev [!hurd-any] <!nocheck> <!noinsttest>, libsdl3-dev (>= 3.2.12), libvulkan-dev <!nocheck> <!noinsttest>, libx11-dev <!nocheck> <!noinsttest>, ninja-build
Package-List:
 libsdl2-2.0-0 deb libs optional arch=any
 libsdl2-compat deb oldlibs optional arch=any
 libsdl2-compat-dev deb oldlibs optional arch=any
 libsdl2-compat-shim deb oldlibs optional arch=any
 libsdl2-compat-tests deb misc optional arch=any profile=!noinsttest
 libsdl2-dev deb libdevel optional arch=any
Checksums-Sha1:
 ca3ef83674c7716b52249dda6c78213ffa0da57a 1240220 sdl2-compat_2.32.74+ds.orig.tar.xz
 dce1afbac1f6ebc0d0c08b4e015b9153da24b9bc 30000 sdl2-compat_2.32.74+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 a13e244b3f1964df163bb28fb2c78138baf4d810ca2364c5956d0d09c6bdc8cf 1240220 sdl2-compat_2.32.74+ds.orig.tar.xz
 7e1b4baed50cc6e103dcb25cd930a04a9ea000f17b10c77dac7613c6cec271f5 30000 sdl2-compat_2.32.74+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Files:
 cf1d8d6e031dc7a49c509dbe67b2d0a3 1240220 sdl2-compat_2.32.74+ds.orig.tar.xz
 ec6cd80f2df3f213dd75cb1715627f90 30000 sdl2-compat_2.32.74+ds-1~steamrt3.1+umu4.1.debian.tar.xz
