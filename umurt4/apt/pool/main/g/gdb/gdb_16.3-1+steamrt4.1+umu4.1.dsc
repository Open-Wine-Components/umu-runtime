Format: 3.0 (quilt)
Source: gdb
Binary: gdb, gdb-multiarch, gdb-minimal, gdbserver, gdb-source
Architecture: any all
Version: 16.3-1+steamrt4.1+umu4.1
Maintainer: Héctor Orón Martínez <zumbi@debian.org>
Uploaders: Sergio Durigan Junior <sergiodj@debian.org>
Homepage: https://www.gnu.org/s/gdb/
Standards-Version: 4.7.2
Vcs-Browser: https://salsa.debian.org/gdb-team/gdb
Vcs-Git: https://salsa.debian.org/gdb-team/gdb.git
Build-Depends: debhelper (>= 10), xz-utils, autoconf, libtool, gettext, bison, dejagnu, flex, procps, gobjc, mig [hurd-any], texinfo (>= 4.7-2.2), texlive-base <!nodoc>, libexpat1-dev, libncurses-dev, libreadline-dev, zlib1g-dev, liblzma-dev, libzstd-dev, libbabeltrace-dev, libipt-dev [amd64 i386 x32], libsource-highlight-dev, libxxhash-dev, libmpfr-dev, pkgconf, python3-dev, libunwind-dev [ia64], libdebuginfod-dev [linux-any], faketime
Package-List:
 gdb deb devel optional arch=any
 gdb-minimal deb oldlibs optional arch=all
 gdb-multiarch deb devel optional arch=any
 gdb-source deb devel optional arch=all
 gdbserver deb devel optional arch=amd64,armel,armhf,arm64,i386,ia64,m68k,mips,mipsel,mips64el,powerpc,powerpcspe,ppc64,ppc64el,riscv64,s390,s390x,x32
Checksums-Sha1:
 ecf52df6b38ab08776ebe4405f561a8cacfbba31 25695968 gdb_16.3.orig.tar.xz
 c001359bcc80277c951f622707055eda803069ef 54372 gdb_16.3-1+steamrt4.1+umu4.1.debian.tar.xz
Checksums-Sha256:
 99c11713693d81d5463733c29333f2c06c358b730c911b2438a849b26ca4b6b6 25695968 gdb_16.3.orig.tar.xz
 9f9ffe04b7d2fa9f53cc224713a3efae5cd64d0ac2dd7b41408b6e85971d474e 54372 gdb_16.3-1+steamrt4.1+umu4.1.debian.tar.xz
Files:
 c4b1a6737147e5cdb52ddb9bdc1788fa 25695968 gdb_16.3.orig.tar.xz
 7152295c33e804dc8fbf3b5f5fc8c418 54372 gdb_16.3-1+steamrt4.1+umu4.1.debian.tar.xz
