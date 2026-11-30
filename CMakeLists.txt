cmake_minimum_required(VERSION 3.21)
project(DJVoice VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Gui Widgets Sql Multimedia Test)
qt_standard_project_setup()

set(DJVOICE_CORE_SOURCES
    src/i18n/Translator.h
    src/i18n/Translator.cpp
    src/core/AudioTypes.h
    src/core/RingBuffer.h
    src/core/RingBuffer.cpp
    src/core/WavFile.h
    src/core/WavFile.cpp
    src/core/SampleNaming.h
    src/core/SampleNaming.cpp
    src/core/AudioProcessing.h
    src/library/Database.h
    src/library/Database.cpp
    src/library/SampleLibrary.h
    src/library/SampleLibrary.cpp
    src/capture/CaptureSource.h
    src/capture/CaptureFactory.h
    src/soundboard/HotkeyManager.h
    src/soundboard/HotkeyManager.cpp
)

if(WIN32)
    enable_language(RC)
    list(APPEND DJVOICE_CORE_SOURCES src/capture/WasapiCapture.h src/capture/WasapiCapture.cpp)
endif()
list(APPEND DJVOICE_CORE_SOURCES src/capture/ToneCaptureSource.h src/capture/ToneCaptureSource.cpp)

add_library(djvoice_core STATIC ${DJVOICE_CORE_SOURCES})
target_include_directories(djvoice_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(djvoice_core PUBLIC Qt6::Core Qt6::Gui Qt6::Sql)

if(WIN32)
    target_link_libraries(djvoice_core PRIVATE ole32 uuid avrt Mmdevapi)
    target_compile_definitions(djvoice_core PRIVATE UNICODE _UNICODE NOMINMAX)
endif()

qt_add_executable(djvoice
    src/main.cpp
    src/app/AppController.h
    src/app/AppController.cpp
    src/soundboard/Soundboard.h
    src/soundboard/Soundboard.cpp
    src/ui/Theme.h
    src/ui/Theme.cpp
    src/ui/UiLanguage.h
    src/ui/UiLanguage.cpp
    src/ui/MainWindow.h
    src/ui/MainWindow.cpp
    src/ui/DashboardPage.h
    src/ui/DashboardPage.cpp
    src/ui/CapturePage.h
    src/ui/CapturePage.cpp
    src/ui/LibraryPage.h
    src/ui/LibraryPage.cpp
    src/ui/EditorPage.h
    src/ui/EditorPage.cpp
    src/ui/SoundboardPage.h
    src/ui/SoundboardPage.cpp
    src/ui/SettingsPage.h
    src/ui/SettingsPage.cpp
    src/ui/WaveformWidget.h
    src/ui/WaveformWidget.cpp
    src/ui/LevelMeter.h
    src/ui/LevelMeter.cpp
)

target_link_libraries(djvoice PRIVATE djvoice_core Qt6::Widgets Qt6::Gui Qt6::Multimedia)
set_target_properties(djvoice PROPERTIES WIN32_EXECUTABLE TRUE)

qt_add_resources(djvoice "djvoice_assets"
    PREFIX "/"
    FILES res/djvoice.png res/djvoice.svg
)

if(WIN32)
    target_link_libraries(djvoice PRIVATE ole32)
    # Executable icon shown in Explorer, the taskbar and the Alt+Tab switcher.
    target_sources(djvoice PRIVATE res/djvoice.rc)
endif()

enable_testing()
add_subdirectory(tests)
