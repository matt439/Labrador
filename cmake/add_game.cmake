# Consumer helper for declaring a Labrador game executable across native
# Windows, Linux, macOS, and Emscripten (WebGL2) builds without duplicating
# per-platform boilerplate. INSTALL_RELEASE is supported on Windows only.
#
# Usage:
#   labrador_add_game(<target>
#       SOURCES <file>...
#       NATIVE_MAIN <file>
#       [WEB_MAIN <file>]
#       [WEB_SHELL <html-file>]
#       [DPI_MANIFEST <manifest-file>]
#       [CONTENT_DIR <dir>]
#       [CONTENT_DEPENDS <file>...]
#       [LIBRARIES <lib>...]
#       [INCLUDE_DIRS <dir>...]
#       [SMOKE_TEST]
#       [INSTALL_RELEASE]
#   )
#
# If WEB_MAIN is omitted on Emscripten, NATIVE_MAIN is used (for games sharing
# a single main.cpp through engine/app/run_app.h).

function(labrador_add_game target_name)
    cmake_parse_arguments(
        ARG
        "SMOKE_TEST;INSTALL_RELEASE"
        "NATIVE_MAIN;WEB_MAIN;WEB_SHELL;DPI_MANIFEST;CONTENT_DIR"
        "SOURCES;CONTENT_DEPENDS;LIBRARIES;INCLUDE_DIRS"
        ${ARGN}
    )

    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "labrador_add_game(${target_name}): unrecognised arguments: ${ARG_UNPARSED_ARGUMENTS}")
    endif()

    if(ARG_INSTALL_RELEASE AND NOT WIN32)
        message(FATAL_ERROR
            "labrador_add_game(${target_name}): INSTALL_RELEASE is supported on Windows builds only.")
    endif()

    if(EMSCRIPTEN)
        set(entry_source "${ARG_WEB_MAIN}")
        if("${entry_source}" STREQUAL "")
            set(entry_source "${ARG_NATIVE_MAIN}")
        endif()
        if("${entry_source}" STREQUAL "")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): WEB_MAIN or NATIVE_MAIN is required.")
        endif()

        add_executable(${target_name} "${entry_source}" ${ARG_SOURCES})
        target_link_libraries(${target_name} PRIVATE
            LabradorEngine
            labrador_settings
            ${ARG_LIBRARIES}
        )
        if(ARG_INCLUDE_DIRS)
            target_include_directories(${target_name} PRIVATE ${ARG_INCLUDE_DIRS})
        endif()

        set_target_properties(${target_name} PROPERTIES SUFFIX ".html")
        target_link_options(${target_name} PRIVATE -sENVIRONMENT=web)

        if(NOT "${ARG_WEB_SHELL}" STREQUAL "")
            get_filename_component(web_shell_abs "${ARG_WEB_SHELL}" ABSOLUTE
                BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
            if(web_shell_abs MATCHES "\"")
                message(FATAL_ERROR
                    "labrador_add_game(${target_name}): WEB_SHELL path must not contain quotes: ${web_shell_abs}")
            endif()
            target_link_options(${target_name} PRIVATE
                "SHELL:--shell-file \"${web_shell_abs}\"")
            set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS
                "${web_shell_abs}")
        endif()

        if(NOT "${ARG_CONTENT_DIR}" STREQUAL "")
            get_filename_component(content_dir_abs "${ARG_CONTENT_DIR}" ABSOLUTE
                BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
            if(content_dir_abs MATCHES "\"")
                message(FATAL_ERROR
                    "labrador_add_game(${target_name}): CONTENT_DIR path must not contain quotes: ${content_dir_abs}")
            endif()
            target_link_options(${target_name} PRIVATE
                "SHELL:--embed-file \"${content_dir_abs}@/\"")
            foreach(dep IN LISTS ARG_CONTENT_DEPENDS)
                get_filename_component(dep_abs "${dep}" ABSOLUTE
                    BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
                set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS
                    "${dep_abs}")
            endforeach()
        endif()
        return()
    endif()

    if("${ARG_NATIVE_MAIN}" STREQUAL "")
        message(FATAL_ERROR
            "labrador_add_game(${target_name}): NATIVE_MAIN is required.")
    endif()

    set(native_extra_sources "")
    if(WIN32 AND NOT "${ARG_DPI_MANIFEST}" STREQUAL "")
        list(APPEND native_extra_sources "${ARG_DPI_MANIFEST}")
    endif()

    if(WIN32)
        add_executable(${target_name} WIN32
            "${ARG_NATIVE_MAIN}"
            ${ARG_SOURCES}
            ${native_extra_sources}
        )
    else()
        add_executable(${target_name}
            "${ARG_NATIVE_MAIN}"
            ${ARG_SOURCES}
            ${native_extra_sources}
        )
    endif()
    target_link_libraries(${target_name} PRIVATE
        LabradorEngine
        labrador_settings
        ${ARG_LIBRARIES}
    )
    if(ARG_INCLUDE_DIRS)
        target_include_directories(${target_name} PRIVATE ${ARG_INCLUDE_DIRS})
    endif()

    if(NOT "${ARG_CONTENT_DIR}" STREQUAL "")
        get_filename_component(content_dir_abs "${ARG_CONTENT_DIR}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        set(content_target "${target_name}_content")
        add_custom_target(${content_target} ALL
            COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                "${content_dir_abs}"
                "$<TARGET_FILE_DIR:${target_name}>"
            COMMENT "Copying ${target_name} content beside executable"
            VERBATIM
        )
        add_dependencies(${target_name} ${content_target})
    endif()

    if(ARG_SMOKE_TEST)
        add_test(NAME ${target_name}SmokeTests COMMAND ${target_name} --smoke-test)
        set_tests_properties(${target_name}SmokeTests PROPERTIES TIMEOUT 60)
    endif()

    if(ARG_INSTALL_RELEASE)
        install(CODE [[
            if(NOT "${CMAKE_INSTALL_CONFIG_NAME}" STREQUAL "Release")
                message(FATAL_ERROR "Install the Release build (got '${CMAKE_INSTALL_CONFIG_NAME}').")
            endif()
        ]])
        install(TARGETS ${target_name} RUNTIME DESTINATION .)
        install(FILES $<TARGET_RUNTIME_DLLS:${target_name}> DESTINATION .)
        set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
        include(InstallRequiredSystemLibraries)
        install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION .)
        if(NOT "${ARG_CONTENT_DIR}" STREQUAL "")
            get_filename_component(content_dir_abs "${ARG_CONTENT_DIR}" ABSOLUTE
                BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
            install(DIRECTORY "${content_dir_abs}/" DESTINATION .)
        endif()
        get_target_property(labrador_engine_dir LabradorEngine SOURCE_DIR)
        install(FILES "${labrador_engine_dir}/../LICENSE"
            DESTINATION notices RENAME Labrador.txt)
        install(FILES "${labrador_engine_dir}/../NOTICE"
            DESTINATION notices RENAME Labrador-NOTICE.txt)
        install(FILES "${labrador_engine_dir}/../external/rapidjson/license.txt"
            DESTINATION notices RENAME rapidjson.txt)
        get_target_property(labrador_engine_libs LabradorEngine LINK_LIBRARIES)
        set(sdl3_copyright "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/sdl3/copyright")
        if(labrador_engine_libs MATCHES "SDL3::SDL3")
            if(NOT EXISTS "${sdl3_copyright}")
                message(FATAL_ERROR
                    "labrador_add_game(${target_name}): SDL3 is linked but ${sdl3_copyright} was not found.")
            endif()
            install(FILES "${sdl3_copyright}"
                DESTINATION notices RENAME SDL3.txt)
        endif()
        set(stb_copyright "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/stb/copyright")
        if(NOT EXISTS "${stb_copyright}")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): stb is linked but ${stb_copyright} was not found.")
        endif()
        install(FILES "${stb_copyright}"
            DESTINATION notices RENAME stb.txt)
        set(lodepng_copyright "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/lodepng/copyright")
        if(NOT EXISTS "${lodepng_copyright}")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): lodepng is linked but ${lodepng_copyright} was not found.")
        endif()
        install(FILES "${lodepng_copyright}"
            DESTINATION notices RENAME lodepng.txt)
    endif()
endfunction()
