cmake_minimum_required(VERSION 3.22)
project(LibertySFZReborn VERSION 0.2.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
enable_testing()
add_executable(EngineTest Tests/Engine.cpp)
add_test(NAME Engine COMMAND EngineTest)
add_executable(GlassKeysTest Tests/GlassKeys.cpp)
add_test(NAME GlassKeys COMMAND GlassKeysTest)
set_tests_properties(GlassKeys PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
add_executable(AdvancedTest Tests/Advanced.cpp)
add_test(NAME Advanced COMMAND AdvancedTest "${CMAKE_CURRENT_SOURCE_DIR}/Examples/Alternance.sfz")
option(TEST_ONLY "Build DSP tests only" OFF)
if(TEST_ONLY)
  return()
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_binary_data(Faces SOURCES Art/p0.png Art/p1.png Art/p2.png Art/p3.png Art/p4.png)
juce_add_plugin(Reborn
    COMPANY_NAME "Liberty Music Software"
    BUNDLE_ID com.libertymusicsoftware.sfzreborn
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
    PLUGIN_MANUFACTURER_CODE Lbms PLUGIN_CODE SzRb
    FORMATS AU VST3 Standalone
    PRODUCT_NAME "Liberty SFZ Reborn")
target_sources(Reborn PRIVATE Source/Plugin.cpp)
target_compile_definitions(Reborn PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 NOMINMAX=1)
target_link_libraries(Reborn PRIVATE Faces juce::juce_audio_utils juce::juce_dsp PUBLIC juce::juce_recommended_config_flags)
if(MSVC)
  target_compile_options(Reborn PRIVATE /utf-8 /bigobj)
endif()
