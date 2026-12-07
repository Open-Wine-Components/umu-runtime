Format: 3.0 (quilt)
Source: bash
Binary: bash, bash-static, bash-builtins, bash-doc
Architecture: any all
Version: 5.2.37-2+steamrt4.1+umu4.1
Maintainer: Matthias Klose <doko@debian.org>
Homepage: http://tiswww.case.edu/php/chet/bash/bashtop.html
Standards-Version: 4.7.2
Build-Depends: autoconf, autotools-dev, bison, libncurses5-dev, texinfo, texi2html, debhelper (>= 11), gettext, sharutils, locales <!nocheck>, time <!nocheck>, xz-utils
Build-Depends-Indep: texlive-latex-base, ghostscript, texlive-fonts-recommended, man2html-base
Build-Conflicts: r-base-core
Package-List:
 bash deb shells required arch=any essential=yes
 bash-builtins deb utils optional arch=any
 bash-doc deb doc optional arch=all
 bash-static deb shells optional arch=any
Checksums-Sha1:
 cf4da6fb3798f10b9510ab13fc69a5a9bf75e86e 5600932 bash_5.2.37.orig.tar.xz
 e44473fd9b467a71bc07de86ff27d11cdfc423a0 89400 bash_5.2.37-2+steamrt4.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 370704c9c859f4060b7df19055e43bb9b5fa09d887699cf6ba87885c5485d36a 5600932 bash_5.2.37.orig.tar.xz
 333e132287ee9a0dd123edb16d61f38b062679587aa44bfe20723fd86af3d4f0 89400 bash_5.2.37-2+steamrt4.1+umu4.1.debian.tar.xz
Files:
 6075acd95528d14013fcde1ae279efdf 5600932 bash_5.2.37.orig.tar.xz
 de7b3516832365337d561998767159fa 89400 bash_5.2.37-2+steamrt4.1+umu4.1.debian.tar.xz
