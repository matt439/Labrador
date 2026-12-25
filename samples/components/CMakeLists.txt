# Components: small pieces a game copies rather than links - see README.md.
#
# The components themselves are a static library only so that the gallery and
# the tests compile them once. A game that takes one copies its .h and .cpp
# into its own tree and lists them there; nothing outside this folder links
# ComponentsExample.
add_library(ComponentsExample STATIC
    animation_preview.cpp nine_slice.cpp option_row.cpp pointer_capture.cpp
    shape_outline.cpp slider.cpp text_field.cpp binding_row.cpp
    binding_label.cpp touch_button.cpp touch_stick.cpp)
target_link_libraries(ComponentsExample PUBLIC LabradorEngine labrador_settings)

set(components_texture_files
    "${CMAKE_CURRENT_SOURCE_DIR}/content/textures/panel.dds"
    "${CMAKE_CURRENT_SOURCE_DIR}/content/textures/animation_preview.dds"
    "${CMAKE_CURRENT_SOURCE_DIR}/content/textures/animation_preview.json"
    "${CMAKE_CURRENT_SOURCE_DIR}/content/textures/animation_preview.LICENSE.txt"
)

if(EMSCRIPTEN)
    add_executable(ComponentsGallery gallery/main_web.cpp gallery/gallery_state.cpp
        gallery/gallery_text.cpp gallery/gallery_binding.cpp gallery/gallery_bindings.cpp
        gallery/gallery_settings.cpp gallery/touch_demo_state.cpp)
    target_link_libraries(ComponentsGallery PRIVATE ComponentsExample labrador_settings)

    # The gallery and tests use the same texture-folder paths in the module.
    set_target_properties(ComponentsGallery PROPERTIES SUFFIX ".html")
    target_link_options(ComponentsGallery PRIVATE
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json@/manifest.json"
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/content/textures@/textures"
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts@/fonts"
        "SHELL:--shell-file ${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        -sENVIRONMENT=web
    )
    set_property(TARGET ComponentsGallery APPEND PROPERTY LINK_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
        ${components_texture_files}
        "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts/jetbrains_mono_bold_16.spritefont"
    )
else()
    if(WIN32)
        # The template's DPI awareness declaration (samples/minimal/dpi_aware.manifest).
        add_executable(ComponentsGallery WIN32 gallery/main.cpp gallery/gallery_state.cpp
            gallery/gallery_text.cpp gallery/gallery_binding.cpp gallery/gallery_bindings.cpp
            gallery/gallery_settings.cpp gallery/touch_demo_state.cpp
            "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/dpi_aware.manifest")
    else()
        add_executable(ComponentsGallery gallery/main.cpp gallery/gallery_state.cpp
            gallery/gallery_text.cpp gallery/gallery_binding.cpp gallery/gallery_bindings.cpp
            gallery/gallery_settings.cpp gallery/touch_demo_state.cpp)
    endif()
    target_link_libraries(ComponentsGallery PRIVATE ComponentsExample labrador_settings)

    # Reuse the minimal sample's font. The white texel the bars are drawn from
    # is the engine's own (white_texture_name); the panel and animation atlas
    # belong to this sample. This is the single copy owner for gallery/tests.
    add_custom_target(components_content ALL
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/content/manifest.json"
            "$<TARGET_FILE_DIR:ComponentsGallery>/manifest.json"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/content/textures"
            "$<TARGET_FILE_DIR:ComponentsGallery>/textures"
        COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/../minimal/content/fonts"
            "$<TARGET_FILE_DIR:ComponentsGallery>/fonts"
        VERBATIM
    )
    add_dependencies(ComponentsGallery components_content)
endif()

# Widget/timing cases use in-memory content. Reader cases use the delivered
# DDS/JSON. Null recorder cases use no window; the native-null gallery cases
# use a hidden window, with neither an Application loop nor an API device.
labrador_find_package(doctest)
add_executable(ComponentsTests
    tests/animation_preview_tests.cpp
    tests/animation_preview_content_tests.cpp
    tests/nine_slice_tests.cpp
    tests/option_row_tests.cpp
    tests/pointer_capture_tests.cpp
    tests/shape_outline_tests.cpp
    tests/slider_tests.cpp
    tests/text_field_tests.cpp
    tests/binding_row_tests.cpp
    gallery/gallery_bindings.cpp
    tests/gallery_bindings_tests.cpp
    gallery/gallery_settings.cpp
    tests/gallery_settings_tests.cpp
    tests/binding_label_tests.cpp
    tests/touch_button_tests.cpp
    tests/touch_stick_tests.cpp
    tests/test_main.cpp
)
target_link_libraries(ComponentsTests PRIVATE
    ComponentsExample doctest::doctest labrador_settings)
if(LABRADOR_RENDER_BACKEND STREQUAL "null")
    target_sources(ComponentsTests PRIVATE tests/shape_outline_null_tests.cpp)
endif()
if(NOT EMSCRIPTEN AND LABRADOR_RENDER_BACKEND STREQUAL "null")
    target_sources(ComponentsTests PRIVATE tests/animation_preview_null_tests.cpp
        tests/text_field_null_tests.cpp tests/widget_draw_null_tests.cpp)
endif()
if(NOT EMSCRIPTEN
    AND LABRADOR_RENDER_BACKEND STREQUAL "null"
    AND LABRADOR_AUDIO_BACKEND STREQUAL "null")
    target_sources(ComponentsTests PRIVATE tests/gallery_touch_tests.cpp gallery/touch_demo_state.cpp
        gallery/gallery_state.cpp gallery/gallery_text.cpp gallery/gallery_binding.cpp)
endif()
if(LABRADOR_WINDOW_BACKEND STREQUAL "win32"
    AND LABRADOR_RENDER_BACKEND STREQUAL "null"
    AND LABRADOR_AUDIO_BACKEND STREQUAL "null")
    target_sources(ComponentsTests PRIVATE tests/gallery_animation_tests.cpp
        tests/gallery_pointer_tests.cpp tests/gallery_text_tests.cpp tests/gallery_binding_tests.cpp)
endif()
if(TARGET components_content)
    add_dependencies(ComponentsTests components_content)
endif()
# Node runs the shared readers against the same texture-folder contents.
if(EMSCRIPTEN)
    target_link_options(ComponentsTests PRIVATE
        -sENVIRONMENT=node
        "SHELL:--embed-file ${CMAKE_CURRENT_SOURCE_DIR}/content/textures@/textures"
    )
    set_property(TARGET ComponentsTests APPEND PROPERTY LINK_DEPENDS
        ${components_texture_files})
endif()
add_test(NAME ComponentsTests COMMAND ComponentsTests)
set_tests_properties(ComponentsTests PROPERTIES TIMEOUT 60)
