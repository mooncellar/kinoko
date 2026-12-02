# SPDX-License-Identifier: GPL-3.0-or-later

include(ECMAddTests)

find_package(Qt6 ${QT_MIN_VERSION} REQUIRED COMPONENTS Test)

ecm_add_test(filenameparsertest.cpp ${CMAKE_SOURCE_DIR}/src/filenameparser.cpp
    TEST_NAME filenameparsertest
    LINK_LIBRARIES Qt6::Core Qt6::Test
)
target_include_directories(filenameparsertest PRIVATE ${CMAKE_SOURCE_DIR}/src)

ecm_add_test(nameformattertest.cpp ${CMAKE_SOURCE_DIR}/src/nameformatter.cpp
    TEST_NAME nameformattertest
    LINK_LIBRARIES Qt6::Core Qt6::Test
)
target_include_directories(nameformattertest PRIVATE ${CMAKE_SOURCE_DIR}/src)

ecm_add_test(fileopstest.cpp ${CMAKE_SOURCE_DIR}/src/fileops.cpp
    TEST_NAME fileopstest
    LINK_LIBRARIES Qt6::Core Qt6::Test KF6::I18n KF6::CoreAddons
)
target_include_directories(fileopstest PRIVATE ${CMAKE_SOURCE_DIR}/src)

ecm_add_test(subtitlestest.cpp ${CMAKE_SOURCE_DIR}/src/subtitles.cpp
    TEST_NAME subtitlestest
    LINK_LIBRARIES Qt6::Core Qt6::Test
)
target_include_directories(subtitlestest PRIVATE ${CMAKE_SOURCE_DIR}/src)

ecm_add_test(titlestest.cpp ${CMAKE_SOURCE_DIR}/src/titles.cpp
    TEST_NAME titlestest
    LINK_LIBRARIES Qt6::Core Qt6::Test
)
target_include_directories(titlestest PRIVATE ${CMAKE_SOURCE_DIR}/src)
