Format: 3.0 (quilt)
Source: dxvk
Binary: dxvk, dxvk-wine32, dxvk-wine64, dxvk-wine32-development, dxvk-wine64-development, libdxvk-native-dev, libdxvk-dxgi0, libdxvk-d3d8-0, libdxvk-d3d9-0, libdxvk-d3d10core0, libdxvk-d3d11-0
Architecture: any all
Version: 2.7.1-2+steamrt3.1+umu4.1
Maintainer: Marc Dequènes (Duck) <Duck@DuckCorp.org>
Homepage: https://github.com/doitsujin/dxvk
Standards-Version: 4.7.2
Vcs-Browser: https://salsa.debian.org/debian/dxvk
Vcs-Git: https://salsa.debian.org/debian/dxvk.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, libsdl2-dev, libsdl3-dev, pkg-config, wine, wine32, wine64, xauth, xvfb
Build-Depends: debhelper-compat (= 13), glslang-tools, meson, ninja-build, libsdl2-dev, libsdl3-dev, libvulkan-dev, spirv-headers, rename, llvm
Package-List:
 dxvk deb utils optional arch=all profile=!nowindows
 dxvk-wine32 deb libs optional arch=i386,armhf profile=!nowindows
 dxvk-wine32-development deb oldlibs optional arch=i386,armhf profile=!nowindows
 dxvk-wine64 deb libs optional arch=amd64,arm64 profile=!nowindows
 dxvk-wine64-development deb oldlibs optional arch=amd64,arm64 profile=!nowindows
 libdxvk-d3d10core0 deb libs optional arch=any
 libdxvk-d3d11-0 deb libs optional arch=any
 libdxvk-d3d8-0 deb libs optional arch=any
 libdxvk-d3d9-0 deb libs optional arch=any
 libdxvk-dxgi0 deb libs optional arch=any
 libdxvk-native-dev deb libdevel optional arch=any
Checksums-Sha1:
 63af94eb76dd444c728a3650b8cbdb0bd6fd09fb 94357 dxvk_2.7.1.orig-libdisplay-info.tar.gz
 5c11a98e34b7b0f369e71ba14d0cc6722f82c6df 463512 dxvk_2.7.1.orig-mingw-directx-headers.tar.gz
 5ab02764ba2c51bc9fc84965907245d8f7a38899 1245578 dxvk_2.7.1.orig.tar.gz
 b80a3f8e09c699e2e06dcf1723d03028f8455397 1698856 dxvk_2.7.1-2+steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 edee13c6f8e7f47eb4b85db929616024fdd6de70cb8620bc0c016386cf4a63b0 94357 dxvk_2.7.1.orig-libdisplay-info.tar.gz
 8ba368dfb212e5e268d069468e182bf19884d214d05d72c44b35795854b4ec0f 463512 dxvk_2.7.1.orig-mingw-directx-headers.tar.gz
 4966be884da4a1ded7e38ee018caef5626bd06bbd0853715084b1a1644aaaf02 1245578 dxvk_2.7.1.orig.tar.gz
 fb67dc590447edc18d5a996997c7c416a3ecccb77edf9c2fbb4f10818106b88c 1698856 dxvk_2.7.1-2+steamrt3.1+umu4.1.debian.tar.xz
Files:
 7dd97cf2d3a1894115d131149db5062a 94357 dxvk_2.7.1.orig-libdisplay-info.tar.gz
 41a834c7217ea1772ddd2907906754fe 463512 dxvk_2.7.1.orig-mingw-directx-headers.tar.gz
 2c63467c4b16b5401bd7d649c6ae5d54 1245578 dxvk_2.7.1.orig.tar.gz
 89934e91c216f88bc22de0fc1cb89623 1698856 dxvk_2.7.1-2+steamrt3.1+umu4.1.debian.tar.xz
