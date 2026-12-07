Format: 3.0 (native)
Source: umurt
Binary: umurt-container, umurt-container-host-compat, umurt-crossbuild-amd64, umurt-crossbuild-arm64, umurt-crossbuild-i386, umurt-dev, umurt-customizations, umurt-libdebug, umurt-libdebug-non-multiarch, umurt-libdevel, umurt-libdevel-non-multiarch, umurt-libs, umurt-toolbx
Architecture: any all
Version: 4.20261029.0+umu4.1
Maintainer: Open-Wine-Components <umu-runtime@users.noreply.github.com>
Homepage: https://open-wine-components.github.io/umu-runtime/
Standards-Version: 3.9.2
Vcs-Browser: https://github.com/Open-Wine-Components/umu-runtime
Vcs-Git: https://github.com/Open-Wine-Components/umu-runtime
Testsuite: autopkgtest
Build-Depends: clang (>= 1:19), debhelper-compat (= 13), gcc (>= 4:14), libc6-dev (>= 2.36), libglib2.0-dev, meson (>= 0.56), python3:native, python3-yaml:native
Package-List:
 umurt-container deb misc extra arch=any
 umurt-container-host-compat deb misc extra arch=any
 umurt-crossbuild-amd64 deb devel extra arch=any
 umurt-crossbuild-arm64 deb devel extra arch=any
 umurt-crossbuild-i386 deb devel extra arch=any
 umurt-customizations deb devel extra arch=all
 umurt-dev deb devel extra arch=any
 umurt-libdebug deb debug extra arch=any
 umurt-libdebug-non-multiarch deb debug extra arch=any
 umurt-libdevel deb devel extra arch=any
 umurt-libdevel-non-multiarch deb devel extra arch=any
 umurt-libs deb libs extra arch=any
 umurt-toolbx deb devel extra arch=all
Checksums-Sha1:
 fd2dd9f51143ffc9ad0140713f1cb1dd03d4fa96 173640 umurt_4.20261029.0+umu4.1.tar.xz
Checksums-Sha256:
 a4e4ca3d0678f3a546e24414a985fb806e69e364be36b23432249860c72b48a7 173640 umurt_4.20261029.0+umu4.1.tar.xz
Files:
 bb37a66c1f083b0a06e98d290767c600 173640 umurt_4.20261029.0+umu4.1.tar.xz
Original-Maintainer: Valve Corporation <linux@steampowered.com>
