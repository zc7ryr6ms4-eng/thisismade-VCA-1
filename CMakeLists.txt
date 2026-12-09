cmake_minimum_required(VERSION 3.22)

project(thisismadeVCA1 VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# CLAP: JUCE baut das Format nicht selbst, deshalb die clap-juce-extensions (MIT)
FetchContent_Declare(clap-juce-extensions
    GIT_REPOSITORY https://github.com/free-audio/clap-juce-extensions.git
    GIT_TAG 1a1f724153f7fe9960804b045d8d708f3eb29ac3)
FetchContent_MakeAvailable(clap-juce-extensions)

juce_add_plugin(thisismadeVCA1
    PRODUCT_NAME "thisismade VCA-1"
    COMPANY_NAME "thisismade"
    BUNDLE_ID "io.github.thisismade.vca1"
    PLUGIN_MANUFACTURER_CODE Thsm
    PLUGIN_CODE Vca1
    FORMATS VST3
    VST3_CATEGORIES Fx Dynamics
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(thisismadeVCA1 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(thisismadeVCA1 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(thisismadeVCA1
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

clap_juce_extensions_plugin(TARGET thisismadeVCA1
    CLAP_ID "io.github.thisismade.vca1"
    CLAP_FEATURES audio-effect compressor stereo mono
    CLAP_MANUAL_URL "https://github.com/zc7ryr6ms4-eng/thisismade-VCA-1"
    CLAP_SUPPORT_URL "https://github.com/zc7ryr6ms4-eng/thisismade-VCA-1")

# Signaltests (ohne Host): cmake -B build -DVCA1_BUILD_TESTS=ON && cmake --build build --target vca1_tests
option(VCA1_BUILD_TESTS "Signaltests bauen" OFF)
if(VCA1_BUILD_TESTS)
    juce_add_console_app(vca1_tests PRODUCT_NAME "vca1_tests")
    target_sources(vca1_tests PRIVATE
        tests/Tests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp)
    target_compile_definitions(vca1_tests PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(vca1_tests
        PRIVATE
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags)
endif()
