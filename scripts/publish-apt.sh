#!/bin/bash
# SPDX-License-Identifier: MIT
#
# Update and sign the apt repository tree. Runs as root in a Debian trixie
# container:
#   publish-apt.sh SITE_DIR INCOMING_DIR...
# SITE_DIR is the root of what GitHub Pages serves; the repository lives in
# SITE_DIR/umurt4/apt. The signing key is read from $UMURT_APT_SIGNING_KEY
# (ASCII-armored secret key); without it the Release file is left unsigned.
set -euo pipefail

site=${1:?usage: publish-apt.sh SITE_DIR INCOMING_DIR...}
shift
here=$(cd "$(dirname "$0")/.." && pwd)
repo=$site/umurt4/apt
export DEBIAN_FRONTEND=noninteractive

apt-get update -qq
apt-get install -y -qq --no-install-recommends dpkg-dev apt-utils python3 gnupg gpgv >/dev/null

python3 -I "$here/scripts/publish-apt.py" "$repo" "$@"

install -m644 "$here/keys/umurt-archive-keyring.gpg" "$here/keys/umurt-archive-keyring.asc" "$repo/"
touch "$site/.nojekyll"
cat > "$site/index.html" <<'HTML'
<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><title>umu-runtime</title></head>
<body>
<h1>umu-runtime</h1>
<p>Apt repository for umu-runtime 4 (codename umurt4), based on Debian 13.</p>
<pre>deb [signed-by=/usr/share/keyrings/umurt-archive-keyring.gpg] https://open-wine-components.github.io/umu-runtime/umurt4/apt umurt4 main</pre>
<p>Signing key: <a href="umurt4/apt/umurt-archive-keyring.asc">umurt-archive-keyring.asc</a>.
Source: <a href="https://github.com/Open-Wine-Components/umu-runtime">Open-Wine-Components/umu-runtime</a>.</p>
</body></html>
HTML

release=$repo/dists/umurt4/Release
if [ -n "${UMURT_APT_SIGNING_KEY:-}" ]; then
    export GNUPGHOME=$(mktemp -d)
    trap 'rm -rf "$GNUPGHOME"' EXIT
    printf '%s\n' "$UMURT_APT_SIGNING_KEY" | gpg --batch --quiet --import
    fpr=$(gpg --batch --with-colons --list-secret-keys | awk -F: '/^fpr/{print $10; exit}')
    want=$(gpg --batch --with-colons --show-keys "$here/keys/umurt-archive-keyring.asc" | awk -F: '/^fpr/{print $10; exit}')
    if [ "$fpr" != "$want" ]; then
        echo "signing key $fpr does not match keys/umurt-archive-keyring.asc ($want)" >&2
        exit 1
    fi
    gpg --batch --yes --local-user "$fpr" --clearsign -o "${release%Release}InRelease" "$release"
    gpg --batch --yes --local-user "$fpr" --armor --detach-sign -o "$release.gpg" "$release"
    gpgv --keyring "$here/keys/umurt-archive-keyring.gpg" "${release%Release}InRelease"
else
    echo "UMURT_APT_SIGNING_KEY not set: Release left unsigned" >&2
fi
