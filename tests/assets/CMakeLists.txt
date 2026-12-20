# No rapidjson here. The assets module's public JSON type is JsonValue, and
# this target is the check that a client of the engine's loaders needs
# nothing but the engine.
labrador_add_test_suite(AssetsTests
    SOURCES
        asset_manifest_loader_tests.cpp
        grid_sheet_loader_tests.cpp
        json_tests.cpp
        json_writer_tests.cpp
        music_loader_tests.cpp
        resource_loader_tests.cpp
        sound_bank_loader_tests.cpp
        sprite_sheet_loader_tests.cpp
        string_table_text_tests.cpp
        truetype_font_loader_tests.cpp
    LINKS LabradorEngine
)
target_compile_definitions(AssetsTests PRIVATE
    LABRADOR_GRID_SHEET_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/grid_sheet/"
    LABRADOR_GRID_ANIMATION_DIRECTORY="${CMAKE_CURRENT_SOURCE_DIR}/../../samples/components/content/textures/"
    LABRADOR_RENDER_TEST_CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../render/content/"
    LABRADOR_AUDIO_TEST_CONTENT_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../audio/content/"
)

# Drawing recordings and loaded-atlas integration use null render only.
# The portable reader cases use metadata and create no renderer.
if(LABRADOR_RENDER_BACKEND STREQUAL "null")
    target_compile_definitions(AssetsTests PRIVATE LABRADOR_TEST_NULL_RENDER)
    target_sources(AssetsTests PRIVATE sprite_sheet_resource_tests.cpp)
endif()

if(LABRADOR_AUDIO_BACKEND STREQUAL "webaudio")
    target_compile_definitions(AssetsTests PRIVATE LABRADOR_TEST_WEBAUDIO)
endif()

if(LABRADOR_AUDIO_BACKEND STREQUAL "null" OR LABRADOR_AUDIO_BACKEND STREQUAL "webaudio" OR LABRADOR_AUDIO_BACKEND STREQUAL "sdl3")
    target_sources(AssetsTests PRIVATE wave_asset_tests.cpp)
endif()
