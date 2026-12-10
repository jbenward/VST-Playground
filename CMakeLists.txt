# ============================================================================
#  CMakeLists.txt — the "recipe" that tells CMake how to build the plugin.
#
#  CMake doesn't compile anything itself. It *generates* a project for your
#  real build tool: a Visual Studio .sln on Windows, an Xcode project on macOS,
#  or Ninja/Makefiles on Linux. Same recipe, every platform.
# ============================================================================
cmake_minimum_required(VERSION 3.22)

project(VSTPlayground VERSION 0.2.0)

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
#  2. The plugins
#
#  Each plugin lives in its own folder under plugins/ with its own small
#  CMakeLists.txt. JUCE is downloaded once (above) and shared by all of them.
# ----------------------------------------------------------------------------
enable_testing()

add_subdirectory(plugins/FirstGain)
add_subdirectory(plugins/Datapath)
