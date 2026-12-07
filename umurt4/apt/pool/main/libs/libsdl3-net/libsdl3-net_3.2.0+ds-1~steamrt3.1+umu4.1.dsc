Format: 3.0 (quilt)
Source: libsdl3-net
Binary: libsdl3-net0, libsdl3-net-dev, libsdl3-net-doc, libsdl3-net-tests
Architecture: any all
Version: 3.2.0+ds-1~steamrt3.1+umu4.1
Maintainer: Debian SDL packages maintainers <pkg-sdl-maintainers@lists.alioth.debian.org>
Uploaders:  Manuel A. Fernandez Montecelo <mafm@debian.org>, Simon McVittie <smcv@debian.org>,
Homepage: https://github.com/libsdl-org/SDL_net
Description: Network library for Simple DirectMedia Layer 3
 SDL_net is a portable network library for use with SDL. Its goal
 is to simplify the use of the usual socket interfaces and use SDL
 infrastructure to handle some portability things (such as threading
 and reporting errors).
 .
 This library does not yet have a stable ABI. Other packages in Debian
 should not depend on it until its first upstream stable release (3.2.0).
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/sdl-team/libsdl3-net
Vcs-Git: https://salsa.debian.org/sdl-team/libsdl3-net.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, cmake, ninja-build, pkg-config, xauth, xvfb
Build-Depends: debhelper-compat (= 13), cmake, libsdl3-dev (>= 3.4.0), pkg-config
Package-List:
 libsdl3-net-dev deb libdevel optional arch=any
 libsdl3-net-doc deb doc optional arch=all profile=!nodoc
 libsdl3-net-tests deb misc optional arch=any profile=!noinsttest
 libsdl3-net0 deb libs optional arch=any
Checksums-Sha1:
 c0e35b63244d28bc1b6e386ad7ce3012de5402ca 108912 libsdl3-net_3.2.0+ds.orig.tar.xz
 7b308005331c47f710aabfd55ce63ce19d22126d 9672 libsdl3-net_3.2.0+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 2e608342f7cdb0eb0f92bacd2f9e4fcdbe080782e73e9ea6f1eeff2045f2ec4d 108912 libsdl3-net_3.2.0+ds.orig.tar.xz
 3c255c46d2a0795bdcd05690a0d1be5757958fee9de6bc8250028498ff4a23a2 9672 libsdl3-net_3.2.0+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Files:
 e6cd636741b957b22304dbc489a8cf36 108912 libsdl3-net_3.2.0+ds.orig.tar.xz
 06b9c79a646635c0f2244de9e3b230b5 9672 libsdl3-net_3.2.0+ds-1~steamrt3.1+umu4.1.debian.tar.xz
