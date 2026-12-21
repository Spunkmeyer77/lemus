# Oberheim Matrix-1000: the processor board running the real firmware (OS 1.11), the six CEM3396
# voices, the CV path and the output section (core/, no JUCE); the driver and editor
# (matrix1000.cpp, plugin/); the tools.

set(MATRIX1000_DIR ${CMAKE_CURRENT_LIST_DIR})
set(MATRIX1000_ROM_DIR ${LEMUS_PRIVATE_DIR}/roms/matrix1000)
include(${MATRIX1000_DIR}/tools/cmake/core.cmake)

# The editor's fonts: the bar's IBM Plex Mono, the legends' Liberation Sans Bold (fonts/, OFL); and
# docs/panel.json, the panel it draws.
juce_add_binary_data(lemus_matrix1000_fonts HEADER_NAME Matrix1000Fonts.h NAMESPACE Matrix1000Fonts SOURCES
  ${LEMUS_FONTS_DIR}/IBMPlexMono-Regular.ttf
  ${LEMUS_FONTS_DIR}/IBMPlexMono-Medium.ttf
  ${LEMUS_FONTS_DIR}/IBMPlexMono-SemiBold.ttf
  ${MATRIX1000_DIR}/fonts/LiberationSans-Bold.ttf
)
juce_add_binary_data(lemus_matrix1000_panel HEADER_NAME Matrix1000Panel.h NAMESPACE Matrix1000Panel SOURCES ${MATRIX1000_DIR}/docs/panel.json
  ${MATRIX1000_DIR}/brand/tl_icon_white.svg ${MATRIX1000_DIR}/brand/tl_wordmark_white.svg)

set(MATRIX1000_PLUGIN_SOURCES
  ${MATRIX1000_DIR}/plugin/PluginProcessor.cpp
  ${MATRIX1000_DIR}/plugin/PluginEditor.cpp
  ${MATRIX1000_DIR}/plugin/HardwareView.cpp
  ${MATRIX1000_DIR}/plugin/Fonts.cpp
  ${MATRIX1000_DIR}/plugin/EditorPanel.cpp
  ${MATRIX1000_DIR}/plugin/Presets.cpp
  ${MATRIX1000_DIR}/plugin/PresetsPage.cpp
)
set(MATRIX1000_PLUGIN_INCLUDES ${MATRIX1000_DIR}/plugin ${LEMUS_ROOT_DIR} ${LEMUS_MACHINES_DIR})
set_source_files_properties(${MATRIX1000_PLUGIN_SOURCES} PROPERTIES INCLUDE_DIRECTORIES "${MATRIX1000_PLUGIN_INCLUDES}")

lemus_machine(matrix1000 instrument)
# Transistor Labs fork: UNIT 1000, the ob-poly-1000 engine with a full editor. Its own company,
# manufacturer code, bundle ID and plugin code, so it installs beside Lemus's ob-poly-1000.
lemus_plugin(matrix1000 NAME "UNIT 1000" CODE Ut1k VERSION 1.1.1 STANDALONE MIDI_OUT
  COMPANY "Transistor Labs" MANUFACTURER Trlb BUNDLE "com.transistorlabs.unit1000"
  DESCRIPTION "Oberheim Matrix-1000 emulation (Lemus ob-poly-1000 engine) with a full parameter editor. Not affiliated with Oberheim.")
# The editor panel shows the plugin's version (the same in the plugin and the tools).
set_property(SOURCE ${MATRIX1000_DIR}/plugin/EditorPanel.cpp APPEND PROPERTY COMPILE_DEFINITIONS
  MATRIX_EDITOR_VERSION="${LEMUS_PLUGIN_matrix1000_VERSION}")
function(lemus_add_matrix1000 target)
  target_sources(${target} PRIVATE ${MATRIX1000_DIR}/matrix1000.cpp ${MATRIX1000_PLUGIN_SOURCES})
  target_link_libraries(${target} PRIVATE lemus_matrix1000core lemus_matrix1000_fonts lemus_matrix1000_panel)
endfunction()

# The firmware headless: boots, presses keys, prints the display and what reaches the voices (tools/fwrun).
add_executable(matrix1000fw ${MATRIX1000_DIR}/tools/fwrun/main.cpp)
target_link_libraries(matrix1000fw PRIVATE lemus_matrix1000core)
target_compile_definitions(matrix1000fw PRIVATE MATRIX1000_ROM_DIR="${MATRIX1000_ROM_DIR}")

# Renders a scripted performance headless (tools/render).
add_executable(matrix1000render ${MATRIX1000_DIR}/tools/render/main.cpp)
target_link_libraries(matrix1000render PRIVATE lemus_matrix1000core)
target_compile_definitions(matrix1000render PRIVATE MATRIX1000_ROM_DIR="${MATRIX1000_ROM_DIR}")

# Headless test of the machine's processor (tools/plugintest; --panel <dir> renders the editor too).
juce_add_console_app(matrix1000plugintest PRODUCT_NAME "matrix1000plugintest")
target_sources(matrix1000plugintest PRIVATE ${MATRIX1000_DIR}/tools/plugintest/main.cpp ${MATRIX1000_PLUGIN_SOURCES})
target_include_directories(matrix1000plugintest PRIVATE ${MATRIX1000_PLUGIN_INCLUDES})
target_compile_definitions(matrix1000plugintest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 MATRIX1000_ROM_DIR="${MATRIX1000_ROM_DIR}")
target_link_libraries(matrix1000plugintest PRIVATE lemus_matrix1000core lemus_matrix1000_fonts lemus_matrix1000_panel
  juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)

# The workloads: cost, golden renders, checks against them (tools/bench).
add_executable(matrix1000bench ${MATRIX1000_DIR}/tools/bench/main.cpp)
target_link_libraries(matrix1000bench PRIVATE lemus_matrix1000core)
target_compile_definitions(matrix1000bench PRIVATE MATRIX1000_ROM_DIR="${MATRIX1000_ROM_DIR}")

# The controls' extremes: unconverged solves, non-finite or out-of-bounds output, highs where the
# filter is shut (tools/corners).
add_executable(matrix1000corners ${MATRIX1000_DIR}/tools/corners/main.cpp)
target_link_libraries(matrix1000corners PRIVATE lemus_matrix1000core)
target_compile_definitions(matrix1000corners PRIVATE MATRIX1000_ROM_DIR="${MATRIX1000_ROM_DIR}")

# The model's blocks alone, held against ngspice by tools/spice/suite.py.
add_executable(matrix1000circuitrun ${MATRIX1000_DIR}/tools/circuitrun/main.cpp)
target_link_libraries(matrix1000circuitrun PRIVATE lemus_matrix1000core)
