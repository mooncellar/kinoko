# SPDX-License-Identifier: GPL-3.0-or-later

cmake_minimum_required(VERSION 3.20)

project(kinoko VERSION 1.1.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(QT_MIN_VERSION "6.6.0")
set(KF_MIN_VERSION "6.8.0")

find_package(ECM ${KF_MIN_VERSION} REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})

include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMQmlModule)
include(ECMFindQmlModule)
include(FeatureSummary)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Concurrent Core Gui Network Qml Quick QuickControls2 Widgets)
find_package(KF6 ${KF_MIN_VERSION} REQUIRED COMPONENTS Kirigami I18n CoreAddons IconThemes)

ecm_find_qmlmodule(org.kde.kirigami REQUIRED)

add_subdirectory(src)

if(BUILD_TESTING)
    add_subdirectory(autotests)
endif()

install(FILES io.github.mooncellar.kinoko.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(FILES io.github.mooncellar.kinoko.metainfo.xml DESTINATION ${KDE_INSTALL_METAINFODIR})
install(FILES icons/io.github.mooncellar.kinoko.svg DESTINATION ${KDE_INSTALL_FULL_ICONDIR}/hicolor/scalable/apps)
# Flathub wants the license in share/licenses/<app id>.
install(FILES LICENSES/GPL-3.0-or-later.txt DESTINATION ${KDE_INSTALL_DATAROOTDIR}/licenses/io.github.mooncellar.kinoko)

# .deb packages (packaging/deb/build-deb.sh). Library dependencies are found
# by dpkg-shlibdeps; QML modules are loaded at runtime, so list them here.
set(CPACK_GENERATOR "DEB")
set(CPACK_PACKAGE_NAME "kinoko")
set(CPACK_PACKAGE_VENDOR "mooncellar")
set(CPACK_PACKAGE_CONTACT "mooncellar <255712053+mooncellar@users.noreply.github.com>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Rename and organize your movies, shows and anime")
set(CPACK_PACKAGE_HOMEPAGE_URL "https://github.com/mooncellar/kinoko")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION "video")
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "qml6-module-org-kde-kirigami, qml6-module-org-kde-coreaddons, qml6-module-qtquick-controls, qml6-module-qtquick-dialogs, qml6-module-qtquick-layouts, qml6-module-qtquick-templates, qml6-module-qtquick-window, qml6-module-qtqml-workerscript, qml6-module-qt-labs-folderlistmodel, qml6-module-qtcore, qml6-module-org-kde-desktop, qt6-qpa-plugins, qt6-svg-plugins")
set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "kf6-breeze-icon-theme")
include(CPack)

feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
