# Consumer helper for declaring a Labrador game executable across native
# Windows, Linux, macOS, and Emscripten (WebGL2) builds without duplicating
# per-platform boilerplate.
#
# Usage:
#   labrador_add_game(<target>
#       SOURCES <file>...
#       NATIVE_MAIN <file>
#       [WEB_MAIN <file>]
#       [WEB_SHELL <html-file>]
#       [DPI_MANIFEST <manifest-file>]
#       [ICON_FILE <ico-file>]
#       [CONTENT_DIR <dir>]
#       [WEB_PRELOAD_DIR <dir>]
#       [CONTENT_DEPENDS <file>...]
#       [LIBRARIES <lib>...]
#       [INCLUDE_DIRS <dir>...]
#       [WEB_IDBFS_SAVES]
#       [SMOKE_TEST]
#       [INSTALL_RELEASE]
#   )
#
#   labrador_bundle_web(<target>
#       OUTPUT_DIR <dir>
#       [BUNDLE_TARGET <name>]
#       [REPOSITORY_DIR <dir>]
#       [HAS_PRELOAD_DATA]
#       [EXTRA_FILES <name=path>...]
#       [EXTRA_LICENCES <title=path>...]
#   )
#
# If WEB_MAIN is omitted on Emscripten, NATIVE_MAIN is used (for games sharing
# a single main.cpp through engine/app/run_app.h). INSTALL_RELEASE is a no-op
# on Emscripten; on Windows it copies runtime DLLs and MSVC redist libraries,
# and on Linux/macOS it configures $ORIGIN / @executable_path INSTALL_RPATH.

