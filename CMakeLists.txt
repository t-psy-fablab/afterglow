cmake_minimum_required(VERSION 3.22)
project(Afterglow VERSION 0.14.0 LANGUAGES CXX)
include(FetchContent)
find_package(Git REQUIRED)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 29396c22c93392d6738e021b83196283d6e4d850
    PATCH_COMMAND "${CMAKE_COMMAND}"
        "-DGIT_EXECUTABLE=${GIT_EXECUTABLE}"
        "-DPATCH_FILE=${CMAKE_CURRENT_SOURCE_DIR}/cmake/juce-software-rendering.patch"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/ApplyJucePatch.cmake")
FetchContent_MakeAvailable(JUCE)
option(AFTERGLOW_SOFTWARE_DIAGNOSTIC "Build the side-by-side software renderer diagnostic" OFF)
option(AFTERGLOW_SOFTWARE_RENDERING "Use software rendering with the normal plugin identity" ON)
option(AFTERGLOW_BLOCK_PROFILING "Enable DSP timers for the offline checker" OFF)
set(afterglow_product "Afterglow")
set(afterglow_bundle "com.homemadeaudio.afterglow")
set(afterglow_code AfGl)
if(AFTERGLOW_SOFTWARE_DIAGNOSTIC)
    set(afterglow_product "Afterglow Software Diagnostic")
    set(afterglow_bundle "com.homemadeaudio.afterglow.softwarediagnostic")
    set(afterglow_code AfSd)
endif()
juce_add_plugin(Afterglow COMPANY_NAME "Home Made Audio" BUNDLE_ID "${afterglow_bundle}"
    PLUGIN_MANUFACTURER_CODE HmAu PLUGIN_CODE ${afterglow_code} FORMATS VST3 PRODUCT_NAME "${afterglow_product}"
    IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE VST3_CATEGORIES Instrument Synth)
juce_add_binary_data(AfterglowTooltips HEADER_NAME AfterglowTooltipData.h
    NAMESPACE AfterglowTooltipData SOURCES TooltipCatalog.txt UiCatalog.txt)
juce_add_binary_data(AfterglowRackArt HEADER_NAME AfterglowRackArtData.h
    NAMESPACE AfterglowRackArtData SOURCES
    RackArt/Oscillator.png RackArt/Exciter.png RackArt/Motion.png RackArt/Envelope.png
    RackArt/Filter.png RackArt/Drive.png RackArt/Delay.png RackArt/Reverb.png RackArt/MasterPart.png)
target_sources(Afterglow PRIVATE Plugin.cpp)
target_compile_features(Afterglow PRIVATE cxx_std_17)
target_compile_definitions(Afterglow PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
if(AFTERGLOW_SOFTWARE_DIAGNOSTIC OR AFTERGLOW_SOFTWARE_RENDERING)
    target_compile_definitions(Afterglow PRIVATE AFTERGLOW_SOFTWARE_RENDERER=1)
endif()
target_link_libraries(Afterglow PRIVATE AfterglowTooltips AfterglowRackArt juce::juce_audio_processors juce::juce_recommended_config_flags)

add_executable(AfterglowCheck Check.cpp)
target_compile_features(AfterglowCheck PRIVATE cxx_std_17)
target_include_directories(AfterglowCheck PRIVATE "${juce_SOURCE_DIR}/modules")
target_compile_definitions(AfterglowCheck PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
target_link_libraries(AfterglowCheck PRIVATE Afterglow AfterglowTooltips AfterglowRackArt)
if(AFTERGLOW_BLOCK_PROFILING)
    target_compile_definitions(Afterglow PRIVATE AFTERGLOW_BLOCK_PROFILING=1)
    target_compile_definitions(AfterglowCheck PRIVATE AFTERGLOW_BLOCK_PROFILING=1)
    set_target_properties(AfterglowCheck PROPERTIES OUTPUT_NAME AfterglowBlockProfile)
endif()
