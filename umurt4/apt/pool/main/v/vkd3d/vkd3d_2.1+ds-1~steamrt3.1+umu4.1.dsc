Format: 3.0 (quilt)
Source: vkd3d
Binary: libvkd3d-doc, libvkd3d-headers, libvkd3d-dev, libvkd3d1, libvkd3d-utils1, libvkd3d-shader1, vkd3d-demos, vkd3d-compiler
Architecture: all amd64 arm64 i386
Version: 2.1+ds-1~steamrt3.1+umu4.1
Maintainer: Debian Wine Party <debian-wine@lists.debian.org>
Uploaders:  Michael Gilbert <mgilbert@debian.org>, Stephen Kitt <skitt@debian.org>,
Homepage: http://www.winehq.org
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/wine-team/vkd3d
Vcs-Git: https://salsa.debian.org/wine-team/vkd3d.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, pkg-config, xauth, xvfb
Build-Depends: bison, debhelper-compat (= 13), flex, pkg-config, spirv-headers, libjson-perl, libncurses-dev, libvulkan-dev (>= 1.3.228), libxcb-util-dev, libxcb-icccm4-dev, libxcb-keysyms1-dev
Build-Depends-Arch: help2man, mingw-w64-tools, gcc-mingw-w64-i686 [i386 amd64], gcc-mingw-w64-x86-64 [i386 amd64], libegl-mesa0 <!nocheck>, libglx-mesa0 <!nocheck>, mesa-vulkan-drivers <!nocheck>
Build-Depends-Indep: doxygen, graphviz, mingw-w64-tools, texlive-latex-extra, texlive-plain-generic, texlive-fonts-recommended
Package-List:
 libvkd3d-dev deb libdevel optional arch=amd64,arm64,i386
 libvkd3d-doc deb doc optional arch=all
 libvkd3d-headers deb libdevel optional arch=all
 libvkd3d-shader1 deb libs optional arch=amd64,arm64,i386
 libvkd3d-utils1 deb libs optional arch=amd64,arm64,i386
 libvkd3d1 deb libs optional arch=amd64,arm64,i386
 vkd3d-compiler deb devel optional arch=amd64,arm64,i386
 vkd3d-demos deb devel optional arch=amd64,arm64,i386
Checksums-Sha1:
 5ad730bb213688614280412b4223c97675bfefa1 1166292 vkd3d_2.1+ds.orig.tar.xz
 11bf90a84af3318670b2f1888887ea0932ab2f0b 13016 vkd3d_2.1+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 475fa93a5d1e2a8506e1a3c4ca0678de5d934fcf2d9fbbf697d1f93eaa2e7e46 1166292 vkd3d_2.1+ds.orig.tar.xz
 5af62fd4a22e9b2dc6760a5fbd065628c96c95eded76e0ee303505c71cea1e5c 13016 vkd3d_2.1+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Files:
 c35f3906d55e29cf23edca9464606b73 1166292 vkd3d_2.1+ds.orig.tar.xz
 91bb1c523d2d32e202cfa814fcdb69af 13016 vkd3d_2.1+ds-1~steamrt3.1+umu4.1.debian.tar.xz
