#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds a .deb inside a clean Debian or Ubuntu container (needs podman).
# Usage: packaging/deb/build-deb.sh debian:trixie   or   ubuntu:26.04
# The TMDB key is taken from tmdb-api-key.txt in the project root, if present.
set -euo pipefail

image=${1:?"usage: $0 debian:trixie|ubuntu:26.04"}
cd "$(dirname "$0")/../.."
mkdir -p dist

# Only the files git knows about, plus the key file, go into the container.
files=$(git ls-files)
[ -f tmdb-api-key.txt ] && files+=$'\ntmdb-api-key.txt'

tag=${image//:/-}
echo "$files" | tar -cf - -T - | podman run --rm -i \
    -v "$PWD/dist:/out:Z" -e TAG="$tag" "docker.io/library/$image" bash -euc '
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends \
        build-essential cmake extra-cmake-modules dpkg-dev file \
        qt6-base-dev qt6-declarative-dev \
        libkirigami-dev libkf6i18n-dev libkf6coreaddons-dev libkf6iconthemes-dev \
        qml6-module-org-kde-kirigami >/dev/null
    mkdir /src && tar -xf - -C /src
    cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
    cmake --build /build -j"$(nproc)"
    cd /build && cpack
    for f in /build/*.deb; do
        cp "$f" "/out/$(basename "${f%.deb}")-$TAG.deb"
    done
'
ls -l dist/*.deb
