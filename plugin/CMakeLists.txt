cmake_minimum_required(VERSION 3.22)
project(Singular VERSION 3.3.1 LANGUAGES C CXX)
if(APPLE)
  enable_language(OBJC OBJCXX)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# Nothing but the VST3 entry points may be visible: a host also made with JUCE would otherwise share inline code with the plugin and crash
foreach(lang C CXX OBJC OBJCXX)
  set(CMAKE_${lang}_VISIBILITY_PRESET hidden)
endforeach()
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)
if(MSVC)
  add_compile_options(/MP)
endif()
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no Visual C++ redistributable needed

# JUCE: a local copy with -DJUCE_DIR=..., otherwise downloaded at the pinned version
set(JUCE_DIR "" CACHE PATH "Folder of a JUCE 9 checkout")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} ${CMAKE_BINARY_DIR}/juce EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

# The interface is the web app, built as one self-contained page
set(SINGULAR_UI ${CMAKE_CURRENT_SOURCE_DIR}/../web/dist-single/index.html)
if(NOT EXISTS ${SINGULAR_UI})
  message(FATAL_ERROR "Interface not built. Run first:  cd web && npm ci && npm run build:single")
endif()

set(SINGULAR_BUILD_TESTS OFF)
add_subdirectory(../core ${CMAKE_BINARY_DIR}/core)

juce_add_plugin(Singular
  PRODUCT_NAME "SINGULAR" COMPANY_NAME "Singular Audio" BUNDLE_ID "audio.singular.synth"
  PLUGIN_MANUFACTURER_CODE Sngl PLUGIN_CODE Sng1 FORMATS VST3 Standalone
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth
  NEEDS_WEBVIEW2 TRUE NEEDS_WEB_BROWSER TRUE ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/../web/public/icon-512.png)
juce_add_binary_data(SingularAssets SOURCES ${SINGULAR_UI} assets/skull.png)
target_sources(Singular PRIVATE source/Processor.cpp source/PresetFormat.cpp source/Editor.cpp source/Updater.cpp source/Focus.cpp)
if(APPLE)
  target_sources(Singular PRIVATE source/Focus.mm)
  set_source_files_properties(source/Focus.mm PROPERTIES COMPILE_FLAGS -fobjc-arc)
endif()
target_compile_definitions(Singular PUBLIC
  JUCE_WEB_BROWSER=1 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1)
target_link_libraries(Singular PRIVATE singular_core SingularAssets juce::juce_audio_utils juce::juce_cryptography juce::juce_dsp juce::juce_recommended_config_flags)
option(SINGULAR_LTO "Link-time optimisation of the wrapper (slow to link)" OFF)
if(SINGULAR_LTO)
  target_link_libraries(Singular PRIVATE juce::juce_recommended_lto_flags)
endif()

# Loads the finished .vst3 the way a host does
option(SINGULAR_HOST_TEST "Build the VST3 host test" ON)
if(SINGULAR_HOST_TEST)
  juce_add_console_app(singular_host_test PRODUCT_NAME "singular_host_test")
  target_sources(singular_host_test PRIVATE tests/host_test.cpp)
  target_compile_definitions(singular_host_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(singular_host_test PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  juce_add_console_app(singular_upgrade_test PRODUCT_NAME "singular_upgrade_test")
  target_sources(singular_upgrade_test PRIVATE tests/upgrade_test.cpp)
  target_compile_definitions(singular_upgrade_test PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
  target_link_libraries(singular_upgrade_test PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
  # Mac: puts a version in the place of another, on copies. It says it is 0.0.1, so that the published version is always newer
  if(APPLE)
    juce_add_console_app(singular_install_test PRODUCT_NAME "singular_install_test")
    target_sources(singular_install_test PRIVATE tests/install_test.cpp source/Updater.cpp)
    target_compile_definitions(singular_install_test PRIVATE JucePlugin_VersionString="0.0.1" NEW_VERSION="${PROJECT_VERSION}" BUNDLE_ID="audio.singular.synth" BUNDLE_NAME="SINGULAR.vst3" JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
    target_link_libraries(singular_install_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
  endif()
  juce_add_console_app(singular_update_test PRODUCT_NAME "singular_update_test")
  target_sources(singular_update_test PRIVATE tests/update_test.cpp source/Updater.cpp)
  target_compile_definitions(singular_update_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JucePlugin_VersionString="3.1.0")
  target_link_libraries(singular_update_test PRIVATE juce::juce_events juce::juce_cryptography juce::juce_recommended_config_flags)
endif()
