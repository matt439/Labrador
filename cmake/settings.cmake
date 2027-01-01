# The shared compiler-settings targets (docs/design/ARCHITECTURE.md, The
# build).
#
# `labrador_settings` carries the mandatory language, ABI and floating-point
# settings every linked target shares (C++20, UTF-8 execution encoding,
# IEEE-754 precise floating point, Emscripten exception/stack flags and Win32
# macros).
#
# `labrador_strict_warnings` carries the engine's warning-as-error policy
# (`/W4 /WX /permissive- /sdl` on MSVC; `-Wall -Wextra -Wpedantic -Werror`
# plus `-Wshadow` on Clang/AppleClang/Emscripten and `-Wshadow=local` on
# GCC). Engine targets link it PRIVATE, and top-level Labrador builds
# attach it to `labrador_settings` inside `if(PROJECT_IS_TOP_LEVEL)` so
# samples, tests and benchmarks stay strict while external consumers are free
# to choose their own warning policy.
add_library(labrador_base_settings INTERFACE)
add_library(labrador_settings INTERFACE)
add_library(labrador_strict_warnings INTERFACE)

include("${CMAKE_CURRENT_LIST_DIR}/native_release_ipo.cmake")

target_compile_features(labrador_base_settings INTERFACE cxx_std_20)
target_link_libraries(labrador_settings INTERFACE labrador_base_settings)

# The standard language, not a vendor's dialect of it: CMake otherwise asks
# clang for gnu++20. MSVC has no dialect to ask for, and /permissive- below is
# the same refusal in its spelling.
#
# set(CMAKE_CXX_EXTENSIONS OFF) configures targets created in this repository's
# directory tree. Under GCC, Clang and Emscripten, labrador_base_settings also
# propagates -std=c++20 for C++ sources so consumer targets linking
# labrador_settings compile in strict ISO C++20 mode without GNU extensions.
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    target_compile_options(labrador_strict_warnings INTERFACE
        /W4          # highest regular warning level
        /WX          # warnings are errors on engine-authored sources
        /permissive- # standards conformance mode
        /sdl         # additional security checks
    )
    target_compile_options(labrador_base_settings INTERFACE
        # UTF-8 source on every machine, matching the browser build. This sets
        # the execution encoding too: ordinary narrow string literals are UTF-8.
        /utf-8

        # IEEE-754 semantics, stated rather than inherited. This is already the
        # compiler default, and that is the reason to write it down: a great deal
        # of this tree is only correct under exactly-rounded arithmetic that does
        # not reassociate. Vector2F::normalized tests its length against zero,
        # narrow_phase compares an axis against Vector2F::zero through an exact
        # operator==, every are_equal tolerance assumes a known rounding bound,
        # and the collision path's NaN handling assumes NaN is produced and
        # propagated rather than optimised away - which /fp:fast permits.
        #
        # The solution this build replaced used /fp:fast in all four
        # configurations, so "swap this for speed" is not a hypothetical. Written
        # explicitly, that change means deleting a stated decision instead of
        # filling a blank.
        /fp:precise
    )
else()
    # Clang and GCC across Linux, macOS, and Emscripten. The same strict
    # warning-as-error policy on engine-authored sources (T5).
    #
    # MSVC /W4 enables C4456-C4459 (variable shadowing) while permitting
    # constructor parameters that match data-member names (such as
    # Vector2I(int x, int y) : x(x), y(y) {}). Clang/AppleClang/Emscripten
    # -Wshadow matches that contract; GCC -Wshadow flags those constructors,
    # so GCC uses -Wshadow=local (which Clang rejects).
    target_compile_options(labrador_strict_warnings INTERFACE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
    )
    if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" OR CMAKE_CXX_COMPILER_ID STREQUAL "AppleClang")
        target_compile_options(labrador_strict_warnings INTERFACE -Wshadow)
    elseif(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_compile_options(labrador_strict_warnings INTERFACE -Wshadow=local)
    endif()
    target_compile_options(labrador_base_settings INTERFACE
        # Strict ISO C++20 (without GNU extensions) for both engine and consumer
        # targets linking labrador_settings.
        $<$<COMPILE_LANGUAGE:CXX>:-std=c++20>

        # /fp:precise, argued again rather than translated, because clang
        # has no switch that means it. Of what the MSVC build does not do,
        # reassociation and NaN elimination come under clang only with
        # -ffast-math or its parts, which this tree never asks for, and that
        # absence is the decision - the same deletion-not-blank argument as
        # above, made by this comment rather than by a flag. Contraction is
        # the one that is live: MSVC has left it to its own /fp:contract
        # switch since Visual Studio 2022, which this build does not pass,
        # and under clang it is ON by default. clang fuses a * b + c into
        # one fused multiply-add wherever the target has one, rounding once
        # where the source rounds twice. Core WebAssembly has no scalar FMA,
        # so it would change nothing there yet - and "nothing yet" is exactly
        # the inherited-default reasoning the MSVC block refuses. Off, stated.
        -ffp-contract=off
    )
endif()

# T6 makes a throw the engine's way of reporting failure, and Emscripten does
# not catch C++ exceptions unless asked: native WebAssembly exception handling,
# on both sides of the link.
#
# THE STACK IS THE ONE EVERY WINDOWS BUILD ALREADY HAS, 1 MiB, where
# Emscripten's default is 64 KiB. Code in this tree was written and measured
# against the larger one - LineSweeper's particle field holds its ten thousand
# particles inline and its tests build it as a local - and a smaller stack in
# one build would make "fits" a per-platform answer. The heap grows rather than
# being fixed, so running out of it is an allocation failure rather than an
# abort.
if(EMSCRIPTEN)
    target_compile_options(labrador_base_settings INTERFACE -fwasm-exceptions)
    target_link_options(labrador_base_settings INTERFACE
        -fwasm-exceptions
        -sSTACK_SIZE=1048576
        -sALLOW_MEMORY_GROWTH=1
    )
endif()

if(WIN32)
    target_compile_definitions(labrador_settings INTERFACE
        UNICODE _UNICODE
        WIN32 _WINDOWS
        NOMINMAX             # std::min/max, never the Windows.h macros
        WIN32_LEAN_AND_MEAN
    )
endif()
