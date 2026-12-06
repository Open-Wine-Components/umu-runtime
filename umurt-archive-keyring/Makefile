# Copyright 2025 Collabora Ltd.
# Copyright 2026 Open-Wine-Components contributors
# SPDX-License-Identifier: MIT
#
# Based on umurt-archive-keyring's Makefile.

ALL = \
	umurt-archive-keyring.gpg \
	$(NULL)

GPG = gpg --batch
export GNUPGHOME = $(CURDIR)/tmp/gpghome
export XDG_RUNTIME_DIR = $(CURDIR)/tmp/xrd

all: $(ALL)

CERTIFICATES =
TRUSTED_FINGERPRINTS =

# 2026 rsa4096 umu-runtime archive signing key (2026), expires 2031-12-05
CERTIFICATES += 8d5a1b47-umu-runtime-2026.gpg
TRUSTED_FINGERPRINTS += 8156F0201F02C14E12C6C45AAC338D6E8D5A1B47

umurt-archive-keyring.gpg: $(CERTIFICATES)
	rm -f $@
	rm -fr tmp
	install -d -m700 tmp tmp/gpghome tmp/xrd
	$(GPG) --import $(CERTIFICATES)
	$(GPG) --export --export-options export-minimal $(TRUSTED_FINGERPRINTS) > $@.tmp
	mv $@.tmp $@

install: all
	install -d -m755 $(DESTDIR)/usr/share/keyrings
	install -m644 -t $(DESTDIR)/usr/share/keyrings $(ALL)

clean:
	rm -fr tmp $(ALL)
