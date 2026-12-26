# .editorconfig states the tree's whitespace, and an editor that honours it
# keeps a file right. Not every editor does, and a file indented with spaces
# or carrying trailing blanks compiles exactly as well as one that is not, so
# nothing else would notice (T5). This reads the tab-indented C++, HLSL and
# JavaScript sources (.h, .cpp, .hlsl, .hlsli, .js, .mjs) under engine/, samples/,
# tests/, bench/ and tools/, and names each line that breaks the two rules a
# reader trips over: indentation with spaces, and whitespace at the end of a
# line. website/, and the CMake, Python and YAML files .editorconfig also
# covers, are not read.
#
# The vendored files .editorconfig exempts keep their upstream spaces; NOTICE
# lists them. external/ is not read.
#
# Run with: cmake -DREPO_DIR=<path> -P cmake/check_whitespace.cmake

cmake_minimum_required(VERSION 3.26)

if(NOT DEFINED REPO_DIR)
    message(FATAL_ERROR "check_whitespace.cmake: REPO_DIR is not set")
endif()

set(tab_indented "")
foreach(folder IN ITEMS engine samples tests bench tools)
    file(GLOB_RECURSE found
        "${REPO_DIR}/${folder}/*.h"
        "${REPO_DIR}/${folder}/*.cpp"
        "${REPO_DIR}/${folder}/*.hlsl"
        "${REPO_DIR}/${folder}/*.hlsli"
        "${REPO_DIR}/${folder}/*.js"
        "${REPO_DIR}/${folder}/*.mjs")
    list(APPEND tab_indented ${found})
endforeach()

set(filtered_sources "")
foreach(source IN LISTS tab_indented)
    file(RELATIVE_PATH rel "${REPO_DIR}" "${source}")
    if(rel MATCHES "(^|/)node_modules/|(^|/)out/"
        OR rel MATCHES "^engine/core/step_timer\\.h$|^engine/render/d3d11/throw_if_failed\\.h$|^engine/render/d3d11/device_resources\\.(h|cpp)$")
        continue()
    endif()
    list(APPEND filtered_sources "${source}")
endforeach()
if(NOT filtered_sources)
    message(FATAL_ERROR "check_whitespace.cmake: no source files found under ${REPO_DIR}")
endif()

set(offenders "")
foreach(source IN LISTS filtered_sources)
    # A checkout with autocrlf hands every line a trailing carriage return,
    # which is the platform's line ending and not trailing whitespace.
    file(STRINGS "${source}" hits ENCODING UTF-8 REGEX "^ |[ \t]\r?$")
    foreach(hit IN LISTS hits)
        string(REGEX REPLACE "\r$" "" hit "${hit}")
        file(RELATIVE_PATH name "${REPO_DIR}" "${source}")
        list(APPEND offenders "${name}: [${hit}]")
    endforeach()
endforeach()

if(offenders)
    list(JOIN offenders "\n    " report)
    message(FATAL_ERROR
        "These lines break .editorconfig: indented with spaces where the "
        "file indents with tabs, or ending in whitespace:\n"
        "    ${report}\n"
        "  Indent with tabs and strip trailing whitespace. See .editorconfig.")
endif()
