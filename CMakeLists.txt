cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
project(VermillionEQ VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

set(JUCE_DIR "" CACHE PATH "Local JUCE checkout; downloaded when empty")
if(JUCE_DIR)
  add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
  include(FetchContent)
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.7 GIT_SHALLOW ON)
  FetchContent_MakeAvailable(JUCE)
endif()

set(VE_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND VE_FORMATS AU)
endif()

juce_add_plugin(VermillionEQ
  PRODUCT_NAME "Vermillion EQ"
  COMPANY_NAME "Vermillyons"
  BUNDLE_ID com.vermillyons.vermillioneq
  PLUGIN_MANUFACTURER_CODE Vrml
  PLUGIN_CODE Veq1
  FORMATS ${VE_FORMATS}
  IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE
  VST3_CATEGORIES Fx EQ
  AU_MAIN_TYPE kAudioUnitType_Effect
  MICROPHONE_PERMISSION_ENABLED TRUE
  MICROPHONE_PERMISSION_TEXT "Vermillion EQ processes sound from your audio input."
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(VermillionEQ PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(VermillionEQ PUBLIC Source)
target_compile_definitions(VermillionEQ PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_REPORT_APP_USAGE=0)
juce_add_binary_data(VEAssets SOURCES
  Assets/TenorSans_400Regular.ttf Assets/Barlow_500Medium.ttf Assets/Barlow_600SemiBold.ttf)
set_target_properties(VEAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_link_libraries(VermillionEQ
  PRIVATE VEAssets juce::juce_audio_utils juce::juce_dsp
  PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)

option(VE_TESTS "Build the test program" OFF)
if(VE_TESTS)
  juce_add_console_app(VETests PRODUCT_NAME "VETests")
  target_sources(VETests PRIVATE Tests/Tests.cpp)
  target_link_libraries(VETests PRIVATE VermillionEQ)
  target_include_directories(VETests PRIVATE $<TARGET_PROPERTY:VermillionEQ,INCLUDE_DIRECTORIES>)
  target_compile_definitions(VETests PRIVATE $<TARGET_PROPERTY:VermillionEQ,COMPILE_DEFINITIONS>)
endif()
