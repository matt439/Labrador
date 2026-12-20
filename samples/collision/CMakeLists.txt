# One sample and two entry points: main.cpp is wWinMain, with the smoke test
# and the capture, and main_web.cpp is a browser's main. The arena, its bodies
# and the state are the same files, and CollisionSampleTests links the arena
# in every build.
add_library(CollisionExample STATIC body.cpp arena.cpp entry_marker.cpp pads.cpp
    "${CMAKE_CURRENT_SOURCE_DIR}/../components/shape_outline.cpp")
target_link_libraries(CollisionExample PUBLIC LabradorEngine labrador_settings)

if(EMSCRIPTEN)
    add_executable(CollisionSample main_web.cpp collision_state.cpp)
    target_link_libraries(CollisionSample PRIVATE CollisionExample labrador_settings)

    # A page, its loader and the module, as LineSweeper's are. The content is
    # the two things the Windows build copies beside its executable,
    # embedded at the same relative paths, so the one manifest serves both.
    set_target_properties(CollisionSample PROPERTIES SUFFIX ".html")
    target_link_options(CollisionSample PRIVATE
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json@/manifest.json"
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts@/fonts"
        "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        -sENVIRONMENT=web
    )
    # Neither the page nor the content is a source, so a change to either
    # relinks only because it is named here.
    set_property(TARGET CollisionSample APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts/jetbrains_mono_bold_16.spritefont"
    )
else()
    if(WIN32)
        # The template's DPI awareness declaration (samples/minimal/dpi_aware.manifest).
        add_executable(CollisionSample WIN32 main.cpp collision_state.cpp
            "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/dpi_aware.manifest")
        target_link_libraries(CollisionSample PRIVATE CollisionExample labrador_settings shell32)
        # The capture writes its PNG through WIC, which is Windows', and reads back
        # a device, which the null renderer does not have.
        if(NOT LABRADOR_RENDER_BACKEND STREQUAL "null")
            target_sources(CollisionSample PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/../../tools/linesweeper_capture/png_file.cpp")
            target_compile_definitions(CollisionSample PRIVATE COLLISION_SAMPLE_CAPTURE)
            target_link_libraries(CollisionSample PRIVATE windowscodecs)
        endif()
    else()
        add_executable(CollisionSample main.cpp collision_state.cpp)
        target_link_libraries(CollisionSample PRIVATE CollisionExample labrador_settings)
    endif()

    # Reuse the minimal sample's font; the output is self-contained. The white
    # texel every shape is drawn from is the engine's own (white_texture_name).
    add_custom_target(collision_content ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
            "$<TARGET_FILE_DIR:CollisionSample>/manifest.json"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts"
            "$<TARGET_FILE_DIR:CollisionSample>/fonts"
        VERBATIM
    )
    add_dependencies(CollisionSample collision_content)

    # The smoke test: the scripted route, hidden, checked and out (main.cpp,
    # CollisionState::verify_smoke_test). Like the template's
    # MinimalSmokeTests it needs the selected renderer's device, none under
    # null, and its content is what the target above copies. The timeout is
    # for a loop that never draws.
    add_test(NAME CollisionSmokeTests COMMAND CollisionSample --smoke-test)
    set_tests_properties(CollisionSmokeTests PROPERTIES TIMEOUT 60)
endif()

labrador_find_package(doctest)
add_executable(CollisionSampleTests arena_tests.cpp pads_tests.cpp)
if(LABRADOR_RENDER_BACKEND STREQUAL "null")
    target_sources(CollisionSampleTests PRIVATE null/entry_marker_draw_tests.cpp)
endif()
target_link_libraries(CollisionSampleTests PRIVATE
    CollisionExample doctest::doctest labrador_settings)
if(NOT EMSCRIPTEN AND LABRADOR_RENDER_BACKEND STREQUAL "null"
    AND LABRADOR_AUDIO_BACKEND STREQUAL "null")
    target_sources(CollisionSampleTests PRIVATE outlines_state_tests.cpp collision_state.cpp)
    add_dependencies(CollisionSampleTests collision_content)
endif()
# Under Node, as every other browser-build test runs. The root's link options
# for that are set after this folder is added, because the page above must not
# take them, so the test names the one it needs: it reads no files.
if(EMSCRIPTEN)
    target_link_options(CollisionSampleTests PRIVATE -sENVIRONMENT=node)
endif()
add_test(NAME CollisionSampleTests COMMAND CollisionSampleTests)
set_tests_properties(CollisionSampleTests PROPERTIES TIMEOUT 60)
