cmake_minimum_required(VERSION 3.22)

project(GarageLights VERSION 1.1.0 LANGUAGES C CXX)

enable_testing()

option(GARAGE_LIGHTS_BUILD_TESTS "Build the Garage Lights unit tests" OFF)

# JUCE 9.0.6 is pinned as a submodule in third_party/JUCE.
add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(GarageLights
    COMPANY_NAME            "Saling To Mars"
    PLUGIN_MANUFACTURER_CODE Slng
    PLUGIN_CODE             GrLt
    BUNDLE_ID               com.salingtomars.garageLights
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "Garage Lights"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         "Fx"
)

target_compile_features(GarageLights PRIVATE cxx_std_20)

juce_add_binary_data(GarageLightsBinaryData
    SOURCES
        Resources/airman.ttf
)

target_sources(GarageLights
    PRIVATE
        PluginProcessor.cpp
        PluginEditor.cpp
        PatchData.cpp
        PatchEditor.cpp
        ColourEditorDialog.cpp
        ChannelStrip.cpp
        FixtureBox.cpp
        FixtureCanvas.cpp
        UsbDmxPro.h
        DmxMix.h
        ParameterNames.h
        ColourUtils.h
        GuiParams.h
        PluginProcessor.h
        PluginEditor.h
        PatchData.h
        PatchEditor.h
        ColourEditorDialog.h
        ChannelStrip.h
        FixtureBox.h
        FixtureCanvas.h
)

target_compile_definitions(GarageLights
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        # Keep the legacy VST2 untouched: the VST3 should not silently replace it.
        JUCE_VST3_CAN_REPLACE_VST2=0
)

if(WIN32)
    # Link the bundled FTDI D2XX import library without an absolute developer path.
    target_link_libraries(GarageLights PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx.lib")

    # The host loads the plugin DLL, so the FTDI DLL must be discoverable next to it.
    # GarageLights itself is the shared-code target; the VST3 and Standalone targets
    # produce the loadable binaries, so copy the runtime next to each of them.
    foreach(plugin_target GarageLights GarageLights_VST3 GarageLights_Standalone)
        if(TARGET ${plugin_target})
            add_custom_command(TARGET ${plugin_target} POST_BUILD
                COMMAND ${CMAKE_COMMAND} -E copy_if_different
                        "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx64.dll"
                        "$<TARGET_FILE_DIR:${plugin_target}>"
                COMMENT "Copying ftd2xx64.dll next to ${plugin_target}"
            )
        endif()
    endforeach()
endif()

target_link_libraries(GarageLights
    PRIVATE
        GarageLightsBinaryData
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(GARAGE_LIGHTS_BUILD_TESTS)
    juce_add_console_app(GarageLightsTests
        PRODUCT_NAME "Garage Lights Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(GarageLightsTests
        PRIVATE
            Tests/PatchDataTests.cpp
            PatchData.cpp
    )

    target_compile_definitions(GarageLightsTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(GarageLightsTests
        PRIVATE
            juce::juce_core
            juce::juce_data_structures
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME PatchDataTests COMMAND GarageLightsTests)

    juce_add_console_app(GarageLightsDmxMixTests
        PRODUCT_NAME "Garage Lights DMX Mix Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(GarageLightsDmxMixTests
        PRIVATE
            Tests/DmxMixTests.cpp
    )

    target_compile_definitions(GarageLightsDmxMixTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(GarageLightsDmxMixTests
        PRIVATE
            juce::juce_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME DmxMixTests COMMAND GarageLightsDmxMixTests)
endif()
