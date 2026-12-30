if(FUGUE_JUCE_DIR)
  add_subdirectory(${FUGUE_JUCE_DIR} ${CMAKE_BINARY_DIR}/JUCE EXCLUDE_FROM_ALL)
else()
  FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
  FetchContent_MakeAvailable(JUCE)
endif()

set(FUGUE_FORMATS VST3 Standalone)
if(APPLE)
  list(APPEND FUGUE_FORMATS AU)
endif()
juce_add_plugin(FugueForge
  PRODUCT_NAME "FugueForge"
  COMPANY_NAME "FugueForge"
  BUNDLE_ID "local.fugueforge.plugin"
  PLUGIN_MANUFACTURER_CODE Fgfr
  PLUGIN_CODE Fug1
  FORMATS ${FUGUE_FORMATS}
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  NEEDS_MIDI_OUTPUT TRUE
  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)

set(FUGUE_PLUGIN_SOURCES Processor.cpp Synth.cpp Style.cpp ThemeRoll.cpp FugueView.cpp ControlStrip.cpp Editor.cpp ClipboardFile.cpp Language.cpp)
if(APPLE)
  list(APPEND FUGUE_PLUGIN_SOURCES ClipboardFile_mac.mm)
endif()
target_sources(FugueForge PRIVATE ${FUGUE_PLUGIN_SOURCES})
target_compile_definitions(FugueForge PUBLIC
  JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_include_directories(FugueForge PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(FugueForge
  PRIVATE juce::juce_audio_utils
  PUBLIC fugue_core juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(FUGUE_BUILD_TESTS)
  # Host-free checks of the processor and the editor; also renders the screenshots for the documentation.
  juce_add_console_app(fugue_plugin_check PRODUCT_NAME "fugue_plugin_check")
  target_sources(fugue_plugin_check PRIVATE ../tests/plugin_check.cpp ${FUGUE_PLUGIN_SOURCES})
  set(FUGUE_CHECKS audio stop record state undo editor language)
  if(WIN32)
    target_sources(fugue_plugin_check PRIVATE ../tests/isolated_clipboard.cpp)
    list(APPEND FUGUE_CHECKS clipboard)
  endif()
  target_include_directories(fugue_plugin_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(fugue_plugin_check PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(fugue_plugin_check PRIVATE fugue_core juce::juce_audio_utils juce::juce_recommended_config_flags)
  foreach(part ${FUGUE_CHECKS})
    add_test(NAME plugin_${part} COMMAND fugue_plugin_check ${part})
  endforeach()
endif()
