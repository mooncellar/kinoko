#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds Kinoko-<version>-x86_64.AppImage inside a Debian 13 container (needs podman).
# Building on an older base keeps the AppImage running on older distros: it
# works where glibc is 2.41 or newer (Debian 13, Ubuntu 25.04+, Fedora 42+).
# The TMDB key is taken from tmdb-api-key.txt in the project root, if present.
# Downloads linuxdeploy and linuxdeploy-plugin-qt (MIT) from their GitHub
# releases, inside the container only.
set -euo pipefail

cd "$(dirname "$0")/../.."
mkdir -p dist

files=$(git ls-files)
[ -f tmdb-api-key.txt ] && files+=$'\ntmdb-api-key.txt'
version=$(sed -n 's/^project(kinoko VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)

echo "$files" | tar -cf - -T - | podman run --rm -i \
    -v "$PWD/dist:/out:Z" -e LINUXDEPLOY_OUTPUT_VERSION="$version" docker.io/library/debian:trixie bash -euc '
    export DEBIAN_FRONTEND=noninteractive
    apt-get update -qq
    apt-get install -y -qq --no-install-recommends \
        build-essential cmake librsvg2-bin extra-cmake-modules file wget ca-certificates patchelf \
        qt6-base-dev qt6-declarative-dev qt6-declarative-dev-tools qt6-wayland qt6-svg-plugins libkf6iconthemes-bin \
        libkirigami-dev libkf6i18n-dev libkf6coreaddons-dev libkf6iconthemes-dev \
        qml6-module-org-kde-kirigami qml6-module-org-kde-coreaddons qml6-module-org-kde-desktop \
        qml6-module-qtquick-controls qml6-module-qtquick-dialogs qml6-module-qtquick-layouts \
        qml6-module-qtquick-templates qml6-module-qtquick-window qml6-module-qtqml-workerscript \
        qml6-module-qt-labs-folderlistmodel qml6-module-qtcore >/dev/null

    mkdir /src && tar -xf - -C /src
    cmake -S /src -B /build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr -DBUILD_TESTING=OFF
    cmake --build /build -j"$(nproc)"
    DESTDIR=/AppDir cmake --install /build

    cd /tmp
    base=https://github.com/linuxdeploy
    wget -q $base/linuxdeploy/releases/download/continuous/linuxdeploy-x86_64.AppImage
    wget -q $base/linuxdeploy-plugin-qt/releases/download/continuous/linuxdeploy-plugin-qt-x86_64.AppImage
    chmod +x linuxdeploy*.AppImage
    export APPIMAGE_EXTRACT_AND_RUN=1

    # The Breeze style is never imported by our QML, so point the scanner at it.
    mkdir /extra-qml
    printf "import QtQuick\nimport org.kde.desktop\nimport org.kde.desktop.private\nimport org.kde.qqc2desktopstyle.private\nItem {}\n" > /extra-qml/Style.qml
    export QML_SOURCES_PATHS="/src/src/qml:/extra-qml"
    export QMAKE=/usr/lib/qt6/bin/qmake
    export EXTRA_PLATFORM_PLUGINS="libqwayland-egl.so;libqwayland-generic.so"
    export EXTRA_QT_MODULES="waylandclient;svg"

    # Breeze icons are SVGs inside libKF6BreezeIcons; these plugins draw them.
    q=/usr/lib/x86_64-linux-gnu/qt6/plugins
    mkdir -p /AppDir/usr/plugins/iconengines /AppDir/usr/plugins/imageformats /AppDir/usr/plugins/kiconthemes6
    cp $q/iconengines/libqsvgicon.so /AppDir/usr/plugins/iconengines/
    cp $q/imageformats/libqsvg.so /AppDir/usr/plugins/imageformats/

    # Without this, Qt cannot draw with the GPU on Wayland and aborts at start.
    mkdir -p /AppDir/usr/plugins/wayland-graphics-integration-client
    cp $q/wayland-graphics-integration-client/libqt-plugin-wayland-egl.so \
       /AppDir/usr/plugins/wayland-graphics-integration-client/
    cp -r $q/kiconthemes6/iconengines /AppDir/usr/plugins/kiconthemes6/

    # Kirigami looks up its desktop style plugin here.
    mkdir -p /AppDir/usr/plugins/kf6/kirigami/platform
    cp /usr/lib/x86_64-linux-gnu/qt6/plugins/kf6/kirigami/platform/org.kde.desktop.so \
       /AppDir/usr/plugins/kf6/kirigami/platform/

    # AppImage wants a PNG for its own thumbnail (.DirIcon).
    png=/AppDir/usr/share/icons/hicolor/256x256/apps/io.github.mooncellar.kinoko.png
    mkdir -p "$(dirname $png)"
    rsvg-convert -w 256 -h 256 /src/icons/io.github.mooncellar.kinoko.svg -o $png
    cp $png /AppDir/io.github.mooncellar.kinoko.png
    cp $png /AppDir/.DirIcon

    export LDAI_OUTPUT="/out/Kinoko-$LINUXDEPLOY_OUTPUT_VERSION-x86_64.AppImage"
    ./linuxdeploy-x86_64.AppImage --appdir /AppDir \
        --desktop-file /AppDir/usr/share/applications/io.github.mooncellar.kinoko.desktop \
        --icon-file /AppDir/usr/share/icons/hicolor/256x256/apps/io.github.mooncellar.kinoko.png \
        --deploy-deps-only /AppDir/usr/plugins/kf6 \
        --deploy-deps-only /AppDir/usr/plugins/kiconthemes6 \
        --deploy-deps-only /AppDir/usr/plugins/iconengines \
        --deploy-deps-only /AppDir/usr/plugins/imageformats \
        --deploy-deps-only /AppDir/usr/plugins/wayland-graphics-integration-client \
        --plugin qt --output appimage
'
ls -l dist/*.AppImage
