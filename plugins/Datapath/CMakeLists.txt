# ----------------------------------------------------------------------------
#  DATAPATH-8: sound mangling / configurable delay with a vintage
#  front-panel interface (PDP-8/e, Altair and IMSAI 8080 inspired).
#
#  Rev A: input filter -> [core slot] -> output filter
# ----------------------------------------------------------------------------
juce_add_plugin(Datapath
    VERSION                  0.1.0
    COMPANY_NAME             "jbenward"
    PRODUCT_NAME             "Datapath-8"
    PLUGIN_MANUFACTURER_CODE Jbwd
    PLUGIN_CODE              Dp08          # different from First Gain's code
    FORMATS                  VST3 Standalone
    IS_SYNTH                 FALSE
    NEEDS_MIDI_INPUT         FALSE
    NEEDS_MIDI_OUTPUT        FALSE
    VST3_CATEGORIES          Fx Filter Delay
    COPY_PLUGIN_AFTER_BUILD  FALSE
)

juce_generate_juce_header(Datapath)

target_sources(Datapath PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(Datapath PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Datapath
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ----------------------------------------------------------------------------
#  Automated DSP tests: a small console program, run with `ctest`.
# ----------------------------------------------------------------------------
juce_add_console_app(DatapathTests PRODUCT_NAME "DatapathTests")
juce_generate_juce_header(DatapathTests)
target_sources(DatapathTests PRIVATE Tests/FilterTests.cpp)
target_compile_definitions(DatapathTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(DatapathTests
    PRIVATE juce::juce_dsp juce::juce_events
    PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
add_test(NAME DatapathFilterTests COMMAND DatapathTests)
