#!/bin/sh
# SPDX-FileCopyrightText: 2026 KDE-ISCSI Authors
# SPDX-License-Identifier: CC0-1.0
# AI-generated prototype (written with Claude by Anthropic). Not for production use; an example only.
#
# Build the test RPM from the files in this folder (committed or not).
# Run it inside the Fedora build box:  distrobox enter kiscsi-dev -- packaging/fedora/build-rpm.sh
# The package ends up in build-rpm/RPMS/x86_64/. Nothing outside this folder is changed.
set -eu

cd "$(dirname "$0")/../.."
version=$(sed -n 's/^Version: *//p' packaging/fedora/kde-iscsi.spec)
top="$PWD/build-rpm"
rm -rf "$top"
mkdir -p "$top/SOURCES"

# Source tarball: everything except build output and git data.
tar --exclude='./build*' --exclude='./.git' --exclude='./.cache' \
    --transform "s|^\./|kde-iscsi-$version/|" \
    -czf "$top/SOURCES/kde-iscsi-$version.tar.gz" .

rpmbuild --define "_topdir $top" -ba packaging/fedora/kde-iscsi.spec
echo
echo "Built:"
find "$top/RPMS" -name '*.rpm'
