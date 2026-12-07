Format: 3.0 (quilt)
Source: pipewire
Binary: libpipewire-0.3-0t64, libpipewire-0.3-common, libpipewire-0.3-dev, libpipewire-0.3-modules, libspa-0.2-dev, libspa-0.2-modules, pipewire, pipewire-bin, pipewire-tests
Architecture: any all
Version: 1.4.2-1+steamrt4.1+umu4.1
Maintainer: Utopia Maintenance Team <pkg-utopia-maintainers@alioth-lists.debian.net>
Uploaders: Jeremy Bicha <jbicha@debian.org>, Dylan Aïssi <daissi@debian.org>
Homepage: https://pipewire.org/
Standards-Version: 4.7.2
Vcs-Browser: https://salsa.debian.org/utopia-team/pipewire
Vcs-Git: https://salsa.debian.org/utopia-team/pipewire.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, gnome-desktop-testing, pkg-config
Build-Depends: debhelper-compat (= 13), dpkg-dev (>= 1.22.5), libdbus-1-dev, libglib2.0-dev, libsdl2-dev <!noinsttest>, libsndfile1-dev, libssl-dev, meson (>= 0.61.1), pkgconf
Build-Conflicts: libfdk-aac-dev
Package-List:
 libpipewire-0.3-0t64 deb libs optional arch=any
 libpipewire-0.3-common deb libs optional arch=all
 libpipewire-0.3-dev deb libdevel optional arch=any
 libpipewire-0.3-modules deb libs optional arch=any
 libspa-0.2-dev deb libdevel optional arch=any
 libspa-0.2-modules deb libs optional arch=any
 pipewire deb video optional arch=any
 pipewire-bin deb video optional arch=any
 pipewire-tests deb misc optional arch=any profile=!noinsttest
Checksums-Sha1:
 b6a19c4079ed2d164c2dcd7c4f924d76b193ca1b 1917345 pipewire_1.4.2.orig.tar.bz2
 4f5e6ad233602bb9af268fa40103622fffdc1947 29632 pipewire_1.4.2-1+steamrt4.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 aa9098001e1bc2f7742140727e19bcd57812b686840923afda2be6c227b88bf0 1917345 pipewire_1.4.2.orig.tar.bz2
 87315620bdfd5755c2eb474245bc49b8e773acf809898a896b1c7f70c0e4c503 29632 pipewire_1.4.2-1+steamrt4.1+umu4.1.debian.tar.xz
Files:
 f383b1219b1b5e03a7ce8a2c80e1c466 1917345 pipewire_1.4.2.orig.tar.bz2
 8ea1f815fd810bfb8c3141a005b247e5 29632 pipewire_1.4.2-1+steamrt4.1+umu4.1.debian.tar.xz
