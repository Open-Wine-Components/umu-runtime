Format: 3.0 (quilt)
Source: libsdl3-image
Binary: libsdl3-image0, libsdl3-image-dev, libsdl3-image-doc, libsdl3-image-tests
Architecture: any all
Version: 3.4.8+ds-1~steamrt3.1+umu4.1
Maintainer: Debian SDL packages maintainers <pkg-sdl-maintainers@lists.alioth.debian.org>
Uploaders:  Felix Geyer <fgeyer@debian.org>, Manuel A. Fernandez Montecelo <mafm@debian.org>, Simon McVittie <smcv@debian.org>,
Homepage: https://github.com/libsdl-org/SDL_image
Description: Image loading library for Simple DirectMedia Layer 3
 This is a simple library to load images of various formats as SDL
 surfaces.  It supports the following formats: BMP, GIF, JPEG, LBM, PCX,
 PNG, PNM, TGA, TIFF, WEBP, XPM, XV.
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/sdl-team/libsdl3-image
Vcs-Git: https://salsa.debian.org/sdl-team/libsdl3-image.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, cmake, debconf, file, gnome-desktop-testing, ninja-build, pkg-config, xauth, xvfb
Build-Depends: debhelper-compat (= 13), cmake (>= 3.16), libjpeg-dev, libpng-dev, libsdl3-dev (>= 3.2.6), libtiff-dev, libwebp-dev, ninja-build, pkg-config, zlib1g-dev
Package-List:
 libsdl3-image-dev deb libdevel optional arch=any
 libsdl3-image-doc deb doc optional arch=all profile=!nodoc
 libsdl3-image-tests deb misc optional arch=any profile=!noinsttest
 libsdl3-image0 deb libs optional arch=any
Checksums-Sha1:
 e7cd321cced3824d9c666332730df739bdfcf64b 307640 libsdl3-image_3.4.8+ds.orig.tar.xz
 ebdaf2dd1ec438269ffb3608b6ab0f234bd43ea0 17064 libsdl3-image_3.4.8+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 65dfac94b073aa3f66cb716c8de4c64a8fa046ec106769d2d1bd525bdd4e709e 307640 libsdl3-image_3.4.8+ds.orig.tar.xz
 a44943ea49b44251d71c677585b6e8d1b55fc38d33c13b60c30d22c5c83bec3f 17064 libsdl3-image_3.4.8+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Files:
 50bebae00ad15c4b5b38b2db7672ddf4 307640 libsdl3-image_3.4.8+ds.orig.tar.xz
 29d91443994572e44c0b186de098fc0c 17064 libsdl3-image_3.4.8+ds-1~steamrt3.1+umu4.1.debian.tar.xz
