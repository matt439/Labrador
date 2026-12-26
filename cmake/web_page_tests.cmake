# Emscripten browser-test configuration and page-test registration.
# Included by root CMakeLists.txt under if(PROJECT_IS_TOP_LEVEL).
#
# Split into two macros so labrador_configure_web_tests() sets Node link options
# and locates LABRADOR_TEST_BROWSER / LABRADOR_TEST_FIREFOX before
# add_subdirectory(tests), and labrador_register_web_page_tests() registers the
# sample, bundle, and Firefox page entries after all targets exist.

macro(labrador_configure_web_tests)
    # A browser build's tests run under Node, which ctest reaches through the
    # emulator Emscripten's toolchain sets. NODERAWFS hands them the real file
    # system, so a harness that loads "./content/" beside itself reads the
    # same files it reads on Windows, from the same build directory.
    if(EMSCRIPTEN)
        add_link_options(-sNODERAWFS=1 -sENVIRONMENT=node)

        # Protocol teardown has no browser or GPU dependency. In particular,
        # a page crash must preserve its failure instead of crashing the
        # runner on a command reply already in transit.
        add_test(NAME BrowserProtocolTests
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} --test
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/devtools.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/firefox_process.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/firefox_protocol.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/sample_key.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/sample_input_bridge.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/bundle_host.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/safari_protocol.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/page_harness.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/run_page.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/page_wait.test.mjs"
                "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/idbfs_mount.test.mjs"
        )
        # CI's longest run took 16.21 s (wasm-null; tests/CMakeLists.txt names
        # the runs).
        set_tests_properties(BrowserProtocolTests PROPERTIES TIMEOUT 120)

        # AND THE ONES NODE CANNOT RUN ARE PAGES, run in a headless Chromium
        # by tests/web/run_page.mjs: the render tests' two, which need
        # WebGL2 (the pixel page registered for standard, S3TC-hidden and
        # through-post runs, plus context loss with and without post), and
        # the window's, which needs a DOM to deliver input to - and each
        # sample's development page, registered at the end of this file. One
        # lookup for all of them, here, because the window's page is in
        # tests/app, the samples' are in samples/, and the render pages are
        # not built at all against the null backend.
        #
        # ABSENT RATHER THAN SKIPPED WHEN THERE IS NO BROWSER, for the reason
        # tests/render/CMakeLists.txt gives for RenderPixelTests' absence
        # under the null backend. A machine without Chrome builds the pages
        # and registers no entry, and says so here.
        # LABRADOR_TEST_BROWSER names any Chromium that speaks the protocol,
        # Edge included.
        find_program(LABRADOR_TEST_BROWSER
            NAMES chrome google-chrome google-chrome-stable chromium
                chromium-browser
            PATHS
                "$ENV{ProgramFiles}/Google/Chrome/Application"
                "$ENV{LOCALAPPDATA}/Google/Chrome/Application"
            NO_CMAKE_FIND_ROOT_PATH
            DOC "A Chromium browser to run a browser build's pages in"
        )
        if(NOT LABRADOR_TEST_BROWSER)
            message(STATUS "No Chromium found, so RenderPixelTests, "
                "RenderPixelTestsWithoutS3tc, RenderPixelTestsThroughPost, "
                "RenderContextLossTests, RenderContextLossWithPostTests, "
                "WebWindowTests, the samples' pages and LineSweeper's "
                "bundle/iframe/pacing pages are built and not registered with "
                "ctest. Set LABRADOR_TEST_BROWSER to run them.")
        endif()

        # A FIREFOX, FOR THE SAME PAGES OVER WEBDRIVER BIDI, by
        # tests/web/run_firefox.mjs: each sample's page, the window's,
        # LineSweeper's bundle page and the three FirefoxRenderPixelTests*
        # entries, registered at the end of this file.
        # Absent rather than skipped where configure finds none, as above.
        find_program(LABRADOR_TEST_FIREFOX
            NAMES firefox
            PATHS
                "$ENV{ProgramFiles}/Mozilla Firefox"
            NO_CMAKE_FIND_ROOT_PATH
            DOC "A Firefox to run a browser build's pages in over WebDriver BiDi"
        )
        if(NOT LABRADOR_TEST_FIREFOX)
            message(STATUS "No Firefox found, so the Firefox* page entries "
                "are not registered with ctest. Set LABRADOR_TEST_FIREFOX "
                "to run them.")
        endif()
        # Off by default: a Firefox on a machine with a GPU draws on it. On
        # a Windows machine without one, Firefox gives a page no WebGL2
        # context, and this passes the runner's --software-webgl, which puts
        # it on WARP (run_firefox.mjs says which preferences it writes).
        option(LABRADOR_FIREFOX_SOFTWARE_WEBGL
            "Run the Firefox* page entries on WARP, for a machine without a GPU" OFF)
    endif()
