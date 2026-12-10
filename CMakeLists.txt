# ============================================================================
#  CMakeLists.txt — the "recipe" that tells CMake how to build the plugin.
#
#  CMake doesn't compile anything itself. It *generates* a project for your
#  real build tool: a Visual Studio .sln on Windows, an Xcode project on macOS,
#  or Ninja/Makefiles on Linux. Same recipe, every platform.
# ============================================================================
cmake_minimum_required(VERSION 3.22)

project(VSTPlayground VERSION 0.1.0)

# JUCE is written in modern C++; 20 is a good default.
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ----------------------------------------------------------------------------
#  1. Get JUCE
#
#  FetchContent downloads JUCE from GitHub the first time you configure, then
#  reuses it. Pinning a tag (9.0.7) means everyone — you, CI, future you —
#  builds against exactly the same framework version.
# ----------------------------------------------------------------------------
include(FetchContent)
set(FETCHCONTENT_QUIET OFF)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        9.0.7
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

# ----------------------------------------------------------------------------
#  2. Describe the plugin
#
#  juce_add_plugin() creates one "shared code" library plus one target per
#  format listed in FORMATS. The Standalone format wraps the same plugin in a
#  little desktop app — handy for testing without opening a DAW.
# ----------------------------------------------------------------------------
juce_add_plugin(FirstGain
    COMPANY_NAME            "jbenward"
    PRODUCT_NAME            "First Gain"
    # Every plugin needs a unique 4-char manufacturer code (1st letter
    # uppercase) and a 4-char plugin code. DAWs use these to identify it.
    PLUGIN_MANUFACTURER_CODE Jbwd
    PLUGIN_CODE              Fgn1
    FORMATS                  VST3 Standalone
    IS_SYNTH                 FALSE   # it processes audio, it doesn't generate notes
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    # After a build, copy the .vst3 into the system plugin folder so your DAW
    # finds it. (On Windows that's C:\Program Files\Common Files\VST3, which
    # needs admin rights — see README if this step fails.)
    COPY_PLUGIN_AFTER_BUILD  FALSE
)

# Generates JuceHeader.h, which pulls in all the JUCE modules we link below.
juce_generate_juce_header(FirstGain)

target_sources(FirstGain PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(FirstGain PUBLIC
    JUCE_WEB_BROWSER=0          # we don't need an embedded browser
    JUCE_USE_CURL=0             # or networking
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(FirstGain
    PRIVATE
        juce::juce_audio_utils      # audio processing + plugin client glue
        juce::juce_dsp              # filters, gain, oscillators... (for later!)
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)
