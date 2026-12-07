cmake_minimum_required(VERSION 3.22)

project(DonKeyPiano VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Build universal binary on macOS" FORCE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS deployment target" FORCE)
endif()

option(DONKEY_BUILD_TESTS "Build unit tests" ON)
option(DONKEY_COPY_PLUGIN_AFTER_BUILD "Copy built plugin to system plugin folder" OFF)
option(DONKEY_USE_DEV_SAMPLES_DIR "Embed local assets/samples fallback path for development" ON)

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/third_party/JUCE/CMakeLists.txt")
    add_subdirectory(third_party/JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(JUCE)
endif()

set(DONKEY_PLUGIN_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND DONKEY_PLUGIN_FORMATS AU)
endif()

juce_add_plugin(DonKeyPiano
    COMPANY_NAME "Don-Key"
    PLUGIN_MANUFACTURER_CODE DnKy
    PLUGIN_CODE DkPn
    FORMATS ${DONKEY_PLUGIN_FORMATS}
    PRODUCT_NAME "Don-Key Piano"
    BUNDLE_ID "com.donkey.piano"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${DONKEY_COPY_PLUGIN_AFTER_BUILD}
    VST3_CATEGORIES "Instrument" "Piano"
)

add_library(DonKeyEngine STATIC
    source/dsp/SfzParser.h
    source/dsp/SfzParser.cpp
    source/dsp/SampleBank.h
    source/dsp/SampleBank.cpp
    source/dsp/PianoEngine.h
    source/dsp/PianoEngine.cpp
)

target_include_directories(DonKeyEngine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/source")
set_target_properties(DonKeyEngine PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_compile_definitions(DonKeyEngine PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
)
target_link_libraries(DonKeyEngine
    PUBLIC
        juce::juce_audio_basics
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_core
)

if(DONKEY_USE_DEV_SAMPLES_DIR)
    target_compile_definitions(DonKeyEngine PUBLIC
        DONKEY_DEV_SAMPLES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets/samples"
    )
endif()

target_sources(DonKeyPiano PRIVATE
    source/PluginProcessor.h
    source/PluginProcessor.cpp
    source/PluginEditor.h
    source/PluginEditor.cpp
    source/ui/DonKeyLookAndFeel.h
    source/ui/PianoKeyboardWidget.h
)

juce_add_binary_data(DonKeyPianoAssets SOURCES
    assets/ui/piano_harp.jpg
)

target_compile_definitions(DonKeyPiano PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
)

target_link_libraries(DonKeyPiano
    PRIVATE
        DonKeyEngine
        DonKeyPianoAssets
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(DONKEY_BUILD_TESTS)
    enable_testing()
    add_executable(DonKeyPianoTests
        tests/EngineTests.cpp
    )
    target_link_libraries(DonKeyPianoTests
        PRIVATE
            DonKeyEngine
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )
    add_test(NAME DonKeyPianoTests COMMAND DonKeyPianoTests)
endif()
