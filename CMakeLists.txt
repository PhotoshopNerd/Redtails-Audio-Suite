cmake_minimum_required(VERSION 3.22)
project(RedtailsAudioSuite VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(JUCE)

# Shared header-only core library (UI Theme, LookAndFeel, Visualizers, DSP, FX, MIDI)
add_library(SingleSuiteCore INTERFACE)
target_include_directories(SingleSuiteCore INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/Shared"
)

# Helper function to register a Redtails plugin with zero boilerplate (AU + VST3 only)
function(add_redtails_plugin)
    cmake_parse_arguments(ARG "IS_SYNTH" "TARGET_NAME;PRODUCT_NAME;PLUGIN_CODE" "SOURCES" ${ARGN})

    juce_add_plugin(${ARG_TARGET_NAME}
        COMPANY_NAME "Redtails Audio Lab"
        BUNDLE_ID "com.RedtailsAudioLab.${ARG_TARGET_NAME}"
        PLUGIN_MANUFACTURER_CODE Rtal
        PLUGIN_CODE ${ARG_PLUGIN_CODE}
        FORMATS AU VST3
        PRODUCT_NAME "${ARG_PRODUCT_NAME}"
        IS_SYNTH ${ARG_IS_SYNTH}
        NEEDS_MIDI_INPUT TRUE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
    )

    juce_generate_juce_header(${ARG_TARGET_NAME})

    target_sources(${ARG_TARGET_NAME} PRIVATE ${ARG_SOURCES})

    target_compile_definitions(${ARG_TARGET_NAME}
        PUBLIC
            JUCE_WEB_BROWSER=0
            JUCE_USE_CURL=0
            JUCE_VST3_CAN_REPLACE_VST2=0
            JUCE_VST3_EMULATE_MIDI_CC_WITH_PARAMETERS=0
    )

    if(ARG_IS_SYNTH)
        target_compile_definitions(${ARG_TARGET_NAME}
            PUBLIC
                JUCE_VST3_CAN_REPLACE_EFFECTS=0
        )
    endif()

    target_link_libraries(${ARG_TARGET_NAME}
        PRIVATE
            SingleSuiteCore
            juce::juce_audio_utils
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags
    )
endfunction()

# Phase 1: Modulation & Time-Based Suite
add_subdirectory(Plugins/Redtails-Tremolo)
add_subdirectory(Plugins/Redtails-Vibrato)
add_subdirectory(Plugins/Redtails-Chorus)
add_subdirectory(Plugins/Redtails-Flanger)
add_subdirectory(Plugins/Redtails-Phaser)
add_subdirectory(Plugins/Redtails-Delay)
add_subdirectory(Plugins/Redtails-Echo)

# Phase 2: Dynamics Suite
add_subdirectory(Plugins/Redtails-Gate)
add_subdirectory(Plugins/Redtails-Expander)
add_subdirectory(Plugins/Redtails-Compressor)
add_subdirectory(Plugins/Redtails-Transient)
add_subdirectory(Plugins/Redtails-Limiter)

# Phase 3: Spatial Suite
add_subdirectory(Plugins/Redtails-Reverb)

# Phase 4: Synthesis Suite
add_subdirectory(Plugins/Redtails-Synth)

# Phase 5: Harmonic, Filter, Vocal & Cabinet Suite
add_subdirectory(Plugins/Redtails-Saturator)
add_subdirectory(Plugins/Redtails-Filter)
add_subdirectory(Plugins/Redtails-DeEsser)
add_subdirectory(Plugins/Redtails-Rotary)
