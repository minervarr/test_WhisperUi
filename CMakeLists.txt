# test_WhisperUi: unit tests (whisper_tests) and the debug-only UI snapshot tool (whisper_ui_capture).
# The application lives in a SIBLING repository (src_WhisperUi); documentation in doc_WhisperUi.
# Nothing is nested; override the paths with the cache variables.
#
#   cmake -S test_WhisperUi -B build -G Ninja && cmake --build build && ctest --test-dir build
#
# Before the first configure, src_WhisperUi needs its submodules and its sibling engines:
#   git -C ../src_WhisperUi submodule update --init --recursive
#       (whisper.cpp, soxr, first_party/src_AudioEngine -> + its libusb, assets/fonts)
#   first_party/src_VulkanCanvas (+ its bundled src_VulkanFontEngine) is a submodule of src_WhisperUi; the Wayland glue
#       and the capture runner come from the siblings test_VulkanCanvas/glue/linux and test_VulkanCanvas/capture,
#       min_text_size from test_VulkanFontEngine (its freetype submodule initialised)
#       (override with -DVK_CANVAS_DIR= -DFONT_ENGINE_DIR= -DWHISPER_LINUX_GLUE_DIR= -DWUI_CAPTURE_DIR=)
# No whisper model is needed by the tests (models are never versioned: <exe>/models/, WHISPER_MODEL_PATH
# or WHISPER_MODEL_DIR at runtime).
cmake_minimum_required(VERSION 3.22)
project(whisper_ui_cpp_tests LANGUAGES C CXX)

set(WUI_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src_WhisperUi" CACHE PATH
    "Path of the application repository (src_WhisperUi)")
set(WUI_DOC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../doc_WhisperUi" CACHE PATH
    "Path of the documentation repository (doc_WhisperUi); informational, no test needs it")

get_filename_component(WUI_SRC_DIR "${WUI_SRC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
get_filename_component(WUI_DOC_DIR "${WUI_DOC_DIR}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}")
if(NOT EXISTS "${WUI_SRC_DIR}/CMakeLists.txt" OR NOT EXISTS "${WUI_SRC_DIR}/core/settings.h")
  message(FATAL_ERROR
    "test_WhisperUi: the application (src_WhisperUi) was not found at '${WUI_SRC_DIR}'.\n"
    "Clone/place src_WhisperUi next to test_WhisperUi, or pass -DWUI_SRC_DIR=/path/to/src_WhisperUi.")
endif()

# The tests were built in the monolith's default build type chain; Debug is the default here, which also
# enables whisper_ui_capture exactly as in the original (it was Debug-only).
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# The application is built as a subproject: whisper_core, whisper_gui_lib, whisper_destilado, whisper_destilado_cli
# and the engines' targets (vk_canvas_*, app_shell*, ae_*, whisper, soxr). Same target names as the original.
# WHISPER_BUILD_GUI (default ON) is defined by src_WhisperUi: pass -DWHISPER_BUILD_GUI=OFF to build and test
# only whisper_core (no sibling engines needed).
set(WUI_LINUX_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../src_linux_WhisperUi" CACHE PATH "Linux application (src_linux_WhisperUi)")
add_subdirectory("${WUI_LINUX_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/app")
set(WUI_TESTS_DIR "${CMAKE_CURRENT_SOURCE_DIR}")

# --- whisper_tests (the only ctest of the original) ----------------------------
add_executable(whisper_tests
    ${WUI_TESTS_DIR}/tests/test_main.cpp
    ${WUI_TESTS_DIR}/tests/settings_test.cpp
    ${WUI_TESTS_DIR}/tests/gpu_devices_test.cpp
    ${WUI_TESTS_DIR}/tests/output_format_test.cpp
    ${WUI_TESTS_DIR}/tests/output_paths_test.cpp
    ${WUI_TESTS_DIR}/tests/transcribe_test.cpp
    ${WUI_TESTS_DIR}/tests/event_queue_test.cpp
    ${WUI_TESTS_DIR}/tests/capture_convert_test.cpp
    ${WUI_TESTS_DIR}/tests/file_reader_test.cpp
    ${WUI_TESTS_DIR}/tests/recorder_controller_test.cpp
    ${WUI_SRC_DIR}/gui/recorder_controller.cpp
)
target_link_libraries(whisper_tests PRIVATE whisper_core)
enable_testing()
add_test(NAME whisper_tests COMMAND whisper_tests)

# --- whisper_destilado_cli: headless end-to-end proof (developer CLI, moved here from the application) ---------
add_executable(whisper_destilado_cli ${WUI_TESTS_DIR}/cli/main.cpp)
target_link_libraries(whisper_destilado_cli PRIVATE whisper_core)

# --- whisper_ui_capture — headless PNG snapshots of every UI state (DEBUG ONLY, Linux) ----------
# Same as the original: not present in Release builds. Reads the same assets/ dir (shaders + font) as the app.
if (NOT WIN32 AND CMAKE_BUILD_TYPE STREQUAL "Debug" AND TARGET whisper_gui_lib)
    # the capture runner is developer tooling of the canvas: it lives in test_VulkanCanvas
    set(WUI_CAPTURE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../test_VulkanCanvas/capture" CACHE PATH "test_VulkanCanvas/capture")
    add_subdirectory(${WUI_CAPTURE_DIR} vk_canvas_capture)

    add_executable(whisper_ui_capture ${WUI_TESTS_DIR}/tools/ui_capture/main.cc)
    add_dependencies(whisper_ui_capture gui_shared_shaders gui_text_shaders gui_shared_compute_shaders gui_shaders)
    target_link_libraries(whisper_ui_capture PRIVATE
        whisper_gui_lib vk_canvas_capture vk_canvas_wayland)

    add_custom_command(TARGET whisper_ui_capture POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/assets/fonts
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${WUI_SRC_DIR}/assets/fonts/newcomputermodern/NewCM10-Book.otf
            ${CMAKE_BINARY_DIR}/assets/fonts/
    )
endif()

# --- Embed builds (-DWHISPER_EMBED_MODEL=ON): the same code-model/linker-layout rules the application applies
# to its own targets (see src_WhisperUi/CMakeLists.txt) must hold for the targets defined here.
if (WHISPER_EMBED_MODEL)
    foreach(_tgt whisper_tests whisper_destilado_cli whisper_ui_capture)
        if (TARGET ${_tgt})
            if (NOT APPLE AND (CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64"
                               OR CMAKE_SYSTEM_PROCESSOR MATCHES "aarch64|arm64"))
                target_compile_options(${_tgt} PRIVATE -mcmodel=large)
            endif()
            target_link_options(${_tgt} PRIVATE "-Wl,-T,${CMAKE_BINARY_DIR}/whisper_embed_layout.ld")
        endif()
    endforeach()
endif()
