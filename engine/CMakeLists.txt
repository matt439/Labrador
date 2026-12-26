add_subdirectory(math)

# LabradorEngine — the engine static library (docs/design/ARCHITECTURE.md).
# Modules are folders; dependencies point one way, toward math. A game is its
# own repository and consumes this one as a submodule (AGENTS.md,
# ARCHITECTURE.md).

add_library(LabradorEngine STATIC
    app/application.cpp
    app/content_root.cpp
    app/frame_timer.cpp
    app/modifier_sides.cpp
    app/run_app.cpp
    app/window.cpp
    assets/asset_manifest_loader.cpp
    assets/json.cpp
    assets/json_writer.cpp
    assets/resource_loader.cpp
    assets/sound_bank_loader.cpp
    assets/sprite_sheet_loader.cpp
    assets/truetype_font_loader.cpp
    audio/audio_resources.cpp
    audio/music_stream.cpp
    audio/ogg_vorbis_stream.cpp
    audio/sound_bank.cpp
    audio/wave_data.cpp
    audio/wav_file.cpp
    audio/xwb_file.cpp
    collision/broad_phase.cpp
    collision/collision_object.cpp
    collision/contacts.cpp
    collision/narrow_phase.cpp
    collision/queries.cpp
    collision/resolve.cpp
    core/byte_reader.cpp
    core/diagnostic.cpp
    core/file_path.cpp
    core/partitioner.cpp
    core/state.cpp
    core/state_context.cpp
    core/thread_pool.cpp
    core/utf8.cpp
    core/version.cpp
    input/direction.cpp
    input/gamepad.cpp
    input/gamepads.cpp
    input/keyboard.cpp
    input/mouse.cpp
    input/scripted_gamepad_source.cpp
    input/touch.cpp
    render/animation_strip.cpp
    render/block_decode.cpp
    render/camera.cpp
    render/colour.cpp
    render/dds_file.cpp
    render/draw_object.cpp
    render/dxgi_device_kind.cpp
    render/font.cpp
    render/label.cpp
    render/material_table.cpp
    render/png_file.cpp
    render/post_effect.cpp
    render/render_resources.cpp
    render/renderer_checks.cpp
    render/resolution_manager.cpp
    render/resource_factory.cpp
    render/sprite.cpp
    render/sprite_font_file.cpp
    render/sprite_frame.cpp
    render/sprite_geometry.cpp
    render/sprite_sheet.cpp
    render/sprite_sheet_object.cpp
    render/text.cpp
    render/text_alignment.cpp
    render/text_encoding.cpp
    render/text_object.cpp
    render/texture_data.cpp
    render/texture_format.cpp
    render/texture_object.cpp
    render/truetype_font_file.cpp
    render/viewport.cpp
    render/viewport_manager.cpp
    render/visual.cpp
    scene/scene.cpp
    ui/button.cpp
    ui/focus.cpp
    ui/navigation.cpp
    ui/pointer_target.cpp
    ui/widget.cpp
)
# The include root, relative to this file and not to the top-level project.
# CMAKE_SOURCE_DIR is whoever ran cmake, so when the engine is consumed as a
# submodule it points at the *consumer's* root and every "engine/..." include stops
# resolving. CMAKE_CURRENT_SOURCE_DIR is this directory whatever is above it.
#
# It is the directory *above* engine/ because includes are written from the
# repository root (CONVENTIONS, Files), so an engine file says
# "engine/render/renderer.h" and means it. This is also the wall ARCHITECTURE
# describes: nothing named game/ sits beside engine/, so an engine file
# including a game header fails in the compiler. In top-level builds,
# check_engine_includes runs as an extra module-boundary guard (see root
# CMakeLists.txt); consumer builds skip it under if(PROJECT_IS_TOP_LEVEL).
target_include_directories(LabradorEngine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/..")
configure_file("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/version_values.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/generated/engine/core/version_values.h" @ONLY)
target_include_directories(LabradorEngine PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

# The shell's window, behind the neutral app/window.h: app/win32/ (default on
# Windows), app/sdl3/ (default on Linux/macOS and opt-in on Windows), or
# app/web/ (Emscripten).
if(EMSCRIPTEN)
    set(labrador_default_window_backend "web")
elseif(WIN32)
    set(labrador_default_window_backend "win32")
else()
    set(labrador_default_window_backend "sdl3")
endif()
set(LABRADOR_WINDOW_BACKEND "${labrador_default_window_backend}" CACHE STRING
    "The window backend to build: win32, sdl3 or web")
set_property(CACHE LABRADOR_WINDOW_BACKEND PROPERTY STRINGS win32 sdl3 web)

if(LABRADOR_WINDOW_BACKEND STREQUAL "win32" AND NOT WIN32)
    message(FATAL_ERROR
        "LABRADOR_WINDOW_BACKEND is win32 on a non-Windows target. "
        "It must be sdl3 (desktop) or web (Emscripten).")
elseif(LABRADOR_WINDOW_BACKEND STREQUAL "web" AND NOT EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_WINDOW_BACKEND is web, which only a browser build "
        "(Emscripten) has. It must be win32 or sdl3 here.")
elseif(LABRADOR_WINDOW_BACKEND STREQUAL "sdl3" AND EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_WINDOW_BACKEND is sdl3 in a browser build. "
        "It must be web here.")
endif()

if(LABRADOR_WINDOW_BACKEND STREQUAL "web")
    target_sources(LabradorEngine PRIVATE
        app/web/canvas_cursor.cpp
        app/web/canvas_metrics.cpp
        app/web/dom_events.cpp
        app/web/fullscreen_controller.cpp
        app/web/motion_preference.cpp
        app/web/window.cpp
    )
    # EM_JS_DEPS arrives after optimized native dependency retention in the
    # pinned SDK. This metadata roots only the window bridge's private stack
    # helpers before that link; no runtime export setting is changed.
    set(labrador_window_dependencies
        "${CMAKE_CURRENT_SOURCE_DIR}/app/web/window_dependencies.js")
    target_link_options(LabradorEngine INTERFACE
        "--js-library=${labrador_window_dependencies}")
    set_property(TARGET LabradorEngine APPEND PROPERTY INTERFACE_LINK_DEPENDS
        "${labrador_window_dependencies}")
    option(LABRADOR_WEB_IDBFS_SAVES
        "Mount Emscripten IDBFS at /save for persistent browser saves" OFF)
    if(LABRADOR_WEB_IDBFS_SAVES)
        set(labrador_idbfs_dependencies
            "${CMAKE_CURRENT_SOURCE_DIR}/app/web/idbfs_dependencies.js")
        set(labrador_idbfs_mount
            "${CMAKE_CURRENT_SOURCE_DIR}/app/web/idbfs_mount.js")
        target_link_options(LabradorEngine INTERFACE
            "-lidbfs.js"
            "--js-library=${labrador_idbfs_dependencies}"
            "--pre-js=${labrador_idbfs_mount}")
        set_property(TARGET LabradorEngine APPEND PROPERTY INTERFACE_LINK_DEPENDS
            "${labrador_idbfs_dependencies}"
            "${labrador_idbfs_mount}")
    endif()
elseif(LABRADOR_WINDOW_BACKEND STREQUAL "win32")
    target_sources(LabradorEngine PRIVATE
        app/win32/display_info.cpp
        app/win32/keyboard_input.cpp
        app/win32/key_labels.cpp
        app/win32/motion_preference.cpp
        app/win32/pointer_input.cpp
        app/win32/system_command.cpp
        app/win32/window.cpp
        app/win32/window_cursor.cpp
        app/win32/window_geometry.cpp
    )
elseif(LABRADOR_WINDOW_BACKEND STREQUAL "sdl3")
    target_sources(LabradorEngine PRIVATE
        app/sdl3/motion_preference.cpp
        app/sdl3/sdl_keys.cpp
        app/sdl3/touch_tracker.cpp
        app/sdl3/window.cpp
        app/sdl3/window_cursor.cpp
    )
    target_compile_definitions(LabradorEngine PRIVATE LABRADOR_WINDOW_SDL3=1)
else()
    message(FATAL_ERROR
        "LABRADOR_WINDOW_BACKEND is '${LABRADOR_WINDOW_BACKEND}'. "
        "It must be win32, sdl3 or web.")
endif()

# The backend, chosen at build time.
#
# ONE IMPLEMENTATION, SELECTED HERE, AND NOT AN INTERFACE. renderer.h says why:
# a virtual call per sprite is the frame-loop tax T8 refuses, and a compile-time
# choice fails at link rather than at run time (T5). This is where that choice
# is made, selecting the backend folder's translation units (for gl/, also
# one context file - WGL, SDL3 or WebGL2 - chosen by platform and window
# backend below; docs/port/web.md, D1) and whatever that backend needs to
# build its shaders.
#
# Nothing outside engine/render/<backend>/ names any of the four folders, which
# is what makes this a list of files rather than a set of #ifdefs.
#
# gl IS THE DEFAULT IN A BROWSER BUILD, as webaudio is for audio below: WebGL2
# is the only graphics API a page has, so a browser preset that names no
# backend gets the one that draws there. The two whose API a browser does
# not have are refused there by name, because asking for one would otherwise
# surface as a missing header or library long after configure (T5, T6).
if(EMSCRIPTEN OR NOT WIN32)
    set(labrador_default_render_backend "gl")
else()
    set(labrador_default_render_backend "d3d11")
endif()
set(LABRADOR_RENDER_BACKEND "${labrador_default_render_backend}" CACHE STRING
    "The render backend to build: d3d11, gl, vulkan or null")
set_property(CACHE LABRADOR_RENDER_BACKEND PROPERTY STRINGS
    d3d11 gl vulkan null)

if(EMSCRIPTEN AND LABRADOR_RENDER_BACKEND MATCHES "^(d3d11|vulkan)$")
    message(FATAL_ERROR
        "LABRADOR_RENDER_BACKEND is ${LABRADOR_RENDER_BACKEND} in a browser "
        "build (Emscripten), which has neither Direct3D nor Vulkan. It must "
        "be gl, which draws through WebGL2 there and is the default, or null.")
elseif(NOT WIN32 AND LABRADOR_RENDER_BACKEND STREQUAL "d3d11")
    message(FATAL_ERROR
        "LABRADOR_RENDER_BACKEND is d3d11 on a non-Windows target, which has "
        "no Direct3D 11. It must be gl, vulkan or null here.")
elseif(LABRADOR_WINDOW_BACKEND STREQUAL "sdl3" AND LABRADOR_RENDER_BACKEND STREQUAL "d3d11")
    message(FATAL_ERROR
        "LABRADOR_RENDER_BACKEND=d3d11 requires LABRADOR_WINDOW_BACKEND=win32. "
        "Use gl, vulkan or null with LABRADOR_WINDOW_BACKEND=sdl3.")
endif()

include("${CMAKE_CURRENT_SOURCE_DIR}/../cmake/d3d_software_test.cmake")
labrador_apply_d3d_software_test(LabradorEngine)

if(LABRADOR_RENDER_BACKEND STREQUAL "d3d11")
    target_sources(LabradorEngine PRIVATE
        render/d3d11/device_resources.cpp
        render/d3d11/draw_list.cpp
        render/d3d11/post_stage.cpp
        render/d3d11/render_resources.cpp
        render/d3d11/renderer.cpp
        render/d3d11/sprite_pipeline.cpp
        render/d3d11/texture_factory.cpp
    )
    target_link_libraries(LabradorEngine PUBLIC d3d11 dxgi dxguid)

    # Its sprite and post shaders, compiled to byte arrays this build writes
    # and the backend includes (cmake/compile_shaders.cmake). The generated
    # headers land under engine/render/d3d11/ in the build tree, so
    # sprite_pipeline.cpp and post_stage.cpp include them from the repository
    # root like everything else - and
    # check_engine_includes.cmake's rule about who may include a backend
    # header reads exactly the same for a generated one.
    #
    # THE SOURCE IS render/sprite.hlsl AND THE PROFILE IS THIS BACKEND'S, which
    # is the whole of the split. Two backends compile that one file and neither
    # of them owns it - d3d11 here at 4_0_level_9_1 and vulkan at 6_0 through
    # the Vulkan SDK's dxc; what each owns is the profile it asks for and the
    # header the bytes land in. That file says why it is not two files.
    compile_hlsl(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/sprite.hlsl"
        vs_4_0_level_9_1 vertex_main sprite_vertex_shader
        "engine/render/d3d11/sprite_vertex_shader.h")
    compile_hlsl(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/sprite.hlsl"
        ps_4_0_level_9_1 pixel_main sprite_pixel_shader
        "engine/render/d3d11/sprite_pixel_shader.h")

    # The post stage (docs/effects.md): the frame's full-screen triangle and
    # the identity material. vs_4_0 rather than the sprite shader's 9_1,
    # which has no SV_VertexID; the backend's 10_0 feature-level floor
    # allows it.
    compile_hlsl(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/identity.hlsl"
        vs_4_0 post_vertex_main post_vertex_bytecode
        "engine/render/d3d11/post_vertex_shader.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
    compile_hlsl(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/identity.hlsl"
        ps_4_0 post_pixel_main post_identity_bytecode
        "engine/render/d3d11/post_identity_pixel_shader.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
    compile_hlsl(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/crt.hlsl"
        ps_4_0 post_pixel_main post_crt_bytecode
        "engine/render/d3d11/post_crt_pixel_shader.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
elseif(LABRADOR_RENDER_BACKEND STREQUAL "gl")
    target_sources(LabradorEngine PRIVATE
        render/gl/draw_list.cpp
        render/gl/post_stage.cpp
        render/gl/render_resources.cpp
        render/gl/renderer.cpp
        render/gl/texture_factory.cpp
    )

    # ONE BACKEND, THREE CONTEXTS, AND A BUILD COMPILES ONE OF THEM
    # (docs/port/web.md, D1): a 3.3 core context through WGL on Windows, an
    # SDL3 desktop GL context when LABRADOR_WINDOW_BACKEND=sdl3, and WebGL2 on
    # the page's canvas in a browser. render/gl/backend.h says what
    # each one answers. Chosen by platform and window backend.
    if(EMSCRIPTEN)
        target_sources(LabradorEngine PRIVATE
            render/gl/web_context.cpp
        )
        # WebGL2 and only WebGL2: GLES 3.0 is the dialect the backend is
        # written to, and a WebGL1 fallback would be a second one. PUBLIC
        # because these are link options, and the link is the executable's.
        target_link_options(LabradorEngine PUBLIC
            -sMIN_WEBGL_VERSION=2
            -sMAX_WEBGL_VERSION=2
        )
    elseif(LABRADOR_WINDOW_BACKEND STREQUAL "sdl3")
        target_sources(LabradorEngine PRIVATE
            render/gl/desktop_gl.cpp
            render/gl/sdl_context.cpp
        )
        target_compile_definitions(LabradorEngine PRIVATE LABRADOR_RENDER_GL=1)
        if(WIN32)
            target_link_libraries(LabradorEngine PUBLIC opengl32)
        else()
            find_package(OpenGL REQUIRED)
            target_link_libraries(LabradorEngine PRIVATE OpenGL::GL)
        endif()
    else()
        target_sources(LabradorEngine PRIVATE
            render/gl/desktop_gl.cpp
            render/gl/wgl_context.cpp
        )
        target_link_libraries(LabradorEngine PUBLIC opengl32)
    endif()

    # No shader step. Neither GL 3.3 nor WebGL2 has an offline shader format,
    # so the GLSL ships as source in render/gl/sprite_shader.h and is compiled
    # at device creation - by the driver on Windows, by the browser in a page -
    # which that file explains at length, because it is the one place a backend
    # genuinely differs in kind rather than in spelling from the two that
    # compile HLSL above. The post stage's GLSL, transliterated from
    # render/post_frame.hlsli and each material in render/materials/, ships
    # the same way in render/gl/post_shader.h.
elseif(LABRADOR_RENDER_BACKEND STREQUAL "vulkan")
    target_sources(LabradorEngine PRIVATE
        render/vulkan/device_resources.cpp
        render/vulkan/device_setup.cpp
        render/vulkan/draw_list.cpp
        render/vulkan/pipelines.cpp
        render/vulkan/post_stage.cpp
        render/vulkan/render_resources.cpp
        render/vulkan/renderer.cpp
        render/vulkan/texture_factory.cpp
        render/vulkan/vulkan_device.cpp
    )

    # THE ONLY BACKEND WHOSE DEPENDENCY IS NOT ALREADY ON THE MACHINE, and
    # docs/port/android.md said so before it was written: fxc and the
    # Direct3D 11 library come with the Visual Studio install and opengl32 comes
    # with Windows, where this needs the Vulkan SDK for its headers, its import
    # library and - the part that actually cost something - a dxc that can emit
    # SPIR-V. CMake's own FindVulkan reads VULKAN_SDK, which is the variable the
    # SDK's installer sets, so a machine that has it needs no further
    # configuration and one that does not fails here by name rather than at the
    # first missing symbol (T6).
    # PRIVATE, WHICH IS THE ONE THING THE INCLUDE CHECK CANNOT SEE. Linking it
    # PUBLIC put the SDK's include directory on the command line of every
    # sample, every test and every downstream client - the only backend whose
    # link line carried a header path - so a file outside
    # engine/render/vulkan/ could have said #include <vulkan/vulkan.h> and
    # compiled. cmake/check_engine_includes.cmake guards the folder, not the
    # API, and would not have caught it. Nothing outside the backend names a
    # Vulkan type: the shell hands its window handle to create_device as a
    # void*.
    find_package(Vulkan 1.2 REQUIRED)
    target_link_libraries(LabradorEngine PRIVATE Vulkan::Vulkan)
    target_compile_definitions(LabradorEngine PRIVATE LABRADOR_RENDER_VULKAN=1)

    # Compile the same sprite.hlsl used by Direct3D to SPIR-V. The helper in
    # cmake/compile_shaders.cmake restricts dxc lookup to the Vulkan SDK and
    # sets the descriptor binding shifts. The selected profiles here are 6_0;
    # this is a build choice, not a measured minimum for the rendering contract.
    compile_hlsl_to_spirv(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/sprite.hlsl"
        vs_6_0 vertex_main sprite_vertex_shader
        "engine/render/vulkan/sprite_vertex_shader.h")
    compile_hlsl_to_spirv(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/sprite.hlsl"
        ps_6_0 pixel_main sprite_pixel_shader
        "engine/render/vulkan/sprite_pixel_shader.h")

    # The post stage (docs/effects.md): the frame's full-screen triangle and
    # the identity and CRT materials, under the post frame's own binding
    # shifts (docs/effects.md#6.3), so its t0 does not land on the sprite's s0.
    compile_hlsl_to_spirv(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/identity.hlsl"
        vs_6_0 post_vertex_main post_vertex_bytecode
        "engine/render/vulkan/post_vertex_shader.h"
        B_SHIFT 0 T_SHIFT 1 S_SHIFT 5
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
    compile_hlsl_to_spirv(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/identity.hlsl"
        ps_6_0 post_pixel_main post_identity_bytecode
        "engine/render/vulkan/post_identity_pixel_shader.h"
        B_SHIFT 0 T_SHIFT 1 S_SHIFT 5
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
    compile_hlsl_to_spirv(LabradorEngine
        "${CMAKE_CURRENT_SOURCE_DIR}/render/materials/crt.hlsl"
        ps_6_0 post_pixel_main post_crt_bytecode
        "engine/render/vulkan/post_crt_pixel_shader.h"
        B_SHIFT 0 T_SHIFT 1 S_SHIFT 5
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/render/post_frame.hlsli")
elseif(LABRADOR_RENDER_BACKEND STREQUAL "null")
    target_sources(LabradorEngine PRIVATE
        render/null/render_resources.cpp
        render/null/renderer.cpp
        render/null/texture_factory.cpp
    )

    # Nothing to link and nothing to compile. This backend records what it was
    # asked to draw and never draws it, so it needs no graphics library, no
    # shader and no display - which is what makes this the backend a build
    # machine can run from end to end.
else()
    message(FATAL_ERROR
        "LABRADOR_RENDER_BACKEND is '${LABRADOR_RENDER_BACKEND}'. "
        "It must be d3d11, gl, vulkan or null - a backend is a folder "
        "in engine/render/ holding renderer.cpp, render_resources.cpp and "
        "texture_factory.cpp.")
endif()

# The audio backend, chosen the same way and for the same reasons.
#
# A SECOND AXIS, NOT A SECOND VALUE ON THE FIRST ONE. Which audio API a build
# opens has nothing to do with which graphics API it draws with, so they are two
# cache variables and a preset sets whichever it means. What ties them in
# practice is the debug/release `-null` pair, which sets both: those presets are
# the configurations a machine with no hardware at all can run end to end, and
# audio was the half of that claim which was not true.
#
# ONE FOLDER PER BACKEND, which is the whole of what selecting one
# involves (sdl3 uses audio_device.cpp, mixer.cpp and stream_decoder.cpp) - an audio API is a
# smaller surface than a graphics API, and
# engine/audio/audio_device.h is exactly as wide as what the thing does. The
# null backend adds recording.h beside its own, exactly as engine/render/null/
# does, so a test can read back what it was asked to play.
#
# webaudio IS THE DEFAULT IN A BROWSER BUILD, as web is for input: it is the
# only one of the three that makes a sound there. Under Node, where a browser
# build's tests run, it finds no Web Audio and plays nothing while still
# reading and checking every bank, so the default costs the tests nothing. Each
# platform API is refused where it does not exist, because asking for one is a
# missing header there rather than an answer.
if(EMSCRIPTEN)
    set(labrador_default_audio_backend "webaudio")
else()
    set(labrador_default_audio_backend "sdl3")
endif()
set(LABRADOR_AUDIO_BACKEND "${labrador_default_audio_backend}" CACHE STRING
    "The audio backend to build: sdl3, webaudio or null")
set_property(CACHE LABRADOR_AUDIO_BACKEND PROPERTY STRINGS sdl3 webaudio null)

if(LABRADOR_AUDIO_BACKEND STREQUAL "sdl3" AND EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_AUDIO_BACKEND is sdl3 in a browser build, which uses Web "
        "Audio. It must be webaudio or null here.")
elseif(LABRADOR_AUDIO_BACKEND STREQUAL "webaudio" AND NOT EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_AUDIO_BACKEND is webaudio, which only a browser build "
        "(Emscripten) has. It must be sdl3 or null here.")
endif()

if(LABRADOR_AUDIO_BACKEND STREQUAL "sdl3")
    target_sources(LabradorEngine PRIVATE
        audio/sdl3/audio_device.cpp
        audio/sdl3/mixer.cpp
        audio/sdl3/stream_decoder.cpp
    )
elseif(LABRADOR_AUDIO_BACKEND STREQUAL "webaudio")
    target_sources(LabradorEngine PRIVATE
        audio/webaudio/audio_device.cpp
    )
    set(labrador_audio_library
        "${CMAKE_CURRENT_SOURCE_DIR}/audio/webaudio/audio_library.js")
    set(labrador_audio_stream_library
        "${CMAKE_CURRENT_SOURCE_DIR}/audio/webaudio/audio_stream_library.js")
    target_link_options(LabradorEngine INTERFACE
        "--js-library=${labrador_audio_library}"
        "--js-library=${labrador_audio_stream_library}")
    set_property(TARGET LabradorEngine APPEND PROPERTY INTERFACE_LINK_DEPENDS
        "${labrador_audio_library}"
        "${labrador_audio_stream_library}")
elseif(LABRADOR_AUDIO_BACKEND STREQUAL "null")
    target_sources(LabradorEngine PRIVATE
        audio/null/audio_device.cpp
    )
else()
    message(FATAL_ERROR
        "LABRADOR_AUDIO_BACKEND is '${LABRADOR_AUDIO_BACKEND}'. "
        "It must be sdl3, webaudio or null - a backend is a folder in "
        "engine/audio/ holding audio_device.cpp.")
endif()

# The input backend, a third axis chosen the same way. Only the pad is behind
# it: the keyboard and the mouse are fed by the window rather than read from a
# pad API, so they are engine code on every platform and need no backend
# (ARCHITECTURE.md, the fed devices). sdl3 is SDL3's SDL_Gamepad API, and web is
# the browser Gamepad API, which is polled exactly as sample() asks. Each pad
# API is refused where it does not exist, as the audio APIs are, so asking for
# one fails here by name rather than as a missing package or header later.
if(EMSCRIPTEN)
    set(labrador_default_input_backend "web")
else()
    set(labrador_default_input_backend "sdl3")
endif()
set(LABRADOR_INPUT_BACKEND "${labrador_default_input_backend}" CACHE STRING
    "The input backend to build: sdl3 or web")
set_property(CACHE LABRADOR_INPUT_BACKEND PROPERTY STRINGS sdl3 web)

if(LABRADOR_INPUT_BACKEND STREQUAL "sdl3" AND EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_INPUT_BACKEND is sdl3 in a browser build, which uses the "
        "browser Gamepad API. It must be web here, the default.")
elseif(LABRADOR_INPUT_BACKEND STREQUAL "web" AND NOT EMSCRIPTEN)
    message(FATAL_ERROR
        "LABRADOR_INPUT_BACKEND is web, which only a browser build "
        "(Emscripten) has. It must be sdl3 here.")
endif()

if(LABRADOR_INPUT_BACKEND STREQUAL "sdl3")
    target_sources(LabradorEngine PRIVATE
        input/sdl3/gamepad_reader.cpp
        input/sdl3/sdl_gamepad.cpp
    )
elseif(LABRADOR_INPUT_BACKEND STREQUAL "web")
    target_sources(LabradorEngine PRIVATE
        input/web/gamepad_reader.cpp
        input/web/standard_gamepad.cpp
    )
else()
    message(FATAL_ERROR
        "LABRADOR_INPUT_BACKEND is '${LABRADOR_INPUT_BACKEND}'. "
        "It must be sdl3 or web - a backend is a folder in engine/input/ "
        "holding gamepad_reader.cpp.")
endif()

# rapidjson is PRIVATE and SYSTEM, so a game that parses nothing has no JSON
# parser's headers on its command line, and their warnings are not measured
# against /W4 /WX.
#
# PRIVATE means what it says: assets/json.h hands out JsonDocument and
# JsonValue, whose only rapidjson is a void* recovered inside json.cpp, so no
# engine header names the parser and no client needs it to include one. A
# client that parses files of its own asks for rapidjson on its own account.
target_include_directories(LabradorEngine SYSTEM PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/../external/rapidjson/include"
)

# The PNG decoder behind render/png_file.cpp, on every platform and backend,
# from the same vcpkg port the golden-image tests read their set with.
labrador_find_package(lodepng)

# stb headers (stb_truetype.h, stb_rect_pack.h, stb_vorbis.c) behind the
# TrueType font baker and Ogg Vorbis music streamer. Compiled into a private
# static library with warnings disabled so third-party C/C++ headers never
# conflict with Labrador's strict warning-as-error policy.
find_package(Stb QUIET)
if(NOT Stb_INCLUDE_DIR)
    find_path(Stb_INCLUDE_DIR NAMES stb_truetype.h PATH_SUFFIXES stb)
endif()
if(NOT Stb_INCLUDE_DIR)
    labrador_dependency_advice(stb_advice
        "Stb headers (stb_truetype.h, stb_rect_pack.h, stb_vorbis.c)" "stb")
    message(FATAL_ERROR "${stb_advice}")
endif()

add_library(LabradorStb STATIC
    audio/stb_vorbis_impl.cpp
    render/stb_truetype_impl.cpp
)
target_include_directories(LabradorStb SYSTEM PRIVATE "${Stb_INCLUDE_DIR}")
target_link_libraries(LabradorStb PRIVATE labrador_base_settings)
if(MSVC)
    target_compile_options(LabradorStb PRIVATE /w)
else()
    target_compile_options(LabradorStb PRIVATE -w)
endif()

target_include_directories(LabradorEngine SYSTEM PRIVATE "${Stb_INCLUDE_DIR}")

target_link_libraries(LabradorEngine
    PUBLIC LabradorMath
    PRIVATE labrador_settings labrador_strict_warnings lodepng LabradorStb
)
if(WIN32)
    target_link_libraries(LabradorEngine PRIVATE shell32 ole32)
endif()

# SDL3 IS PRIVATE. Linked PUBLIC, it would put <SDL3/SDL.h> on the command
# line of every sample, every test and every downstream game. No public engine
# header names an SDL_ type: the audio seam (engine/audio/audio_device.h),
# input seam (engine/input/gamepad_reader.h), and window seam
# (engine/app/window.h, plus render/gl/sdl_context.cpp) keep it behind backend
# folders. A browser build selects none of them and has no SDL3 to find.
if(LABRADOR_AUDIO_BACKEND STREQUAL "sdl3" OR
    LABRADOR_INPUT_BACKEND STREQUAL "sdl3" OR
    LABRADOR_WINDOW_BACKEND STREQUAL "sdl3")
    labrador_find_package(SDL3 PORT sdl3)
    target_link_libraries(LabradorEngine PRIVATE SDL3::SDL3)
endif()
