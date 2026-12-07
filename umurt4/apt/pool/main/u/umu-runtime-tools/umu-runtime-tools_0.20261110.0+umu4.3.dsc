Format: 3.0 (native)
Source: umu-runtime-tools
Binary: libumu-runtime-shim-libcurl-bin, libumu-runtime-shim-libcurl4, libumu-runtime-tools-0-0, libumu-runtime-tools-0-dev, libumu-runtime-tools-0-doc, libumu-runtime-tools-0-helpers, libumu-runtime-tools-0-relocatable-libs, libumu-runtime-tools-0-tests, pressure-vessel-relocatable, pressure-vessel-libs-amd64, pressure-vessel-libs-i386, umu-runtime-tools-bin, umu-runtime-tools-minimal, umu-runtime-tools-ui
Architecture: any all
Version: 0.20261110.0+umu4.3
Maintainer: Open-Wine-Components <umu-runtime@users.noreply.github.com>
Standards-Version: 4.3.0
Vcs-Browser: https://github.com/Open-Wine-Components/umu-runtime
Vcs-Git: https://github.com/Open-Wine-Components/umu-runtime
Testsuite: autopkgtest
Testsuite-Triggers: dpkg-dev, gnome-desktop-testing
Build-Depends: base-files (>= 6.5ubuntu6.8+steamrt1.2), chrpath, debhelper (>= 9), g++ (>= 4:4.8) <!cross> | g++-4.8 <!cross>, gcc (>= 4:4.8) <!cross> | gcc-4.8 <!cross>, glslang-tools, gtk-doc-tools <!nodoc>, libcap-dev, libdbus-1-dev, libdrm-dev, libelf-dev, libfontconfig-dev, libgl1-mesa-dev | libgl-dev, libglib2.0-dev (>= 2.58), libjson-glib-dev (>= 1.0), libsdl2-dev | libsdl2-compat-dev, libsdl2-ttf-dev, libudev1 <!nocheck> | libudev0 <!nocheck>, libva-dev, libvdpau-dev, libvulkan-dev, libwaffle-dev (>= 1.6), libx11-dev, libxau-dev, libxcb1-dev, libxrandr-dev, locales <!nocheck> | locales-all <!nocheck>, meson (>= 0.56.2), pandoc, python3:any | python3, python3:any (>= 3.5) | python3 (>= 3.5) | python3.5:any | python3.5, zlib1g <!nocheck>
Build-Depends-Indep: libglib2.0-doc
Build-Conflicts: libumu-runtime-tools-0-helpers (<< 0.20191204.0~), libumu-runtime-tools-0-relocatable-libs
Package-List:
 libumu-runtime-shim-libcurl-bin deb misc optional arch=amd64,i386 profile=pkg.umurt.scout
 libumu-runtime-shim-libcurl4 deb libs optional arch=amd64,i386 profile=pkg.umurt.scout
 libumu-runtime-tools-0-0 deb libdevel optional arch=any
 libumu-runtime-tools-0-dev deb libdevel optional arch=any
 libumu-runtime-tools-0-doc deb doc optional arch=all
 libumu-runtime-tools-0-helpers deb misc optional arch=any
 libumu-runtime-tools-0-relocatable-libs deb misc optional arch=any
 libumu-runtime-tools-0-tests deb misc optional arch=any
 pressure-vessel-libs-amd64 deb libs optional arch=amd64
 pressure-vessel-libs-i386 deb libs optional arch=i386
 pressure-vessel-relocatable deb games optional arch=any
 umu-runtime-tools-bin deb misc optional arch=any
 umu-runtime-tools-minimal deb misc optional arch=any
 umu-runtime-tools-ui deb x11 optional arch=any
Checksums-Sha1:
 c1905da5ba2fdd587cd99bc768b9846c3127cb7b 1331936 umu-runtime-tools_0.20261110.0+umu4.3.tar.xz
Checksums-Sha256:
 280a5eb810e98e83f211725cde6642e334bd553c96a47c72679a895b1f6e5b5b 1331936 umu-runtime-tools_0.20261110.0+umu4.3.tar.xz
Files:
 ea6319ff29dce72ec72eedde8be45c0f 1331936 umu-runtime-tools_0.20261110.0+umu4.3.tar.xz
Original-Maintainer: Valve Corporation <linux@steampowered.com>
