# The panel as pictures, headless (Linux), for checking the look:
#   cmake -S tools/render -B build-render -G Ninja [-DARIA_JUCE_DIR=/path/to/JUCE] && cmake --build build-render
#   build-render/aria_render_artefacts/Release/aria_render <out dir> [preset] [scale]
cmake_minimum_required(VERSION 3.22)
project(AriaRender VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()
set(ARIA_JUCE_DIR "" CACHE PATH "a JUCE checkout (empty: from GitHub)")
if(ARIA_JUCE_DIR)
    add_subdirectory(${ARIA_JUCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.9 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(juce)
endif()
set(R ${CMAKE_CURRENT_SOURCE_DIR}/../..)
juce_add_binary_data(AriaRenderData SOURCES
    ${R}/fonts/FiraSans-SemiBold.ttf ${R}/fonts/FiraSans-Bold.ttf ${R}/fonts/AnonymousPro-Bold.ttf ${R}/res/swtdr34mz-tag.png)
juce_add_console_app(aria_render PRODUCT_NAME "aria_render")
target_sources(aria_render PRIVATE render.cpp ${R}/swtd-remote/SwtdRemote.cpp ${R}/src/PluginProcessor.cpp
    ${R}/src/PluginEditor.cpp ${R}/src/Art.cpp ${R}/dsp/aria.c ${R}/dsp/params.c ${R}/dsp/params_data.c ${R}/dsp/presets.c)
target_include_directories(aria_render PRIVATE ${R}/dsp ${R}/src ${R}/swtd-remote)
target_compile_definitions(aria_render PRIVATE
    JucePlugin_Name="ARIA" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0
    JucePlugin_IsMidiEffect=0 JucePlugin_EditorRequiresKeyboardFocus=0 JucePlugin_VersionString="0.0.0"
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0
    JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0 JUCE_MODAL_LOOPS_PERMITTED=0)
target_link_libraries(aria_render PRIVATE AriaRenderData juce::juce_audio_utils juce::juce_recommended_config_flags)
