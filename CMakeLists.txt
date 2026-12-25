cmake_minimum_required(VERSION 3.21)

project(vespera
    VERSION 0.3.0
    DESCRIPTION "Standalone, distro-agnostic Linux music player companion"
    HOMEPAGE_URL "https://github.com/hamza-abdelmoumene/vespera"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Qml Quick QuickControls2 DBus Network)

qt_standard_project_setup(REQUIRES 6.5)

# Auto-generate qmldir entries for QML files kept in subdirectories.
if(QT_KNOWN_POLICY_QTP0004)
    qt_policy(SET QTP0004 NEW)
endif()

# Everything but main() and the QML, so the tests can link it too.
qt_add_library(vespera_core STATIC
    src/core/OklchColor.h
    src/core/PaletteExtractor.h
    src/core/PaletteExtractor.cpp
    src/core/MprisPlayer.h
    src/core/MprisPlayer.cpp
    src/core/MprisController.h
    src/core/MprisController.cpp
    src/core/AppController.h
    src/core/AppController.cpp
    src/core/ControlAdaptor.h
    src/core/Lrc.h
    src/core/Lrc.cpp
    src/core/LyricsService.h
    src/core/LyricsService.cpp
    src/core/CavaService.h
    src/core/CavaService.cpp
    src/core/EqService.h
    src/core/EqService.cpp
    src/core/ThemeManager.h
    src/core/ThemeManager.cpp
    src/core/AppImageProvider.h
    src/core/CoverStore.h
    src/core/CoverStore.cpp
    src/core/FrameWatch.h
    src/core/SleepTimer.h
    src/core/SleepTimer.cpp
    src/core/JournalService.h
    src/core/JournalService.cpp
    src/core/CardService.h
    src/core/CardService.cpp
)
target_include_directories(vespera_core PUBLIC src/core)
target_compile_definitions(vespera_core PUBLIC VESPERA_VERSION="${PROJECT_VERSION}")
target_link_libraries(vespera_core PUBLIC
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::DBus Qt6::Network)

qt_add_executable(vespera src/main.cpp)

set_source_files_properties(qml/Theme.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(vespera
    URI Vespera
    VERSION 1.0
    QML_FILES
        qml/Main.qml
        qml/Theme.qml
        qml/blockfont.js
        qml/scene/CoverBackdrop.qml
        qml/scene/AuroraOverlay.qml
        qml/scene/StarfieldOverlay.qml
        qml/scene/SynthwaveOverlay.qml
        qml/scene/Backdrop.qml
        qml/scene/FloatingNotes.qml
        qml/components/GlassPanel.qml
        qml/components/EclipseDisc.qml
        qml/components/DiscGlow.qml
        qml/components/NowPlaying.qml
        qml/components/TransportBar.qml
        qml/components/GlyphButton.qml
        qml/components/SeekBar.qml
        qml/components/Equalizer.qml
        qml/components/LyricsPanel.qml
        qml/components/PlayerPane.qml
        qml/components/PlaybackExtras.qml
        qml/components/PresetButton.qml
        qml/components/IconButton.qml
        qml/components/ThemePicker.qml
        qml/components/HelpOverlay.qml
        qml/components/NightSky.qml
        qml/components/Toast.qml
)

qt_add_resources(vespera "fonts"
    PREFIX "/"
    FILES
        assets/fonts/JetBrainsMono-Regular.ttf
        assets/fonts/JetBrainsMono-Medium.ttf
        assets/fonts/JetBrainsMono-Bold.ttf
        assets/fonts/JetBrainsMono-ExtraBold.ttf
        assets/fonts/MapleMono-Regular.ttf
        assets/fonts/MapleMono-Bold.ttf
        assets/fonts/Rubik-Variable.ttf
)

target_link_libraries(vespera PRIVATE vespera_core Qt6::QuickControls2)

include(GNUInstallDirs)
install(TARGETS vespera
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

install(FILES packaging/vespera.desktop
    DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES packaging/icons/vespera.svg
    DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES packaging/io.github.hamza_abdelmoumene.vespera.metainfo.xml
    DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(vespera_tests tests/test_core.cpp)
    target_link_libraries(vespera_tests PRIVATE vespera_core Qt6::Test)
    target_compile_definitions(vespera_tests PRIVATE VESPERA_QML_DIR="${CMAKE_CURRENT_SOURCE_DIR}/qml")
    # A private bus: the tests put a pretend player on it, and must neither see nor
    # disturb the real one.
    find_program(DBUS_RUN_SESSION dbus-run-session)
    if(DBUS_RUN_SESSION)
        add_test(NAME core COMMAND ${DBUS_RUN_SESSION} -- $<TARGET_FILE:vespera_tests>)
    else()
        add_test(NAME core COMMAND vespera_tests)
    endif()
    set_tests_properties(core PROPERTIES TIMEOUT 120 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