function(labrador_add_game target_name)
    cmake_parse_arguments(
        ARG
        "SMOKE_TEST;INSTALL_RELEASE;WEB_IDBFS_SAVES"
        "NATIVE_MAIN;WEB_MAIN;WEB_SHELL;DPI_MANIFEST;CONTENT_DIR;WEB_PRELOAD_DIR;ICON_FILE"
        "SOURCES;CONTENT_DEPENDS;LIBRARIES;INCLUDE_DIRS"
        ${ARGN}
    )

    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "labrador_add_game(${target_name}): unrecognised arguments: ${ARG_UNPARSED_ARGUMENTS}")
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

        set(has_web_content FALSE)
        if(NOT "${ARG_CONTENT_DIR}" STREQUAL "")
            get_filename_component(content_dir_abs "${ARG_CONTENT_DIR}" ABSOLUTE
                BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
            if(content_dir_abs MATCHES "\"")
                message(FATAL_ERROR
                    "labrador_add_game(${target_name}): CONTENT_DIR path must not contain quotes: ${content_dir_abs}")
            endif()
            target_link_options(${target_name} PRIVATE
                "SHELL:--embed-file \"${content_dir_abs}@/\"")
            set(has_web_content TRUE)
        endif()

        if(NOT "${ARG_WEB_PRELOAD_DIR}" STREQUAL "")
            get_filename_component(preload_dir_abs "${ARG_WEB_PRELOAD_DIR}" ABSOLUTE
                BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
            if(preload_dir_abs MATCHES "\"")
                message(FATAL_ERROR
                    "labrador_add_game(${target_name}): WEB_PRELOAD_DIR path must not contain quotes: ${preload_dir_abs}")
            endif()
            target_link_options(${target_name} PRIVATE
                "SHELL:--preload-file \"${preload_dir_abs}@/\"")
            set_target_properties(${target_name} PROPERTIES _LABRADOR_HAS_WEB_PRELOAD TRUE)
            set(has_web_content TRUE)
        endif()

        if(has_web_content)
            foreach(dep IN LISTS ARG_CONTENT_DEPENDS)
                get_filename_component(dep_abs "${dep}" ABSOLUTE
                    BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
                set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS
                    "${dep_abs}")
            endforeach()
        endif()

        if(ARG_WEB_IDBFS_SAVES AND NOT LABRADOR_WEB_IDBFS_SAVES)
            get_target_property(labrador_engine_dir LabradorEngine SOURCE_DIR)
            set(labrador_idbfs_dependencies
                "${labrador_engine_dir}/app/web/idbfs_dependencies.js")
            set(labrador_idbfs_mount "${labrador_engine_dir}/app/web/idbfs_mount.js")
            target_link_options(${target_name} PRIVATE
                "-lidbfs.js"
                "--js-library=${labrador_idbfs_dependencies}"
                "--pre-js=${labrador_idbfs_mount}")
            set_property(TARGET ${target_name} APPEND PROPERTY LINK_DEPENDS
                "${labrador_idbfs_dependencies}"
                "${labrador_idbfs_mount}")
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

    if(WIN32 AND NOT "${ARG_ICON_FILE}" STREQUAL "")
        get_filename_component(icon_file_abs "${ARG_ICON_FILE}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
        if(icon_file_abs MATCHES ";")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): ICON_FILE cannot contain a semicolon: ${ARG_ICON_FILE}")
        endif()
        if(NOT EXISTS "${icon_file_abs}" OR IS_DIRECTORY "${icon_file_abs}")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): ICON_FILE does not name an existing .ico file: ${ARG_ICON_FILE}")
        endif()
        get_filename_component(icon_ext "${icon_file_abs}" LAST_EXT)
        string(TOLOWER "${icon_ext}" icon_ext)
        if(NOT icon_ext STREQUAL ".ico")
            message(FATAL_ERROR
                "labrador_add_game(${target_name}): ICON_FILE must name an .ico file: ${ARG_ICON_FILE}")
        endif()
        file(TO_CMAKE_PATH "${icon_file_abs}" icon_file_cmake)
        enable_language(RC)
        set(generated_rc "${CMAKE_CURRENT_BINARY_DIR}/${target_name}_icon.rc")
        set(rc_content "GAME_ICON ICON \"${icon_file_cmake}\"\n")
        set(write_rc TRUE)
        if(EXISTS "${generated_rc}")
            file(READ "${generated_rc}" existing_rc)
            if(existing_rc STREQUAL rc_content)
                set(write_rc FALSE)
            endif()
        endif()
        if(write_rc)
            file(WRITE "${generated_rc}" "${rc_content}")
        endif()
        target_sources(${target_name} PRIVATE "${generated_rc}")
        target_compile_definitions(${target_name} PRIVATE GAME_HAS_ICON_RESOURCE=1)
        set_property(SOURCE "${generated_rc}" APPEND PROPERTY OBJECT_DEPENDS "${icon_file_cmake}")
    endif()

    set(content_dir_abs "")
    if(NOT "${ARG_CONTENT_DIR}" STREQUAL "")
        get_filename_component(content_dir_abs "${ARG_CONTENT_DIR}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
    set(preload_dir_abs "")
    if(NOT "${ARG_WEB_PRELOAD_DIR}" STREQUAL "")
        get_filename_component(preload_dir_abs "${ARG_WEB_PRELOAD_DIR}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()

    if(NOT "${content_dir_abs}" STREQUAL "" OR NOT "${preload_dir_abs}" STREQUAL "")
        set(content_target "${target_name}_content")
        set(copy_commands "")
        if(NOT "${content_dir_abs}" STREQUAL "")
            list(APPEND copy_commands
                COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${content_dir_abs}"
                    "$<TARGET_FILE_DIR:${target_name}>")
        endif()
        if(NOT "${preload_dir_abs}" STREQUAL "" AND NOT "${preload_dir_abs}" STREQUAL "${content_dir_abs}")
            list(APPEND copy_commands
                COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
                    "${preload_dir_abs}"
                    "$<TARGET_FILE_DIR:${target_name}>")
        endif()
        add_custom_target(${content_target} ALL
            ${copy_commands}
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
        if(WIN32)
            install(FILES $<TARGET_RUNTIME_DLLS:${target_name}> DESTINATION .)
            set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
            include(InstallRequiredSystemLibraries)
            install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION .)
        elseif(APPLE)
            set_target_properties(${target_name} PROPERTIES INSTALL_RPATH "@executable_path")
        else()
            set_target_properties(${target_name} PROPERTIES INSTALL_RPATH "$ORIGIN")
        endif()
        if(NOT "${content_dir_abs}" STREQUAL "")
            install(DIRECTORY "${content_dir_abs}/" DESTINATION .)
        endif()
        if(NOT "${preload_dir_abs}" STREQUAL "" AND NOT "${preload_dir_abs}" STREQUAL "${content_dir_abs}")
            install(DIRECTORY "${preload_dir_abs}/" DESTINATION .)
        endif()
        get_target_property(labrador_engine_dir LabradorEngine SOURCE_DIR)
        install(FILES "${labrador_engine_dir}/../LICENSE"
            DESTINATION notices RENAME Labrador.txt)
        install(FILES "${labrador_engine_dir}/../NOTICE"
            DESTINATION notices RENAME Labrador-NOTICE.txt)
        install(FILES "${labrador_engine_dir}/../external/rapidjson/license.txt"
            DESTINATION notices RENAME rapidjson.txt)
        if(NOT "${VCPKG_INSTALLED_DIR}" STREQUAL "")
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
    endif()
endfunction()

function(labrador_bundle_web target_name)
    cmake_parse_arguments(
        ARG
        "HAS_PRELOAD_DATA"
        "OUTPUT_DIR;BUNDLE_TARGET;REPOSITORY_DIR;LODEPNG_LICENCE;STB_LICENCE"
        "EXTRA_FILES;EXTRA_LICENCES"
        ${ARGN}
    )

    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "labrador_bundle_web(${target_name}): unrecognised arguments: ${ARG_UNPARSED_ARGUMENTS}")
    endif()

    if("${ARG_OUTPUT_DIR}" STREQUAL "")
        message(FATAL_ERROR
            "labrador_bundle_web(${target_name}): OUTPUT_DIR is required.")
    endif()

    if(NOT EMSCRIPTEN)
        return()
    endif()

    set(bundle_target "${ARG_BUNDLE_TARGET}")
    if("${bundle_target}" STREQUAL "")
        set(bundle_target "${target_name}_web_dist")
    endif()

    get_filename_component(output_dir_abs "${ARG_OUTPUT_DIR}" ABSOLUTE
        BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

    set(repo_dir_abs "${ARG_REPOSITORY_DIR}")
    if("${repo_dir_abs}" STREQUAL "")
        set(repo_dir_abs "${CMAKE_SOURCE_DIR}")
    else()
        get_filename_component(repo_dir_abs "${repo_dir_abs}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()

    set(node_command "")
    if(CMAKE_CROSSCOMPILING_EMULATOR)
        set(node_command ${CMAKE_CROSSCOMPILING_EMULATOR})
    elseif(NOT "$ENV{EMSDK_NODE}" STREQUAL "")
        set(node_command "$ENV{EMSDK_NODE}")
    else()
        find_program(LABRADOR_WEB_BUNDLE_NODE NAMES node)
        if(NOT LABRADOR_WEB_BUNDLE_NODE)
            message(FATAL_ERROR
                "labrador_bundle_web(${target_name}): neither CMAKE_CROSSCOMPILING_EMULATOR, EMSDK_NODE nor node on PATH was found.")
        endif()
        set(node_command "${LABRADOR_WEB_BUNDLE_NODE}")
    endif()

    if(DEFINED EMSCRIPTEN_ROOT_PATH AND NOT "${EMSCRIPTEN_ROOT_PATH}" STREQUAL "")
        set(emscripten_dir "${EMSCRIPTEN_ROOT_PATH}")
    elseif(NOT "$ENV{EMSDK}" STREQUAL "")
        set(emscripten_dir "$ENV{EMSDK}/upstream/emscripten")
    else()
        message(FATAL_ERROR
            "labrador_bundle_web(${target_name}): neither EMSCRIPTEN_ROOT_PATH nor EMSDK is set.")
    endif()

    get_target_property(labrador_engine_dir LabradorEngine SOURCE_DIR)
    get_filename_component(labrador_root "${labrador_engine_dir}" DIRECTORY)

    set(bundle_args
        --out "${output_dir_abs}"
        --repository "${repo_dir_abs}"
        --emscripten "${emscripten_dir}"
        --build-type "$<IF:$<BOOL:${CMAKE_BUILD_TYPE}>,${CMAKE_BUILD_TYPE},Release>"
        --file "index.html=$<TARGET_FILE:${target_name}>"
        --file "$<TARGET_FILE_BASE_NAME:${target_name}>.js=$<TARGET_FILE_DIR:${target_name}>/$<TARGET_FILE_BASE_NAME:${target_name}>.js"
        --file "$<TARGET_FILE_BASE_NAME:${target_name}>.wasm=$<TARGET_FILE_DIR:${target_name}>/$<TARGET_FILE_BASE_NAME:${target_name}>.wasm"
    )

    get_target_property(target_has_preload ${target_name} _LABRADOR_HAS_WEB_PRELOAD)
    if(ARG_HAS_PRELOAD_DATA OR target_has_preload)
        list(APPEND bundle_args
            --file "$<TARGET_FILE_BASE_NAME:${target_name}>.data=$<TARGET_FILE_DIR:${target_name}>/$<TARGET_FILE_BASE_NAME:${target_name}>.data")
    endif()

    foreach(extra_file IN LISTS ARG_EXTRA_FILES)
        list(APPEND bundle_args --file "${extra_file}")
    endforeach()

    list(APPEND bundle_args
        --notice "${labrador_root}/NOTICE"
        --licence "Labrador=${labrador_root}/LICENSE"
        --licence "Microsoft sample code=${labrador_root}/tools/web_bundle/Microsoft-LICENSE.txt"
        --licence "RapidJSON=${labrador_root}/external/rapidjson/license.txt"
    )

    set(lodepng_licence "${ARG_LODEPNG_LICENCE}")
    if(NOT "${lodepng_licence}" STREQUAL "")
        get_filename_component(lodepng_licence "${lodepng_licence}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    elseif(NOT "${VCPKG_INSTALLED_DIR}" STREQUAL "")
        set(lodepng_licence "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/lodepng/copyright")
    endif()
    if("${lodepng_licence}" STREQUAL "" OR NOT EXISTS "${lodepng_licence}")
        message(FATAL_ERROR
            "labrador_bundle_web(${target_name}): lodepng is linked but its copyright file was not found (${lodepng_licence}). Set LODEPNG_LICENCE or VCPKG_INSTALLED_DIR.")
    endif()
    list(APPEND bundle_args --licence "LodePNG=${lodepng_licence}")

    set(stb_licence "${ARG_STB_LICENCE}")
    if(NOT "${stb_licence}" STREQUAL "")
        get_filename_component(stb_licence "${stb_licence}" ABSOLUTE
            BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
    elseif(NOT "${VCPKG_INSTALLED_DIR}" STREQUAL "")
        set(stb_licence "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share/stb/copyright")
    endif()
    if("${stb_licence}" STREQUAL "" OR NOT EXISTS "${stb_licence}")
        message(FATAL_ERROR
            "labrador_bundle_web(${target_name}): stb is linked but its copyright file was not found (${stb_licence}). Set STB_LICENCE or VCPKG_INSTALLED_DIR.")
    endif()
    list(APPEND bundle_args --licence "stb=${stb_licence}")

    list(APPEND bundle_args
        --licence "Emscripten=${emscripten_dir}/LICENSE"
        --licence "libc++=${emscripten_dir}/system/lib/libcxx/LICENSE.TXT"
        --licence "libc++abi=${emscripten_dir}/system/lib/libcxxabi/LICENSE.TXT"
        --licence "libunwind=${emscripten_dir}/system/lib/libunwind/LICENSE.TXT"
        --licence "compiler-rt=${emscripten_dir}/system/lib/compiler-rt/LICENSE.TXT"
        --licence "musl=${emscripten_dir}/system/lib/libc/musl/COPYRIGHT"
    )

    foreach(extra_licence IN LISTS ARG_EXTRA_LICENCES)
        list(APPEND bundle_args --licence "${extra_licence}")
    endforeach()

    add_custom_target(${bundle_target}
        COMMAND ${node_command} "${labrador_root}/tools/web_bundle/bundle.mjs" ${bundle_args}
        DEPENDS ${target_name}
        COMMENT "Bundling ${target_name} web release into ${output_dir_abs}"
        VERBATIM
    )
endfunction()
