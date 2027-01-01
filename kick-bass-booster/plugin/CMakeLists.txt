cmake_minimum_required(VERSION 3.22)
project(KickBassBooster VERSION 0.14.1 LANGUAGES C CXX)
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

set(KBB_UI "" CACHE FILEPATH "plugin.html made by web/build.py")
if(NOT EXISTS "${KBB_UI}")
  message(FATAL_ERROR "Set KBB_UI to the plugin.html made by web/build.py (see docs/COMPILATION.md)")
endif()
add_subdirectory(../core ${CMAKE_BINARY_DIR}/core)

# Linux only serves the automatic tests: no web view there, the window shows a message
if(WIN32 OR APPLE)
  set(KBB_WEB TRUE)
else()
  option(KBB_LINUX_WEB "Show the page on Linux too, with WebKitGTK, to try the plugin there" OFF)
  set(KBB_WEB ${KBB_LINUX_WEB})
endif()

# The codes below identify the instrument in saved projects: never change them.
juce_add_plugin(KickBassBooster
  PRODUCT_NAME "KICK BASS BOOSTER" COMPANY_NAME "Kick Bass Booster Audio" BUNDLE_ID "audio.kickbassbooster.synth"
  PLUGIN_MANUFACTURER_CODE Kbba PLUGIN_CODE Kbb1 FORMATS VST3
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth Drum
  NEEDS_WEBVIEW2 ${KBB_WEB} NEEDS_WEB_BROWSER ${KBB_WEB})
juce_add_binary_data(KbbAssets SOURCES ${KBB_UI})
target_sources(KickBassBooster PRIVATE source/Processor.cpp source/Editor.cpp source/Focus.cpp source/SampleStore.cpp source/Library.cpp source/Updater.cpp)
if(APPLE)
  target_sources(KickBassBooster PRIVATE source/Focus.mm)
  set_source_files_properties(source/Focus.mm PROPERTIES COMPILE_FLAGS -fobjc-arc)
endif()
option(KBB_TRACE "What the page says goes to the terminal, to look for a fault" OFF)
target_compile_definitions(KickBassBooster PUBLIC KBB_TRACE=$<BOOL:${KBB_TRACE}> JUCE_WEB_BROWSER=$<BOOL:${KBB_WEB}> JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 $<$<BOOL:${KBB_WEB}>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_link_libraries(KickBassBooster PRIVATE kbb_core KbbAssets juce::juce_audio_utils juce::juce_cryptography juce::juce_recommended_config_flags)

# Import and project recall, on the processor itself
juce_add_console_app(kbb_store_test PRODUCT_NAME "kbb_store_test")
target_sources(kbb_store_test PRIVATE tests/store_test.cpp)
target_include_directories(kbb_store_test PRIVATE $<TARGET_PROPERTY:KickBassBooster,INCLUDE_DIRECTORIES>)
target_compile_definitions(kbb_store_test PRIVATE $<TARGET_PROPERTY:KickBassBooster,COMPILE_DEFINITIONS>)
target_link_libraries(kbb_store_test PRIVATE KickBassBooster kbb_core)

# Which release is announced, and what may be downloaded
juce_add_console_app(kbb_update_test PRODUCT_NAME "kbb_update_test")
target_sources(kbb_update_test PRIVATE tests/update_test.cpp source/Updater.cpp)
target_compile_definitions(kbb_update_test PRIVATE JucePlugin_VersionString="${PROJECT_VERSION}" JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(kbb_update_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)

# Mac: puts a version in the place of another, on copies. It says it is 0.0.1, so that the published version is always newer
if(APPLE)
  juce_add_console_app(kbb_install_test PRODUCT_NAME "kbb_install_test")
  target_sources(kbb_install_test PRIVATE tests/install_test.cpp source/Updater.cpp)
  target_compile_definitions(kbb_install_test PRIVATE JucePlugin_VersionString="0.0.1" NEW_VERSION="${PROJECT_VERSION}" BUNDLE_ID="audio.kickbassbooster.synth" BUNDLE_NAME="KICK BASS BOOSTER.vst3" JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
  target_link_libraries(kbb_install_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
endif()

# Loads the finished .vst3 the way a host does
juce_add_console_app(kbb_host_test PRODUCT_NAME "kbb_host_test")
target_sources(kbb_host_test PRIVATE tests/host_test.cpp)
target_compile_definitions(kbb_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(kbb_host_test PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