endmacro()

macro(labrador_register_web_page_tests)
    # EACH SAMPLE'S PAGE, LOADED AND QUIT, because the page is what a browser
    # build ships and nothing else here loads one: a content path the module
    # cannot find, a page that hands it no canvas or a callback it never
    # gives would otherwise first show on a live site. Each entry serves the
    # built development page, waits for its frames, presses the keys that
    # are the sample's own way out, and passes when Module.onQuit is called;
    # a console error, a browser warning or Module.onError fails it
    # (run_page.mjs says exactly what). Registered here rather than in each
    # sample's folder because minimal's is the template a new project
    # copies, and the runner is this repository's, not the project's.
    if(EMSCRIPTEN AND LABRADOR_TEST_BROWSER)
        # Every page entry this file registers: run_page.mjs serving PAGE, with the
        # runner's TIMEOUT in seconds (60 unless given), and every argument
        # after ARGS passed to the runner as it is.
        function(labrador_page_test name)
            cmake_parse_arguments(PARSE_ARGV 1 page "" "PAGE;TIMEOUT" "ARGS")
            if(NOT page_PAGE)
                message(FATAL_ERROR "labrador_page_test(${name}) names no PAGE.")
            endif()
            if(NOT page_TIMEOUT)
                set(page_TIMEOUT 60)
            endif()
            add_test(NAME ${name}
                COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR}
                    "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/run_page.mjs"
                    --browser "${LABRADOR_TEST_BROWSER}"
                    --page "${page_PAGE}"
                    --timeout ${page_TIMEOUT}
                    ${page_ARGS}
            )
            math(EXPR ctest_timeout "${page_TIMEOUT} + 30")
            set_tests_properties(${name} PROPERTIES TIMEOUT ${ctest_timeout})
        endfunction()
        # A sample's development page, quit by its own keys. Arguments after
        # quit_keys are passed to the runner as they are.
        # Firefox and Safari press each sample's keys from SAMPLES in
        # tests/web/page_harness.mjs; page_harness.test.mjs fails
        # when an entry below and that table disagree.
        function(labrador_sample_page_test name target quit_keys)
            labrador_page_test(${name} PAGE "$<TARGET_FILE:${target}>"
                ARGS --quit-keys "${quit_keys}" ${ARGN})
        endfunction()
        # The pause menu: RESUME, RESTART, COLOURS, QUIT. The page reports
        # which particle field it made from prefers-reduced-motion, once for
        # each value emulated, since a CI runner's own setting may be either.
        labrador_sample_page_test(LineSweeperPageTests LineSweeperSample
            "Escape,ArrowDown,ArrowDown,ArrowDown,Enter"
            --sample-input fixed-step
            --emulate-media "prefers-reduced-motion=no-preference"
            --expect-console "LineSweeper: motion full")
        labrador_sample_page_test(LineSweeperReducedMotionPageTests
            LineSweeperSample "Escape,ArrowDown,ArrowDown,ArrowDown,Enter"
            --sample-input fixed-step
            --emulate-media "prefers-reduced-motion=reduce"
            --expect-console "LineSweeper: motion reduced")
        # On COLOURS, left steps back (wrapping from STANDARD to tritan),
        # right steps on, and Enter steps on (wrapping back to STANDARD) and
        # keeps the menu open: standard, tritan, deutan, tritan, standard,
        # protan. Had left or right moved the cursor instead, Enter would
        # land on another row. QUIT then closes the menu, and the match logs
        # the palette it was left in before it quits.
        labrador_sample_page_test(LineSweeperPalettePageTests
            LineSweeperSample
            "Escape,ArrowDown,ArrowDown,ArrowLeft,ArrowLeft,ArrowRight,Enter,Enter,ArrowDown,Enter"
            --sample-input fixed-step
            --expect-console "LineSweeper: palette Protanomaly / Protanopia")
        labrador_page_test(LineSweeperPointerPageTests
            PAGE "$<TARGET_FILE:LineSweeperSample>"
            ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/samples/linesweeper/web/pointer_input.mjs")
        labrador_sample_page_test(LocalMultiplayerPageTests
            LocalMultiplayerSample "Escape")
        # Escape asks, and Enter answers yes.
        labrador_sample_page_test(MinimalPageTests MinimalSample
            "Escape,Enter")
        # The same page with its .wasm answered 404, a failure the engine
        # never runs to report: the page's own line must replace "Loading..."
        # and the loader's console error must still arrive
        # (tests/web/load_failure_input.mjs). The six development
        # pages carry the same lines; this drives the template's.
        labrador_page_test(MinimalLoadFailurePageTests
            PAGE "$<TARGET_FILE:MinimalSample>"
            ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/load_failure_input.mjs")
        labrador_sample_page_test(CollisionPageTests CollisionSample "KeyO,KeyO,Escape")
        # A grants activation and plays the direct WAV. S stops any loop;
        # Escape grants no activation and is only the way out. When Web Audio
        # is built, playback_input.mjs observes the native graph, decoded WAV
        # buffer, and natural source end in Chromium.
        if(NOT LABRADOR_AUDIO_BACKEND STREQUAL "null")
            labrador_page_test(AudioPageTests
                PAGE "$<TARGET_FILE:AudioSample>"
                ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/audio/webaudio/playback_input.mjs")
        else()
            labrador_sample_page_test(AudioPageTests AudioSample "KeyA,KeyS,Escape")
        endif()
        # Navigate settings, request an animation restart, then quit. A browser can
        # consume Escape to leave full screen, so send a second press for the gallery.
        # This checks page loading/drawing/exit, without reading the rows or frames.
        # ComponentsTests covers widget/playback behavior, not these bindings.
        labrador_sample_page_test(ComponentsPageTests ComponentsGallery
            "ArrowDown,ArrowDown,ArrowLeft,ArrowUp,ArrowRight,KeyR,Escape,Escape")
        # The same gallery by mouse and emulated touch: a slider dragged and
        # clamped, a release off the pressed row, a tap on a value, and Quit
        # tapped (samples/components/web/pointer_input.mjs).
        labrador_page_test(ComponentsPointerPageTests
            PAGE "$<TARGET_FILE:ComponentsGallery>"
            ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/samples/components/web/pointer_input.mjs")
        labrador_page_test(ComponentsTextPageTests
            PAGE "$<TARGET_FILE:ComponentsGallery>"
            ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/samples/components/web/text_field_input.mjs")
        labrador_page_test(ComponentsRebindingPageTests
            PAGE "$<TARGET_FILE:ComponentsGallery>"
            ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/samples/components/web/rebinding_input.mjs")

        # The packaged host page mounts an ES-module factory on a click,
        # rather than exposing the development shell's Module. Its driver
        # exercises real instances, quit/replay, the touch gate and recovery
        # UI. Context-loss coverage needs the rasterizing browser build.
        if(NOT LABRADOR_RENDER_BACKEND STREQUAL "null")
            # The pointer and palette checks also read pixels. Give each its
            # own turn on the rasterizer when the bundle runs in parallel.
            set_tests_properties(LineSweeperPalettePageTests LineSweeperPointerPageTests PROPERTIES
                RESOURCE_LOCK linesweeper_frame_timing)
            labrador_page_test(LineSweeperBundlePageTests
                PAGE "${CMAKE_BINARY_DIR}/web-dist/linesweeper/index.html"
                TIMEOUT 120
                ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/bundle_input.mjs")
            # The longest page test, so ctest starts it first rather than in
            # registration order; and never beside the pacing page, which
            # times frames on the same software rasteriser. Run together on a
            # loaded runner the two ran two to three times their usual time
            # and timed out (jobs 125764194088, 126339685291).
            set_tests_properties(LineSweeperBundlePageTests PROPERTIES
                COST 1000 RESOURCE_LOCK linesweeper_frame_timing)
            labrador_page_test(LineSweeperIframePageTests
                PAGE "${CMAKE_BINARY_DIR}/web-dist/linesweeper/index.html"
                TIMEOUT 120
                ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/iframe_input.mjs")
            set_tests_properties(LineSweeperIframePageTests PROPERTIES
                RESOURCE_LOCK linesweeper_frame_timing)
            # The site's own page for the same bundle, from a checkout of the
            # host repository after its sync-demo: the page is the host's, so
            # it is registered only when configure is given that checkout's
            # public/ folder, which the run serves whole for the page's fonts.
            set(LABRADOR_HOST_SITE "" CACHE PATH
                "A host site checkout's public/ folder, holding demo/linesweeper/index.html; registers LineSweeperHostPageTests")
            if(LABRADOR_HOST_SITE)
                labrador_page_test(LineSweeperHostPageTests
                    PAGE "${LABRADOR_HOST_SITE}/demo/linesweeper/index.html"
                    TIMEOUT 120
                    ARGS --root "${LABRADOR_HOST_SITE}"
                        --input "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/host_input.mjs")
            endif()
            # Release-only instrument acceptance: completed CPU-frame rows
            # and exact fixture counts, without a physical pacing verdict.
            if(CMAKE_BUILD_TYPE STREQUAL "Release")
                labrador_page_test(LineSweeperPacingPageTests
                    PAGE "$<TARGET_FILE:LineSweeperSample>"
                    ARGS --input "${CMAKE_CURRENT_SOURCE_DIR}/tools/web_pacing/page_input.mjs")
                set_tests_properties(LineSweeperPacingPageTests PROPERTIES
                    RESOURCE_LOCK linesweeper_frame_timing)
            endif()
        endif()
    endif()

    # THE SAME PAGES IN FIREFOX, over WebDriver BiDi rather than DevTools
    # (tests/web/run_firefox.mjs says what each run requires and
    # what it does not claim). Each sample's page is loaded, drawn and quit
    # by its own keys; the window's page runs window_input.mjs's sequence;
    # the bundle page is played, its context lost and restored, quit and
    # played again with bundle_page.mjs's assertions. The pixel page compares
    # readback with the same goldens under each of its three configurations.
    # Only with a rasterizing backend. Named Firefox* so the CI steps that run
    # Chromium's pages can leave them out.
    if(EMSCRIPTEN AND LABRADOR_TEST_FIREFOX
        AND NOT LABRADOR_RENDER_BACKEND STREQUAL "null")
        set(labrador_firefox_runner
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/web/run_firefox.mjs")
        set(labrador_firefox_software_webgl "")
        if(LABRADOR_FIREFOX_SOFTWARE_WEBGL)
            set(labrador_firefox_software_webgl --software-webgl)
        endif()
        set(labrador_firefox_samples
            linesweeper minimal collision audio local_multiplayer components)
        set(labrador_firefox_names
            LineSweeper Minimal Collision Audio LocalMultiplayer Components)
        foreach(sample name IN ZIP_LISTS
                labrador_firefox_samples labrador_firefox_names)
            add_test(NAME Firefox${name}PageTests
                COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${labrador_firefox_runner}"
                    --browser "${LABRADOR_TEST_FIREFOX}"
                    --build-dir "${CMAKE_BINARY_DIR}"
                    --sample ${sample}
                    --timeout 60
                    ${labrador_firefox_software_webgl}
            )
            set_tests_properties(Firefox${name}PageTests PROPERTIES TIMEOUT 90)
        endforeach()
        add_test(NAME FirefoxWebWindowTests
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${labrador_firefox_runner}"
                --browser "${LABRADOR_TEST_FIREFOX}"
                --build-dir "${CMAKE_BINARY_DIR}"
                --test WebWindowTests
                --timeout 60
                ${labrador_firefox_software_webgl}
        )
        set_tests_properties(FirefoxWebWindowTests PROPERTIES TIMEOUT 90)
        foreach(pixel_test RenderPixelTests RenderPixelTestsWithoutS3tc RenderPixelTestsThroughPost)
            add_test(NAME Firefox${pixel_test}
                COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${labrador_firefox_runner}"
                    --browser "${LABRADOR_TEST_FIREFOX}"
                    --build-dir "${CMAKE_BINARY_DIR}"
                    --test ${pixel_test}
                    --timeout 120
                    ${labrador_firefox_software_webgl}
            )
            set_tests_properties(Firefox${pixel_test} PROPERTIES TIMEOUT 150)
        endforeach()
        add_test(NAME FirefoxLineSweeperBundlePageTests
            COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} "${labrador_firefox_runner}"
                --browser "${LABRADOR_TEST_FIREFOX}"
                --bundle "${CMAKE_BINARY_DIR}/web-dist/linesweeper"
                --timeout 120
                ${labrador_firefox_software_webgl}
        )
        # Never beside the other LineSweeper pages that time frames on the
        # same software rasteriser, for the reason Chromium's bundle entry gives.
        set_tests_properties(FirefoxLineSweeperBundlePageTests PROPERTIES
            TIMEOUT 180 COST 900 RESOURCE_LOCK linesweeper_frame_timing)
    endif()
endmacro()
