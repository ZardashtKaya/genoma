cmake_minimum_required(VERSION 3.22)
project(Genoma VERSION 0.1.0 LANGUAGES C CXX OBJCXX)
include(FetchContent)
FetchContent_Declare(JUCE
    URL https://codeload.github.com/juce-framework/JUCE/tar.gz/refs/tags/8.0.12
    URL_HASH SHA256=dec1a8baee5aaec4502b717a421b850e257ab7e9c2efd03766185ec1957cf102
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)
juce_add_gui_app(Genoma PRODUCT_NAME "Genoma" BUNDLE_ID "local.genoma.sequencer"
    COMPANY_NAME "Genoma Studio" ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Source/Genoma.svg")
target_sources(Genoma PRIVATE Source/Main.cpp)
target_compile_features(Genoma PRIVATE cxx_std_20)
target_compile_definitions(Genoma PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_PLUGINHOST_VST3=1 JUCE_PLUGINHOST_AU=1 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(Genoma PRIVATE juce::juce_audio_utils z)
enable_testing()
add_test(NAME Playback COMMAND Genoma --test)
option(GENOMA_TEST_PLUGIN "Build the JUCE gain example for host tests" OFF)
if(GENOMA_TEST_PLUGIN)
    juce_add_plugin(TestGain FORMATS VST3 COMPANY_NAME Genoma
        PLUGIN_MANUFACTURER_CODE Gnma PLUGIN_CODE Tsgn
        PRODUCT_NAME "Genoma Test Gain" COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(TestGain PRIVATE Source/TestGain.cpp)
    target_include_directories(TestGain PRIVATE "${juce_SOURCE_DIR}/examples/Plugins")
    target_compile_definitions(TestGain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
    target_link_libraries(TestGain PRIVATE juce::juce_audio_utils)
    add_test(NAME VST3 COMMAND Genoma --test-vst "$<TARGET_BUNDLE_DIR:TestGain_VST3>")
endif()
