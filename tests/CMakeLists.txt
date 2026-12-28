# Whole-plugin tests.  StSynthPluginTests [--list] [--only a,b] [--snapshot <dir> [--shot text]] [--render <dir> [--preset text]] [--load]  (see Harness.h)
#
# STSYNTH_DEV=ON (the default for this folder on its own) builds only this tool, without the plug-in formats: JUCE and st_shell
# come from one static library that can be shared between build folders (STSYNTH_BASE_LIB=<path to libstsynth_base.a>).
set(STSYNTH_BASE_LIB "" CACHE FILEPATH "A libstsynth_base.a built before; empty = build it here")

set(STSYNTH_JUCE_MODULES juce_audio_utils juce_dsp juce_gui_extra)
if(STSYNTH_BASE_LIB)
    add_library(stsynth_base STATIC IMPORTED GLOBAL)
    set_target_properties(stsynth_base PROPERTIES IMPORTED_LOCATION "${STSYNTH_BASE_LIB}")
    set(scope INTERFACE)
else()
    add_library(stsynth_base STATIC)
    target_sources(stsynth_base PRIVATE "${CMAKE_CURRENT_LIST_DIR}/base.cpp")
    target_link_libraries(stsynth_base PRIVATE st::st_shell juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
    target_compile_features(stsynth_base PUBLIC cxx_std_20)
    set(scope PUBLIC)
endif()
set(defs JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_REPORT_APP_USAGE=0 JUCE_MODAL_LOOPS_PERMITTED=0 JUCE_STRICT_REFCOUNTEDPOINTER=1
    JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 $<$<CONFIG:Debug>:DEBUG=1> $<$<CONFIG:Debug>:_DEBUG=1> $<$<NOT:$<CONFIG:Debug>>:NDEBUG=1> $<$<NOT:$<CONFIG:Debug>>:_NDEBUG=1>
    JucePlugin_Name="ST Synth" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0
    JucePlugin_Build_VST3=0 JucePlugin_Build_AU=0 JucePlugin_Build_Standalone=0
    ST_PRODUCT_NAME="ST Synth" ST_PRODUCT_VERSION="${PROJECT_VERSION}")
target_compile_definitions(stsynth_base ${scope} ${defs})
target_include_directories(stsynth_base ${scope} "$<TARGET_PROPERTY:st::st_shell,INTERFACE_INCLUDE_DIRECTORIES>" "$<TARGET_PROPERTY:juce::juce_core,INTERFACE_INCLUDE_DIRECTORIES>")
target_link_libraries(stsynth_base ${scope} st_shell_resources)
if(APPLE)
    target_link_libraries(stsynth_base ${scope} "-framework AudioToolbox" "-framework Accelerate" "-framework AudioUnit" "-framework AVFoundation" "-framework Cocoa"
        "-framework CoreAudio" "-framework CoreAudioKit" "-framework CoreMIDI" "-framework DiscRecording" "-framework Foundation" "-framework IOKit" "-framework Metal"
        "-framework MetalKit" "-framework QuartzCore" "-framework Security" "-framework WebKit" "-framework CoreServices")
endif()

add_executable(StSynthPluginTests)
file(GLOB_RECURSE STSYNTH_ALL CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../Source/*.cpp" "${CMAKE_CURRENT_LIST_DIR}/../Source/*.h")
file(GLOB STSYNTH_TESTS CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/*.cpp" "${CMAKE_CURRENT_LIST_DIR}/*.h")
list(FILTER STSYNTH_TESTS EXCLUDE REGEX "base\\.cpp$")
target_sources(StSynthPluginTests PRIVATE ${STSYNTH_ALL} ${STSYNTH_TESTS})
target_compile_features(StSynthPluginTests PRIVATE cxx_std_20)
target_include_directories(StSynthPluginTests PRIVATE "${CMAKE_CURRENT_LIST_DIR}/../Source")
target_link_libraries(StSynthPluginTests PRIVATE stsynth_base juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
