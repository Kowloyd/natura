# NATURA — Procedural Nature Synthesis & Cinematic Sound Design  (c) fiftyONE3
# Universal CMake project: Windows 10/11, macOS (Intel + Apple Silicon universal), Linux.
#
#   IMPORTANT: per the development specification nothing is built automatically.
#   Configure / build only when explicitly authorised (see BUILDING.md).
cmake_minimum_required (VERSION 3.22)

project (NATURA VERSION 1.0.0 LANGUAGES C CXX)

set (CMAKE_CXX_STANDARD 20)
set (CMAKE_CXX_STANDARD_REQUIRED ON)
set (CMAKE_CXX_EXTENSIONS OFF)
set_property (GLOBAL PROPERTY USE_FOLDERS ON)

if (APPLE)
    if (NOT CMAKE_OSX_ARCHITECTURES)
        set (CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary (Apple Silicon + Intel)" FORCE)
    endif()
    set (CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
endif()

option (NATURA_BUILD_TESTS "Build the platform-independent DSP unit tests" ON)
set (NATURA_JUCE_DIR "" CACHE PATH "Path to a local JUCE 8 checkout (empty = fetch JUCE 8.0.4)")

# ------------------------------------------------------------------------------------------------
# 1. Platform-independent DSP core (no JUCE, no platform headers)
# ------------------------------------------------------------------------------------------------
add_library (natura_core STATIC
    Source/Core/Parameters.cpp
    Source/Core/NaturaEngine.cpp
    Source/Sources/SourceGenerators.cpp
    Source/AudioAnalysis/ReferenceAnalyzer.cpp
    Source/Presets/FactoryPresets.cpp)
target_include_directories (natura_core PUBLIC Source)
set_target_properties (natura_core PROPERTIES POSITION_INDEPENDENT_CODE ON FOLDER "NATURA")
if (MSVC)
    target_compile_options (natura_core PRIVATE /W4 /fp:fast /permissive-)
else()
    target_compile_options (natura_core PRIVATE -Wall -Wextra -Wno-unused-parameter -O3 -ffast-math -fno-finite-math-only)
endif()

# ------------------------------------------------------------------------------------------------
# 2. JUCE plugin wrapper + GUI
# ------------------------------------------------------------------------------------------------
if (NATURA_JUCE_DIR)
    add_subdirectory (${NATURA_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include (FetchContent)
    FetchContent_Declare (JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable (JUCE)
endif()

set (NATURA_FORMATS VST3 Standalone)
if (APPLE)
    list (APPEND NATURA_FORMATS AU)
endif()
# AAX: the engine has no host-specific code. Add "AAX" here and call juce_set_aax_sdk_path() once the
# AAX SDK and a PACE signing setup are available.

juce_add_plugin (NATURA
    COMPANY_NAME "fiftyONE3"
    COMPANY_WEBSITE "https://fiftyone3.com"
    BUNDLE_ID "com.fiftyone3.natura"
    PLUGIN_MANUFACTURER_CODE F513
    PLUGIN_CODE Natr
    FORMATS ${NATURA_FORMATS}
    PRODUCT_NAME "NATURA"
    DESCRIPTION "Procedural Nature Synthesis & Cinematic Sound Design"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header (NATURA)

juce_add_binary_data (NaturaBinaryData SOURCES Resources/fiftyone3_logo.png)

target_sources (NATURA PRIVATE
    Source/Plugin/PluginProcessor.cpp
    Source/Presets/PresetManager.cpp
    Source/GUI/NaturaLookAndFeel.cpp
    Source/GUI/Widgets.cpp
    Source/GUI/Panels.cpp
    Source/GUI/Workbench.cpp
    Source/GUI/PluginEditor.cpp)

target_compile_definitions (NATURA PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0)

target_link_libraries (NATURA
    PRIVATE
        natura_core
        NaturaBinaryData
        juce::juce_audio_utils
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ------------------------------------------------------------------------------------------------
# 3. Unit tests (DSP core only, no JUCE)
# ------------------------------------------------------------------------------------------------
if (NATURA_BUILD_TESTS)
    enable_testing()
    add_executable (natura_tests Tests/NaturaTests.cpp)
    target_link_libraries (natura_tests PRIVATE natura_core)
    add_test (NAME natura_dsp_tests COMMAND natura_tests)
    add_executable (natura_demo Tools/DemoRender.cpp)      # offline renderer: factory presets -> WAV
    target_link_libraries (natura_demo PRIVATE natura_core)
endif()
