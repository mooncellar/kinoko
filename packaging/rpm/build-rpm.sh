#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds an .rpm inside a clean Fedora container (needs podman).
# Usage: packaging/rpm/build-rpm.sh [fedora version, default 45]
# The TMDB key is taken from tmdb-api-key.txt in the project root, if present.
set -euo pipefail

release=${1:-45}
cd "$(dirname "$0")/../.."
mkdir -p dist
version=$(sed -n 's/^project(kinoko VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)

# Only the source files, plus the key file, go into the container.
files=$(git ls-files 2>/dev/null || find CMakeLists.txt README.md LICENSES \
    autotests icons src packaging/rpm io.github.mooncellar.kinoko.* -type f)
[ -f tmdb-api-key.txt ] && files+=$'\ntmdb-api-key.txt'

# Only the finished package is copied out. A source RPM would contain the key file.
# /tmp is a separate (in-memory) drive because fileopstest checks moving files
# between two drives.
echo "$files" | tar -cf - -T - | podman run --rm -i --tmpfs /tmp \
    -v "$PWD/dist:/out:Z" -e VERSION="$version" \
    "registry.fedoraproject.org/fedora:$release" bash -euc '
    top=/root/rpmbuild
    mkdir -p $top/SOURCES /spec
    cat > $top/SOURCES/kinoko-$VERSION.tar
    tar -xf $top/SOURCES/kinoko-$VERSION.tar -C /spec packaging/rpm/kinoko.spec
    spec=/spec/packaging/rpm/kinoko.spec
    fast="--setopt=install_weak_deps=False --setopt=max_parallel_downloads=10"
    dnf install -y -q $fast rpm-build "dnf-command(builddep)" >/dev/null
    dnf builddep -y -q $fast -D "app_version $VERSION" $spec >/dev/null
    rpmbuild -bb -D "_topdir $top" -D "app_version $VERSION" $spec
    cp $top/RPMS/*/kinoko-$VERSION-*.rpm /out/
'
ls -l dist/*.rpm
