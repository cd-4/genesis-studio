cmake_minimum_required(VERSION 3.21)

project(Director
    VERSION 0.1.0
    DESCRIPTION "AI-forward video editor"
    HOMEPAGE_URL "https://github.com/cd-4/genesis-studio"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(DIRECTOR_WITH_KEYCHAIN "Store API keys in the OS keychain via QtKeychain" ON)
option(DIRECTOR_FETCH_KEYCHAIN "Download and build QtKeychain if it is not installed" ON)
option(DIRECTOR_BUILD_TESTS "Build the test suite" ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 Multimedia)
qt_standard_project_setup(REQUIRES 6.8)

# ---------------------------------------------------------------- QtKeychain
set(DIRECTOR_KEYCHAIN_TARGET "")
if(DIRECTOR_WITH_KEYCHAIN)
    find_package(Qt6Keychain QUIET)
    if(Qt6Keychain_FOUND)
        set(DIRECTOR_KEYCHAIN_TARGET Qt6Keychain::Qt6Keychain)
    elseif(DIRECTOR_FETCH_KEYCHAIN)
        include(FetchContent)
        set(BUILD_WITH_QT6 ON CACHE BOOL "" FORCE)
        set(BUILD_TRANSLATIONS OFF CACHE BOOL "" FORCE)
        set(BUILD_TEST_APPLICATION OFF CACHE BOOL "" FORCE)
        set(BUILD_SHARED_LIBS_SAVED ${BUILD_SHARED_LIBS})
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_TESTING_SAVED ${BUILD_TESTING})
        set(BUILD_TESTING OFF)
        FetchContent_Declare(qtkeychain
            GIT_REPOSITORY https://github.com/frankosterfeld/qtkeychain.git
            GIT_TAG 0.15.0
            GIT_SHALLOW TRUE)
        FetchContent_MakeAvailable(qtkeychain)
        set(BUILD_SHARED_LIBS ${BUILD_SHARED_LIBS_SAVED})
        set(BUILD_TESTING ${BUILD_TESTING_SAVED})
        set(DIRECTOR_KEYCHAIN_TARGET qt6keychain)
        # The headers are installed as <qt6keychain/keychain.h>; mirror that layout for the build tree.
        file(MAKE_DIRECTORY ${CMAKE_BINARY_DIR}/keychain-include/qt6keychain)
        foreach(h keychain.h qkeychain_export.h)
            if(EXISTS ${qtkeychain_SOURCE_DIR}/qtkeychain/${h})
                configure_file(${qtkeychain_SOURCE_DIR}/qtkeychain/${h} ${CMAKE_BINARY_DIR}/keychain-include/qt6keychain/${h} COPYONLY)
            elseif(EXISTS ${qtkeychain_SOURCE_DIR}/${h})
                configure_file(${qtkeychain_SOURCE_DIR}/${h} ${CMAKE_BINARY_DIR}/keychain-include/qt6keychain/${h} COPYONLY)
            endif()
        endforeach()
        set(DIRECTOR_KEYCHAIN_INCLUDE ${CMAKE_BINARY_DIR}/keychain-include ${qtkeychain_BINARY_DIR} ${qtkeychain_BINARY_DIR}/qtkeychain)
    else()
        message(WARNING "QtKeychain not found: API keys will be stored in the settings file.")
    endif()
endif()

add_subdirectory(src)

# ---------------------------------------------------------------- application
qt_add_executable(director WIN32 MACOSX_BUNDLE
    src/app/main.cpp
)

set(DIRECTOR_QML
    Main.qml
    theme/Theme.qml
    components/AppButton.qml
    components/Card.qml
    components/Field.qml
    components/DurationSlider.qml
    components/TextArea2.qml
    components/SectionHeader.qml
    components/ModelPicker.qml
    components/ImageTile.qml
    components/VideoPlayer.qml
    components/EmptyState.qml
    components/DictateButton.qml
    components/WarningList.qml
    components/PromptPreview.qml
    components/Toast.qml
    components/UsageMeter.qml
    views/WelcomeView.qml
    views/VibeView.qml
    views/CharactersView.qml
    views/LocationsView.qml
    views/PerformancesView.qml
    views/ScenesView.qml
    views/GrayboxEditor.qml
    views/TimelineView.qml
    views/ChatPanel.qml
    views/JobsPanel.qml
    views/PreferencesDialog.qml
)
list(TRANSFORM DIRECTOR_QML PREPEND qml/)
set_source_files_properties(qml/theme/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(director
    URI Director
    VERSION 1.0
    QML_FILES ${DIRECTOR_QML}
    RESOURCES resources/icons/director.svg
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/qml/Director
)

target_link_libraries(director PRIVATE directorcore Qt6::Quick Qt6::QuickControls2 Qt6::Multimedia)

set_target_properties(director PROPERTIES
    OUTPUT_NAME "GenesisStudio"
    MACOSX_BUNDLE_GUI_IDENTIFIER io.github.cd-4.director
    MACOSX_BUNDLE_BUNDLE_NAME "Genesis Studio"
    MACOSX_BUNDLE_BUNDLE_VERSION ${PROJECT_VERSION}
    MACOSX_BUNDLE_SHORT_VERSION_STRING ${PROJECT_VERSION}
    MACOSX_BUNDLE_INFO_PLIST ${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in
)
if(WIN32)
    target_sources(director PRIVATE ${PROJECT_SOURCE_DIR}/packaging/windows/director.rc)
endif()
if(APPLE)
    set(DIRECTOR_ICNS ${PROJECT_SOURCE_DIR}/packaging/macos/Director.icns)
    if(EXISTS ${DIRECTOR_ICNS})
        target_sources(director PRIVATE ${DIRECTOR_ICNS})
        set_source_files_properties(${DIRECTOR_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        set_target_properties(director PROPERTIES MACOSX_BUNDLE_ICON_FILE Director.icns)
    endif()
endif()

include(GNUInstallDirs)
install(TARGETS director
    BUNDLE DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
if(UNIX AND NOT APPLE)
    install(FILES ${PROJECT_SOURCE_DIR}/packaging/linux/io.github.cd_4.Director.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
    install(FILES ${PROJECT_SOURCE_DIR}/resources/icons/director.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME io.github.cd_4.Director.svg)
    install(FILES ${PROJECT_SOURCE_DIR}/packaging/linux/io.github.cd_4.Director.png DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps)
    install(FILES ${PROJECT_SOURCE_DIR}/packaging/linux/io.github.cd_4.Director.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
endif()


if(DIRECTOR_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
