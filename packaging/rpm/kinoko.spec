# SPDX-License-Identifier: GPL-3.0-or-later
# Used by packaging/rpm/build-rpm.sh, which passes in app_version.
# Never put the TMDB key in this file: it comes from tmdb-api-key.txt.

# No debug packages: their sources would include the generated tmdbkey.h.
%global debug_package %{nil}
# There is no changelog here, releases are described in the metainfo file.
%global source_date_epoch_from_changelog 0

Name:           kinoko
Version:        %{app_version}
Release:        1%{?dist}
Summary:        Rename and organize your movies, shows and anime
License:        GPL-3.0-or-later
URL:            https://github.com/mooncellar/kinoko
Source0:        kinoko-%{version}.tar

BuildRequires:  cmake
BuildRequires:  extra-cmake-modules
BuildRequires:  gcc-c++
BuildRequires:  desktop-file-utils
BuildRequires:  libappstream-glib
BuildRequires:  cmake(Qt6Concurrent)
BuildRequires:  cmake(Qt6Core)
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(Qt6Test)
BuildRequires:  cmake(Qt6Widgets)
BuildRequires:  cmake(KF6Kirigami)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6IconThemes)

# Linked libraries are found automatically. These are loaded at runtime
# (QML modules, style, icons), so they have to be listed here.
Requires:       hicolor-icon-theme
Requires:       kf6-kirigami%{?_isa}
Requires:       kf6-kcoreaddons%{?_isa}
Requires:       kf6-qqc2-desktop-style%{?_isa}
Requires:       qt6-qtdeclarative%{?_isa}
Requires:       qt6-qtsvg%{?_isa}
Recommends:     breeze-icon-theme
Recommends:     qt6-qtwayland%{?_isa}

%description
Kinoko gives your movies, TV shows and anime clean, consistent file names
that media servers like Plex, Jellyfin and Kodi recognize. It shows a preview
of every new name before anything changes, and every rename can be undone.

This product uses the TMDB API but is not endorsed or certified by TMDB.

%prep
%autosetup -c

%build
%cmake -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
%cmake_build

%install
%cmake_install

%check
desktop-file-validate %{buildroot}%{_datadir}/applications/io.github.mooncellar.kinoko.desktop
appstream-util validate-relax --nonet %{buildroot}%{_metainfodir}/io.github.mooncellar.kinoko.metainfo.xml
export QT_QPA_PLATFORM=offscreen
%ctest

%files
%license %{_datadir}/licenses/io.github.mooncellar.kinoko/
%doc README.md
%{_bindir}/kinoko
%{_datadir}/applications/io.github.mooncellar.kinoko.desktop
%{_metainfodir}/io.github.mooncellar.kinoko.metainfo.xml
%{_datadir}/icons/hicolor/scalable/apps/io.github.mooncellar.kinoko.svg
