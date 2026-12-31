#!/bin/bash

# Create the (unsigned) Debian source package of an LVGL version, ready to be signed and uploaded to a PPA.
#
# Usage: build_source_package.sh <git ref> <version> <series> <revision> <output dir> [packaging ref]
# Eg.:   build_source_package.sh v9.6.1 9.6.1 noble 1 /tmp/ppa
#
# `packaging ref` is where env_support/debian is taken from, <git ref> by default.
#
# Requires: devscripts debhelper

set -euo pipefail

if [ $# -lt 5 ] || [ $# -gt 6 ]; then
    sed -n '3,10s/^# \?//p' "$0"
    exit 1
fi

REF=$1
VERSION=$2
SERIES=$3
REVISION=$4
PACKAGING_REF=${6:-$REF}
mkdir -p "$5"
OUT=$(cd "$5" && pwd)

REPO=$(git -C "$(dirname "${BASH_SOURCE[0]}")" rev-parse --show-toplevel)
NAME=lvgl-$VERSION
SRC=$OUT/$NAME

if [ -e "$SRC" ]; then
    echo "$SRC already exists" >&2
    exit 1
fi

# Leave out what the packages don't need so that the upload stays small
git -C "$REPO" archive --prefix="$NAME/" "$REF" | tar -x -C "$OUT"
rm -rf "$SRC"/{.devcontainer,.github,demos,docs,examples,tests,zephyr}

# Launchpad rejects a second upload of the same version if its tarball differs,
# so make the tarball depend only on the content of the git ref
tar --sort=name --owner=0 --group=0 --numeric-owner --mode=go=rX,u+rw \
    --mtime="@$(git -C "$REPO" log -1 --format=%ct "$REF")" \
    -C "$OUT" -c "$NAME" | gzip -n > "$OUT/lvgl_$VERSION.orig.tar.gz"

git -C "$REPO" archive "$PACKAGING_REF:env_support" debian | tar -x -C "$SRC"
cd "$SRC"

MAINTAINER=$(sed -n 's/^Maintainer: //p' debian/control)
export DEBFULLNAME=${MAINTAINER% <*}
DEBEMAIL=$(sed 's/.*<\(.*\)>/\1/' <<< "$MAINTAINER")
export DEBEMAIL

if [ "$REVISION" -eq 1 ]; then
    MESSAGE="Upgrade LVGL to v$VERSION"
    TARBALL=-sa
else
    MESSAGE="Update the packaging of LVGL v$VERSION"
    TARBALL=-sd # the tarball was uploaded with the first revision
fi

dch --newversion "$VERSION-${REVISION}ppa1~${SERIES}1" --distribution "$SERIES" --force-distribution "$MESSAGE"

# -d: the build dependencies are only needed to build the binary packages
dpkg-buildpackage -S "$TARBALL" -d -us -uc
