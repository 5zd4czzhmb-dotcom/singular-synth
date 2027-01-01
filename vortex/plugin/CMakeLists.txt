cmake_minimum_required(VERSION 3.22)
project(Vortex VERSION 0.13.0 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Only the VST3 entry points may be visible: a host also made with JUCE would otherwise share code with the plugin
foreach(lang C CXX OBJC OBJCXX)
  set(CMAKE_${lang}_VISIBILITY_PRESET hidden)
endforeach()
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if(MSVC)
  add_compile_options(/MP /utf-8)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no Visual C++ redistributable needed

set(JUCE_DIR "" CACHE PATH "Folder of a JUCE 9 checkout; empty: downloaded at the pinned version")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(VORTEX_UI "" CACHE FILEPATH "plugin.html made by web/build.py")
if(NOT EXISTS "${VORTEX_UI}")
  message(FATAL_ERROR "Set VORTEX_UI to the plugin.html made by web/build.py (see docs/COMPILATION.md)")
endif()
add_subdirectory(../core ${CMAKE_BINARY_DIR}/core)

# The codes below identify the instrument in saved projects: never change them.
juce_add_plugin(Vortex
  PRODUCT_NAME "VORTEX" COMPANY_NAME "Vortex Audio" BUNDLE_ID "audio.vortex.synth"
  PLUGIN_MANUFACTURER_CODE Vrtx PLUGIN_CODE Vtx1 FORMATS VST3
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth
  NEEDS_WEBVIEW2 TRUE NEEDS_WEB_BROWSER TRUE)
juce_add_binary_data(VortexAssets SOURCES ${VORTEX_UI})
target_sources(Vortex PRIVATE source/Processor.cpp source/Editor.cpp source/SampleStore.cpp source/SoundLibrary.cpp source/SoundMaker.cpp source/Focus.cpp source/Updater.cpp)
if(APPLE)
  target_sources(Vortex PRIVATE source/Focus.mm)
  set_source_files_properties(source/Focus.mm PROPERTIES COMPILE_FLAGS -fobjc-arc)
endif()
target_compile_definitions(Vortex PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1 JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(Vortex PRIVATE vortex_core VortexAssets juce::juce_audio_utils juce::juce_audio_formats juce::juce_cryptography juce::juce_recommended_config_flags)

# Which release is announced, and what may be downloaded
juce_add_console_app(vortex_update_test PRODUCT_NAME "vortex_update_test")
target_sources(vortex_update_test PRIVATE tests/update_test.cpp source/Updater.cpp)
target_compile_definitions(vortex_update_test PRIVATE JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(vortex_update_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
# Mac: puts a version in the place of another, on copies. It says it is 0.0.1, so that the published version is always newer
if(APPLE)
  juce_add_console_app(vortex_install_test PRODUCT_NAME "vortex_install_test")
  target_sources(vortex_install_test PRIVATE tests/install_test.cpp source/Updater.cpp)
  target_compile_definitions(vortex_install_test PRIVATE JucePlugin_VersionString="0.0.1" NEW_VERSION="${PROJECT_VERSION}" BUNDLE_ID="audio.vortex.synth" BUNDLE_NAME="VORTEX.vst3" JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
  target_link_libraries(vortex_install_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
endif()

# Mac: the interface in the system's web view, who gets the keyboard, what it costs
if(APPLE)
  add_executable(vortex_window_test tests/window_test.mm source/Focus.mm)
  set_source_files_properties(tests/window_test.mm PROPERTIES COMPILE_FLAGS -fobjc-arc)
  target_link_libraries(vortex_window_test PRIVATE vortex_core "-framework AppKit" "-framework WebKit" "-framework QuartzCore")
endif()

# Loads the finished .vst3 the way a host does
juce_add_console_app(vortex_host_test PRODUCT_NAME "vortex_host_test")
target_sources(vortex_host_test PRIVATE tests/host_test.cpp)
target_compile_definitions(vortex_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(vortex_host_test PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_recommended_config_flags)

# Imports real files: WAV, AIFF, MP3, FLAC
juce_add_console_app(vortex_store_test PRODUCT_NAME "vortex_store_test")
target_sources(vortex_store_test PRIVATE tests/store_test.cpp source/SampleStore.cpp source/SoundLibrary.cpp source/SoundMaker.cpp)
target_compile_definitions(vortex_store_test PRIVATE JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_MP3AUDIOFORMAT=1)
target_link_libraries(vortex_store_test PRIVATE vortex_core juce::juce_audio_formats juce::juce_events juce::juce_recommended_config_flags)
