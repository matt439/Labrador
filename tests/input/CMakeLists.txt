labrador_add_test_suite(InputTests
    SOURCES
        deadzone_tests.cpp
        direction_tests.cpp
        gamepad_tests.cpp
        keyboard_tests.cpp
        mouse_tests.cpp
        scripted_gamepad_source_tests.cpp
        touch_tests.cpp
        vibration_tests.cpp
    LINKS LabradorEngine
)

# The browser pad's translation, which Node can reach with no Gamepad API, and
# its rumble transport, driven against a fake navigator.getGamepads() that
# web/web_vibration_tests.cpp installs for each case. Compiled only where that
# backend is.
if(LABRADOR_INPUT_BACKEND STREQUAL "web")
    target_sources(InputTests PRIVATE
        web/standard_gamepad_tests.cpp
        web/scripted_no_api_tests.cpp
        web/web_vibration_tests.cpp)
endif()

# The SDL3 pad's translation and slot table, the parts of engine/input/sdl3/
# that need no physical pad. It includes SDL3 headers for the SDL_Gamepad
# constants and types, so it finds the package the engine links PRIVATE.
if(LABRADOR_INPUT_BACKEND STREQUAL "sdl3")
    find_package(SDL3 CONFIG REQUIRED)
    target_sources(InputTests PRIVATE sdl3/sdl_gamepad_tests.cpp)
    target_link_libraries(InputTests PRIVATE SDL3::SDL3)
endif()
