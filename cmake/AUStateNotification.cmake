# JUCE 8.0.6's AUv2 wrapper updates ClassInfo for other processor changes but
# ignores a standalone nonParameterStateChanged flag. Use that same native
# notification path without announcing a preset change or a new parameter list.
function(reborn_enable_au_state_notification)
    get_target_property(sources juce_audio_plugin_client_AU INTERFACE_SOURCES)
    set(wrapper "${sources}")
    list(FILTER wrapper INCLUDE REGEX "/juce_audio_plugin_client_AU_1[.]mm$")
    file(READ "${wrapper}" code)
    if(code MATCHES "details[.]nonParameterStateChanged")
        return()
    endif()

    set(prefix "void update (const ChangeDetails& details)\n        {\n            ")
    set(change "constexpr int classInfoChangedFlag = 1 << 3;\n            int flags = details.nonParameterStateChanged ? classInfoChangedFlag : 0;")
    string(REPLACE "${prefix}int flags = 0;" "${prefix}${change}" patched "${code}")
    if(patched STREQUAL code)
        message(FATAL_ERROR "Could not locate JUCE's AUv2 processor-change flags")
    endif()
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${wrapper}")
    set(local "${CMAKE_CURRENT_BINARY_DIR}/au-wrapper/juce_audio_plugin_client_AU_1.mm")
    file(GENERATE OUTPUT "${local}" CONTENT "${patched}")

    # Keep the original module checkout intact, including caller-supplied JUCE.
    # Only the Reborn AU target compiles the replacement.
    list(REMOVE_ITEM sources "${wrapper}")
    list(APPEND sources "$<IF:$<STREQUAL:$<TARGET_PROPERTY:NAME>,Reborn_AU>,${local},${wrapper}>")
    set_property(TARGET juce_audio_plugin_client_AU PROPERTY INTERFACE_SOURCES "${sources}")
endfunction()
