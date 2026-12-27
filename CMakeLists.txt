cmake_minimum_required(VERSION 3.22)

project(EnveLight VERSION 2.0.0 LANGUAGES C CXX)

enable_testing()

option(ENVELIGHT_BUILD_TESTS "Build the EnveLight unit tests" OFF)

# JUCE 9.0.6 is pinned as a submodule in third_party/JUCE.
add_subdirectory(third_party/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(EnveLight
    COMPANY_NAME            "airman"
    PLUGIN_MANUFACTURER_CODE Airm
    PLUGIN_CODE             EvLt
    BUNDLE_ID               com.airman.envelight
    FORMATS                 VST3 Standalone
    PRODUCT_NAME            "EnveLight"
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES         "Fx"
)

target_compile_features(EnveLight PRIVATE cxx_std_20)

juce_add_binary_data(EnveLightBinaryData
    SOURCES
        Resources/airman.ttf
)

target_sources(EnveLight
    PRIVATE
        PluginProcessor.cpp
        PluginEditor.cpp
        PatchData.cpp
        PatchEditor.cpp
        ColourEditorDialog.cpp
        DeviceSelectionDialog.cpp
        ChannelStrip.cpp
        FixtureBox.cpp
        FixtureCanvas.cpp
        UsbDmxPro.h
        DmxMix.h
        ConnectionPolicy.h
        GroupSlotMap.h
        ParameterNames.h
        ColourUtils.h
        GuiParams.h
        PluginProcessor.h
        PluginEditor.h
        PatchData.h
        PatchEditor.h
        ColourEditorDialog.h
        DeviceSelectionDialog.h
        ChannelStrip.h
        FixtureBox.h
        FixtureCanvas.h
)

target_compile_definitions(EnveLight
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        # Keep the legacy VST2 untouched: the VST3 should not silently replace it.
        JUCE_VST3_CAN_REPLACE_VST2=0
)

if(WIN32)
    # Link the bundled FTDI D2XX import library without an absolute developer path.
    target_link_libraries(EnveLight PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/ftd2xx.lib")

    # The host loads the plugin DLL, so the FTDI DLL must be discoverable next to it.
    # EnveLight itself is the shared-code target; the VST3 and Standalone targets
    # produce the loadable binaries, so copy the runtime next to each of them.
    foreach(plugin_target EnveLight EnveLight_VST3 EnveLight_Standalone)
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

# Ship the demo patch alongside the release binaries so it can be included in the
# download ZIP.
add_custom_command(TARGET EnveLight POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/Resources/envelight-demo-patch.json"
            "$<TARGET_FILE_DIR:EnveLight>"
    COMMENT "Copying demo patch next to EnveLight artefacts"
)

target_link_libraries(EnveLight
    PRIVATE
        EnveLightBinaryData
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(ENVELIGHT_BUILD_TESTS)
    juce_add_console_app(EnveLightTests
        PRODUCT_NAME "EnveLight Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(EnveLightTests
        PRIVATE
            Tests/PatchDataTests.cpp
            PatchData.cpp
    )

    target_compile_definitions(EnveLightTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(EnveLightTests
        PRIVATE
            juce::juce_core
            juce::juce_data_structures
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME PatchDataTests COMMAND EnveLightTests)

    juce_add_console_app(EnveLightDmxMixTests
        PRODUCT_NAME "EnveLight DMX Mix Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(EnveLightDmxMixTests
        PRIVATE
            Tests/DmxMixTests.cpp
    )

    target_compile_definitions(EnveLightDmxMixTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(EnveLightDmxMixTests
        PRIVATE
            juce::juce_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME DmxMixTests COMMAND EnveLightDmxMixTests)

    juce_add_console_app(EnveLightStatePolicyTests
        PRODUCT_NAME "EnveLight State Policy Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(EnveLightStatePolicyTests
        PRIVATE
            Tests/StatePolicyTests.cpp
    )

    target_compile_definitions(EnveLightStatePolicyTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(EnveLightStatePolicyTests
        PRIVATE
            juce::juce_core
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME StatePolicyTests COMMAND EnveLightStatePolicyTests)

    juce_add_console_app(EnveLightParameterNameTests
        PRODUCT_NAME "EnveLight Parameter Name Tests"
        NEEDS_WEB_BROWSER FALSE
        NEEDS_CURL FALSE
    )

    target_sources(EnveLightParameterNameTests
        PRIVATE
            Tests/ParameterNameTests.cpp
            PatchData.cpp
    )

    target_compile_definitions(EnveLightParameterNameTests
        PRIVATE
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
    )

    target_link_libraries(EnveLightParameterNameTests
        PRIVATE
            juce::juce_core
            juce::juce_data_structures
            juce::juce_audio_processors
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags
    )

    add_test(NAME ParameterNameTests COMMAND EnveLightParameterNameTests)
endif()
