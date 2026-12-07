Format: 3.0 (quilt)
Source: libsndfile
Binary: libsndfile1-dev, libsndfile1, sndfile-programs
Architecture: any
Version: 1.2.2-2+steamrt4.1+deb13u1+umu4.1
Maintainer: Debian Multimedia Maintainers <debian-multimedia@lists.debian.org>
Uploaders:  IOhannes m zmölnig (Debian/GNU) <umlaeute@debian.org>, Fabian Greffrath <fabian@debian.org>,
Homepage: https://libsndfile.github.io/libsndfile/
Standards-Version: 4.7.0
Vcs-Browser: https://salsa.debian.org/multimedia-team/libsndfile
Vcs-Git: https://salsa.debian.org/multimedia-team/libsndfile.git
Testsuite: autopkgtest
Testsuite-Triggers: build-essential, pkg-config, python3
Build-Depends: autogen, debhelper-compat (= 13), libasound2-dev [linux-any], libflac-dev, libogg-dev, libopus-dev, libspeex-dev, libsqlite3-dev <!nocheck>, libvorbis-dev, pkgconf, python3:any
Package-List:
 libsndfile1 deb libs optional arch=any
 libsndfile1-dev deb libdevel optional arch=any
 sndfile-programs deb utils optional arch=any
Checksums-Sha1:
 28acc1c19b06c18f38f906d7efef404b2078a19a 684875 libsndfile_1.2.2.orig.tar.gz
 a29f41c692935d54e098f09162b108131904809d 30096 libsndfile_1.2.2-2+steamrt4.1+deb13u1+umu4.1.debian.tar.xz
Checksums-Sha256:
 ffe12ef8add3eaca876f04087734e6e8e029350082f3251f565fa9da55b52121 684875 libsndfile_1.2.2.orig.tar.gz
 cd4db65bdceda0cd7f5dbeb80b6d0c315b12897c7eb3b1c45e5b738c0ca05b1e 30096 libsndfile_1.2.2-2+steamrt4.1+deb13u1+umu4.1.debian.tar.xz
Files:
 9fe64f68622e54badb5d4bf658fc940a 684875 libsndfile_1.2.2.orig.tar.gz
 af1f713a38d80755245a53a3e542c74e 30096 libsndfile_1.2.2-2+steamrt4.1+deb13u1+umu4.1.debian.tar.xz
