set(GAME_ICON_FILE "" CACHE FILEPATH
    "Optional absolute path to an .ico file embedded in the native game")

# The game's rules, in a library that links the engine's maths and nothing else
# of it, so the tests below run them with no window and no device.
add_library(MyGameRules STATIC
    rules/motion.cpp
)
target_link_libraries(MyGameRules PUBLIC
    LabradorMath
    labrador_settings
)

# Includes are written from the project root - "game/states/hello_state.h" -
# so the directory above game/ is the include root, for the rules and for
# everything that links them.
target_include_directories(MyGameRules PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")

# The rules' tests, with doctest from vcpkg. A new test file is listed here.
if(COMMAND labrador_find_package)
    labrador_find_package(doctest)
else()
    find_package(doctest CONFIG REQUIRED)
endif()
add_executable(MyGameTests
    tests/motion_tests.cpp
)
target_link_libraries(MyGameTests PRIVATE
    MyGameRules
    doctest::doctest
    labrador_settings
)
add_test(NAME MyGameTests COMMAND MyGameTests)

# The browser build: main_web.cpp in place of main.cpp, a page made from
# web/shell.html, and the content packed into the module at the paths the
# Windows build copies it to. Under a wasm preset this is the whole build, and
# the Windows half below is never read.
if(EMSCRIPTEN)
    # The rules' tests run under Node, which ctest starts for them.
    target_link_options(MyGameTests PRIVATE -sENVIRONMENT=node)

    add_executable(MyGame
        main_web.cpp
        states/confirm_state.cpp
        states/hello_state.cpp
    )
    target_link_libraries(MyGame PRIVATE
        MyGameRules
        LabradorEngine
        labrador_settings
    )
    set_target_properties(MyGame PROPERTIES SUFFIX ".html")
    # Neither the page nor the content is a source, so name them here, or a
    # change to either does not relink.
    set_property(TARGET MyGame APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/fonts/jetbrains_mono_bold_16.spritefont"
    )
    target_link_options(MyGame PRIVATE
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/content@/"
        "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        -sENVIRONMENT=web
    )
    return()
endif()

# dpi_aware.manifest declares per-monitor DPI awareness, so Windows does not
# stretch the frame on a scaled display; the file says what that means.
add_executable(MyGame WIN32
    main.cpp
    states/confirm_state.cpp
    states/hello_state.cpp
    dpi_aware.manifest
)
target_link_libraries(MyGame PRIVATE
    MyGameRules
    LabradorEngine
    labrador_settings
)

if(NOT "${GAME_ICON_FILE}" STREQUAL "")
    if(GAME_ICON_FILE MATCHES ";")
        message(FATAL_ERROR "GAME_ICON_FILE cannot contain a semicolon: ${GAME_ICON_FILE}")
    endif()
    if(NOT IS_ABSOLUTE "${GAME_ICON_FILE}")
        message(FATAL_ERROR
            "GAME_ICON_FILE must be an absolute path to your .ico file: ${GAME_ICON_FILE}")
    endif()
    if(NOT EXISTS "${GAME_ICON_FILE}" OR IS_DIRECTORY "${GAME_ICON_FILE}")
        message(FATAL_ERROR
            "GAME_ICON_FILE does not name an existing .ico file: ${GAME_ICON_FILE}. "
            "Supply your icon or clear the option with -DGAME_ICON_FILE=.")
    endif()
    get_filename_component(game_icon_extension "${GAME_ICON_FILE}" LAST_EXT)
    string(TOLOWER "${game_icon_extension}" game_icon_extension)
    if(NOT game_icon_extension STREQUAL ".ico")
        message(FATAL_ERROR "GAME_ICON_FILE must name an .ico file: ${GAME_ICON_FILE}")
    endif()
    file(TO_CMAKE_PATH "${GAME_ICON_FILE}" game_icon_path)
    enable_language(RC)
    target_sources(MyGame PRIVATE game_icon.rc)
    target_compile_definitions(MyGame PRIVATE
        GAME_HAS_ICON_RESOURCE=1
        "GAME_ICON_FILE=\"${game_icon_path}\""
    )
    set_property(SOURCE game_icon.rc APPEND PROPERTY OBJECT_DEPENDS "${game_icon_path}")
endif()

# The start-up check: the game hidden, a few frames drawn, and out. It needs a
# graphics device, and a missing content file fails it naming the file.
add_test(NAME MyGameSmokeTests COMMAND MyGame --smoke-test)
set_tests_properties(MyGameSmokeTests PROPERTIES TIMEOUT 60)

# Content is found beside the executable, so copy it there on every build.
add_custom_target(game_content ALL)
add_custom_command(TARGET game_content POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
        "$<TARGET_FILE_DIR:MyGame>/manifest.json"
    VERBATIM
)
add_custom_command(TARGET game_content POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${CMAKE_CURRENT_SOURCE_DIR}/content/fonts"
        "$<TARGET_FILE_DIR:MyGame>/fonts"
    VERBATIM
)
add_dependencies(MyGame game_content)

# The release folder a player gets, from the x64-release build:
#   cmake --install out/build/x64-release --prefix <folder>
# The program, the DLLs it loads, its content and the notices of what it
# carries. A debug build loads the debug runtime, which may not be given away.
if(NOT CMAKE_BUILD_TYPE STREQUAL "Release")
    install(CODE [[message(FATAL_ERROR "Install the x64-release build.")]])
endif()
install(TARGETS MyGame RUNTIME DESTINATION .)
# SDL3, which vcpkg built as a DLL.
install(FILES $<TARGET_RUNTIME_DLLS:MyGame> DESTINATION .)
# The MSVC runtime, copied beside the program from Visual Studio's redist
# folder, so a player needs no installer: CMake's list of its DLLs, which
# leaves out vcruntime140_threads.dll and vccorlib140.dll.
set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE)
include(InstallRequiredSystemLibraries)
install(PROGRAMS ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS} DESTINATION .)
install(FILES content/manifest.json DESTINATION .)
install(DIRECTORY content/fonts DESTINATION .)
# The licences of what the program carries: the engine, the libraries
# compiled into it and the DLLs beside it. The font's is fonts/OFL.txt.
get_target_property(labrador_engine_dir LabradorEngine SOURCE_DIR)
set(vcpkg_share "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/share")
install(FILES "${labrador_engine_dir}/../LICENSE"
    DESTINATION notices RENAME Labrador.txt)
# NOTICE: the code in the engine that is not Labrador's to license.
install(FILES "${labrador_engine_dir}/../NOTICE"
    DESTINATION notices RENAME Labrador-NOTICE.txt)
install(FILES "${labrador_engine_dir}/../external/rapidjson/license.txt"
    DESTINATION notices RENAME rapidjson.txt)
install(FILES "${vcpkg_share}/sdl3/copyright"
    DESTINATION notices RENAME SDL3.txt)
