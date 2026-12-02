# SPDX-License-Identifier: GPL-3.0-or-later

add_executable(kinoko)

# TMDB key: put it in tmdb-api-key.txt in the project root (gitignored), or
# pass -DKINOKO_TMDB_API_KEY=... It only ends up in the build directory.
set(KINOKO_TMDB_API_KEY "" CACHE STRING "TMDB API key or read access token built into Kinoko")
set(KINOKO_TMDB_KEY_FILE ${CMAKE_SOURCE_DIR}/tmdb-api-key.txt)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${KINOKO_TMDB_KEY_FILE})

set(KINOKO_TMDB_KEY_VALUE "${KINOKO_TMDB_API_KEY}")
if(KINOKO_TMDB_KEY_VALUE STREQUAL "" AND EXISTS ${KINOKO_TMDB_KEY_FILE})
    file(READ ${KINOKO_TMDB_KEY_FILE} KINOKO_TMDB_KEY_VALUE)
    string(STRIP "${KINOKO_TMDB_KEY_VALUE}" KINOKO_TMDB_KEY_VALUE)
endif()
if(KINOKO_TMDB_KEY_VALUE STREQUAL "")
    message(STATUS "No TMDB key found: users will have to enter one in Settings.")
else()
    message(STATUS "TMDB key found and will be built in.")
endif()
configure_file(tmdbkey.h.in ${CMAKE_CURRENT_BINARY_DIR}/tmdbkey.h @ONLY)
target_include_directories(kinoko PRIVATE ${CMAKE_CURRENT_BINARY_DIR})

ecm_add_qml_module(kinoko
    URI io.github.mooncellar.kinoko
    GENERATE_PLUGIN_SOURCE
)

target_sources(kinoko PRIVATE
    main.cpp
    anilistclient.cpp
    anilistclient.h
    filelistmodel.cpp
    filelistmodel.h
    fileops.cpp
    fileops.h
    filenameparser.cpp
    filenameparser.h
    matcher.cpp
    matcher.h
    nameformatter.cpp
    nameformatter.h
    renamer.cpp
    renamer.h
    settings.cpp
    subtitles.cpp
    subtitles.h
    settings.h
    tmdbclient.cpp
    tmdbclient.h
    tmdbsearch.cpp
    tmdbsearch.h
    titles.cpp
    titles.h
)

# Bundled so the window has its icon even when Kinoko isn't installed.
qt_add_resources(kinoko "icons"
    PREFIX "/"
    BASE ${CMAKE_SOURCE_DIR}
    FILES ${CMAKE_SOURCE_DIR}/icons/io.github.mooncellar.kinoko.svg
          ${CMAKE_SOURCE_DIR}/icons/tmdb-logo.svg
)

ecm_target_qml_sources(kinoko SOURCES
    qml/Main.qml
    qml/FileDelegate.qml
    qml/SettingsPage.qml
    qml/MatchPickerDialog.qml
)

target_link_libraries(kinoko PRIVATE
    Qt6::Concurrent
    Qt6::Core
    Qt6::Gui
    Qt6::Network
    Qt6::Qml
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Widgets
    KF6::I18n
    KF6::I18nQml
    KF6::CoreAddons
    KF6::IconThemes
)

install(TARGETS kinoko ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})
