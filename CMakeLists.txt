cmake_minimum_required(VERSION 3.26)

# Labrador — a 2D game engine, its samples, its tests and its benchmarks.
# docs/design/ARCHITECTURE.md describes the shape; this file is the whole of
# the top-level build.
include(cmake/version.cmake)
labrador_set_version("${CMAKE_CURRENT_SOURCE_DIR}")
project(Labrador VERSION "${LABRADOR_VERSION}" LANGUAGES CXX)

# Windows builds are 64-bit only. A 32-bit compiler, which the plain Developer
# Command Prompt sets up, would otherwise configure and build without a word,
# and the build folder keeps that compiler: a later build from an x64 prompt
# then fails in the linker with LNK4272 and hundreds of unresolved externals,
# and configuring again does not change the compiler. Stopping here, in the
# engine's file rather than a game's, covers the engine on its own and every
# project that adds it. The browser build is 32-bit and is not WIN32.
if(WIN32 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
    message(FATAL_ERROR
        "Labrador needs the 64-bit compiler, and this build folder has a 32-bit one: "
        "${CMAKE_CXX_COMPILER}. Open the x64 Native Tools Command Prompt, delete the "
        "build folder ${CMAKE_BINARY_DIR} and configure again.")
endif()

include(cmake/settings.cmake)
include(cmake/dependencies.cmake)
include(cmake/sanitizers.cmake)
include(cmake/compile_shaders.cmake)
include(cmake/add_game.cmake)

add_subdirectory(engine)

# A client consuming this as a submodule wants the library and nothing else:
# its ctest should not run the engine's tests, and it should certainly not
# build the engine's samples. Without this guard, adding Labrador as a
# subdirectory would otherwise drag in the sample and test targets and put
# the repository's tests in the client's ctest.
if(PROJECT_IS_TOP_LEVEL)
    enable_testing()

    # Top-level Labrador builds (samples, tests, benchmarks, tools) inherit the
    # engine's strict warning policy; external consumers linking
    # labrador_settings choose their own warning flags (cmake/settings.cmake).
    target_link_libraries(labrador_settings INTERFACE labrador_strict_warnings)

    # The module graph, enforced on every top-level build. External consumers
    # do not edit engine/ and should not pay for or depend on this repo check.
    add_custom_target(check_engine_includes ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DENGINE_DIR=${CMAKE_CURRENT_SOURCE_DIR}/engine"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_engine_includes.cmake"
        COMMENT "Checking that no engine file includes a game header"
        VERBATIM
    )
    add_dependencies(labrador_settings check_engine_includes)

    # Citations from code to a document, enforced. Runs on every build.
    #
    # Top-level only, like check_engine_includes above: this guards the
    # engine's own prose against the engine's own edits.
    # It reads engine/, tests/, samples/, bench/ and tools/, and a consumer
    # compiles engine/ too, but a client that renames nothing and cites
    # nothing should not be handed a build failure for a document or section
    # this repository moved.
    add_custom_target(check_doc_citations ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DREPO_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_doc_citations.cmake"
        COMMENT "Checking that every document a comment cites resolves"
        VERBATIM
    )

    # The same dependency the include check has, inside the same guard, so
    # a targeted build here runs it and a consumer's never sees it.
    add_dependencies(labrador_settings check_doc_citations)

    # The agent brief: AGENTS.md, which CLAUDE.md imports rather than copies,
    # and whose ctest counts are derived from tests/ctest_inventory.json.
    # Top-level only for the same reason: it guards this repository's own
    # records, not a consumer's build. The build asks for one line; a
    # standalone run lists the counts the inventory cannot check.
    add_custom_target(check_agent_brief ALL
        COMMAND "${CMAKE_COMMAND}"
            "-DREPO_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
            -DLIST_NOT_CHECKED=OFF
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/check_agent_brief.cmake"
        COMMENT "Checking that CLAUDE.md imports AGENTS.md and its ctest counts match the inventory"
        VERBATIM
    )
    add_dependencies(labrador_settings check_agent_brief)

    # Every sample, each with a browser entry point beside its wWinMain
    # (docs/port/web.md, section 9 says where each stands). These come before
    # the Node link options below, because each builds a page for a browser
    # rather than a test for Node.
    add_subdirectory(samples/minimal)
    add_subdirectory(samples/collision)
    add_subdirectory(samples/linesweeper)
    add_subdirectory(samples/local_multiplayer)
    add_subdirectory(samples/audio)
    add_subdirectory(samples/components)
    add_subdirectory(bench)

    # Windows only until it has a reason not to be: a capture tool that reads
    # back a device.
    if(WIN32)
        add_subdirectory(tools/linesweeper_capture)
    endif()

    include(cmake/web_page_tests.cmake)
    labrador_configure_web_tests()

    add_subdirectory(tests)

    labrador_register_web_page_tests()
endif()
