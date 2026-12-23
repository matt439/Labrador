# No find_package for SDL3 here. No public engine header names an SDL_ type,
# SDL3 is PRIVATE on LabradorEngine, and nothing in this folder includes an
# audio API's header, so a headless test of the audio module compiles no
# platform header.
labrador_add_test_suite(AudioTests
    SOURCES
        audio_resources_tests.cpp
        music_stream_tests.cpp
        ogg_vorbis_tests.cpp
        sound_bank_tests.cpp
        wave_tables_tests.cpp
        wave_data_tests.cpp
        wav_file_tests.cpp
        xwb_file_tests.cpp
    LINKS LabradorEngine
)

# Allocation-failure injection uses the native Debug DLL CRT, or the ASan
# test allocator in that opt-in build, and adds cases to this suite. Its null
# fixture creates no platform audio API device.
if(MSVC AND NOT EMSCRIPTEN)
    target_sources(AudioTests PRIVATE
        "$<$<CONFIG:Debug>:${CMAKE_CURRENT_SOURCE_DIR}/audio_resources_failure_tests.cpp>"
    )
endif()

# The banks xwb_file_tests.cpp reads, beside the executable, and the WAVs it
# holds their samples to. ctest runs from this directory and the cases load
# "./content/" relative to it, which under Node is the same directory through
# NODERAWFS. tones.xwb and its three sources are the audio sample's, copied
# rather than referred to, so the test reads exactly what that sample ships;
# ping_adpcm.xwb and loop_region.xwb are this folder's own, and
# make_adpcm_bank.py and make_loop_bank.py beside them say how each was made.
# loop_region.xwb is the one bank here whose wave carries a loop region, which
# webaudio/webaudio_tests.cpp follows to the source node. One target, for the
# reason tests/render/CMakeLists.txt gives for its own content.
add_custom_target(audio_test_content ALL)
add_custom_command(TARGET audio_test_content POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory
        "$<TARGET_FILE_DIR:AudioTests>/content"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/content/ping_adpcm.xwb"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/loop_region.xwb"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/tone.ogg"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/tone_24k.ogg"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/tone_44k.ogg"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/tone_96k.ogg"
        "${PROJECT_SOURCE_DIR}/samples/audio/content/sounds/tones.xwb"
        "${PROJECT_SOURCE_DIR}/samples/audio/source/ping.wav"
        "${PROJECT_SOURCE_DIR}/samples/audio/source/chime.wav"
        "${PROJECT_SOURCE_DIR}/samples/audio/source/drone.wav"
        "$<TARGET_FILE_DIR:AudioTests>/content"
    VERBATIM
)
add_dependencies(AudioTests audio_test_content)

# The null backend's own tests, in the one configuration that has it.
#
# The same rule tests/render/CMakeLists.txt states for its own null_tests.cpp,
# and for the same reason: a backend is chosen at build time, so a test that
# names one only compiles when that one is built. The private definition also
# gates the null fixture in the Debug allocation-failure cases above.
#
# It is where SoundBank's effect verbs say what they did, and where the level
# clamp is read back off the numbers that reached the device.
if(LABRADOR_AUDIO_BACKEND STREQUAL "null")
    target_sources(AudioTests PRIVATE
        null/null_tests.cpp
        null/memory_bank_tests.cpp
        null/sound_group_tests.cpp)
    target_compile_definitions(AudioTests PRIVATE LABRADOR_TEST_NULL_AUDIO)
endif()

# Deterministic software mixer, retry policy, and AudioDevice bank-loading
# checks (engine/audio/sdl3/mixer.h, device_recovery.h).
if(LABRADOR_AUDIO_BACKEND STREQUAL "sdl3")
    target_sources(AudioTests PRIVATE sdl3/sdl_mixer_tests.cpp)
endif()

# The Web Audio backend's, by the same rule. It is a browser build's, whose
# tests run under Node with no Web Audio, so these are what that backend answers
# without making a sound; webaudio_tests.cpp says what is left for a page.
if(LABRADOR_AUDIO_BACKEND STREQUAL "webaudio")
    target_sources(AudioTests PRIVATE
        webaudio/webaudio_test_harness.cpp
        webaudio/webaudio_tests.cpp
        webaudio/webaudio_stream_tests.cpp)
endif()
