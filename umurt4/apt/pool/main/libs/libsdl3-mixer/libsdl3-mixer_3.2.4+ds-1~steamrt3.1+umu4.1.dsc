Format: 3.0 (quilt)
Source: libsdl3-mixer
Binary: libsdl3-mixer0, libsdl3-mixer-dev, libsdl3-mixer-doc, libsdl3-mixer-tests
Architecture: any all
Version: 3.2.4+ds-1~steamrt3.1+umu4.1
Maintainer: Debian SDL packages maintainers <pkg-sdl-maintainers@lists.alioth.debian.org>
Uploaders:  Manuel A. Fernandez Montecelo <mafm@debian.org>, Simon McVittie <smcv@debian.org>,
Homepage: https://github.com/libsdl-org/SDL_mixer
Description: Mixer library for Simple DirectMedia Layer 3
 SDL_mixer is a sample multi-channel audio mixer library.  It supports any
 number of simultaneously playing channels of 16 bit stereo audio, plus a single
 channel of music, in various formats including FLAC, Ogg Vorbis, Opus, MP3 and
 WAV.
Standards-Version: 4.7.4
Vcs-Browser: https://salsa.debian.org/sdl-team/libsdl3-mixer
Vcs-Git: https://salsa.debian.org/sdl-team/libsdl3-mixer.git
Testsuite: autopkgtest
Testsuite-Triggers: alsa-utils, build-essential, cmake, ninja-build, pkg-config, xauth, xvfb
Build-Depends: debhelper-compat (= 13), cmake, libflac-dev, libmpg123-dev, libogg-dev, libopusfile-dev, libsdl3-dev (>= 3.4.0), libvorbis-dev, pkg-config
Package-List:
 libsdl3-mixer-dev deb libdevel optional arch=any
 libsdl3-mixer-doc deb doc optional arch=all profile=!nodoc
 libsdl3-mixer-tests deb misc optional arch=any profile=!noinsttest
 libsdl3-mixer0 deb libs optional arch=any
Checksums-Sha1:
 0196ab757b4996de0342deb8846bb90f40c3efd3 1367756 libsdl3-mixer_3.2.4+ds.orig.tar.xz
 a1f531b7e32fd8e88ee85b19081a123aa46c5558 22748 libsdl3-mixer_3.2.4+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 5d73172348cc2ff83d24a217a9910af4771ca264b9028737388b47f617b68704 1367756 libsdl3-mixer_3.2.4+ds.orig.tar.xz
 dd08a354d139198c0f6b1898a9e4d4e2059f4ab974c6526cd73ebfd755de483d 22748 libsdl3-mixer_3.2.4+ds-1~steamrt3.1+umu4.1.debian.tar.xz
Files:
 1faeec79e90be8eb4a88073ba765c336 1367756 libsdl3-mixer_3.2.4+ds.orig.tar.xz
 1212009046f7fc5c66fd86b116bea948 22748 libsdl3-mixer_3.2.4+ds-1~steamrt3.1+umu4.1.debian.tar.xz
