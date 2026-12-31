# The JUCE shell: one AudioProcessor, built as a standalone app.
# Plugin formats later: add them to FORMATS (VST3; CLAP needs an extension).
juce_add_plugin(BackingtrackApp
    COMPANY_NAME "Backingtrack Generator"
    BUNDLE_ID com.backingtrackgenerator.app
    PLUGIN_MANUFACTURER_CODE Btgn
    PLUGIN_CODE Btg1
    FORMATS Standalone
    PRODUCT_NAME "Backingtrack Generator"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE
    NEEDS_CURL FALSE)

target_sources(BackingtrackApp PRIVATE PluginProcessor.cpp PluginEditor.cpp Storage.cpp StandaloneApp.cpp WaveRenderer.cpp SongSound.cpp AvExport.cpp ExportFrame.cpp MediaWriter.cpp Tone3000.cpp NamLibrary.cpp)

get_filename_component(BTG_REPO_ROOT "${CMAKE_SOURCE_DIR}/.." ABSOLUTE)

target_compile_definitions(BackingtrackApp
    PUBLIC
        JUCE_WEB_BROWSER=1
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 # StandaloneApp.cpp: its settings file in the storage's folder
    PRIVATE
        # the repository's packs (native/assets/samples) and pages: where appFolder (PluginProcessor.cpp) looks last, while developing.
        # shortcut: the build machine's paths built into the program, read where it has no folder of its own beside it, upgrade: when the program
        # is never run without its folder
        BTG_REPO_PACKS_DIR="${BTG_REPO_ROOT}/native/assets/samples"
        BTG_APP_UI="${CMAKE_CURRENT_SOURCE_DIR}/ui")

# What the app reads at run time, beside the program at every build (a custom target is never up to date): the pages anew, so that a file removed
# from native/app/ui goes; the packs (66 MB) and the beat model only where they differ.
set(btg_app_dir $<TARGET_FILE_DIR:BackingtrackApp_Standalone>)
# The model (native/tools/get-models.mjs, which native/build.ps1 runs before it configures; not in the repository) is looked for at every build,
# not when CMake configured: copy-model.cmake copies it, or says in one line that the folder has no beat model (the build goes on).
if(BTG_BEAT_MODEL)
    set(btg_copy_model COMMAND ${CMAKE_COMMAND} -DMODEL=${CMAKE_SOURCE_DIR}/models/beat_this.onnx -DTO=${btg_app_dir}/models -P ${CMAKE_CURRENT_SOURCE_DIR}/copy-model.cmake)
endif()
# Microsoft's C++ runtime, which the program and onnxruntime.dll import and a machine without the Visual C++ Redistributable lacks: the files of
# Visual Studio's own redistributable (VC/Redist/MSVC/<version>/x64/Microsoft.VC*.CRT, release files only). Only what the folder imports, directly
# or through each other (native/tools/imports-check.mjs, run by package-check.mjs, tells when that changes).
# shortcut: MSVC only; a Linux or macOS package would need its own answer (the system's libstdc++ / libc++, or an RPATH), upgrade: when one is built.
if(MSVC)
    set(CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS_SKIP TRUE) # only the list of paths, no install rule
    include(InstallRequiredSystemLibraries)
    foreach(btg_lib IN LISTS CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS)
        if(btg_lib MATCHES "/(msvcp140|msvcp140_1|vcruntime140|vcruntime140_1)\\.dll$")
            list(APPEND btg_runtime ${btg_lib})
        endif()
    endforeach()
    list(LENGTH btg_runtime btg_runtime_count)
    if(NOT btg_runtime_count EQUAL 4)
        message(FATAL_ERROR "Visual Studio's redistributable gave ${btg_runtime_count} of the 4 runtime files the program imports (CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS: ${CMAKE_INSTALL_SYSTEM_RUNTIME_LIBS}). Install Visual Studio's component with the C++ redistributable (\"MSVC v14x x64/x86 build tools\"), or configure without the app: -DBTG_BUILD_APP=OFF (native\\build.ps1 -NoApp).")
    endif()
    set(btg_copy_runtime COMMAND ${CMAKE_COMMAND} -E copy_if_different ${btg_runtime} ${btg_app_dir})
endif()
add_custom_target(btg_app_files ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${btg_app_dir}/ui
    COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_CURRENT_SOURCE_DIR}/ui ${btg_app_dir}/ui
    COMMAND ${CMAKE_COMMAND} -E copy_directory_if_different ${BTG_REPO_ROOT}/native/assets/samples ${btg_app_dir}/samples
    ${btg_copy_model}
    ${btg_copy_runtime}
    VERBATIM)
add_dependencies(btg_app_files BackingtrackApp_Standalone)
if(BTG_BEAT_MODEL)
    target_link_libraries(BackingtrackApp PRIVATE btg_beats)
    if(WIN32) # next to the program itself, which is the target JUCE derives from the plugin
        add_custom_command(TARGET BackingtrackApp_Standalone POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:btg_onnxruntime> $<TARGET_FILE_DIR:BackingtrackApp_Standalone>)
    endif()
endif()

target_link_libraries(BackingtrackApp
    PRIVATE
        btg_core
        btg_platform
        juce::juce_audio_utils
        juce::juce_gui_extra
        juce::juce_cryptography
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# The app's storage on its own (Storage.h): the rules of read and write and the abort test of Review Focus 3, which starts this program again.
juce_add_console_app(btg_storage_tests PRODUCT_NAME "btg_storage_tests")
target_sources(btg_storage_tests PRIVATE StorageTests.cpp Storage.cpp)
target_compile_definitions(btg_storage_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(btg_storage_tests
    PRIVATE
        btg_core
        juce::juce_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME storage COMMAND btg_storage_tests)

# The NAM collection on its own (NamLibrary.h): reading, names, changes, a held file, the move-in of the old profiles. The models are NAM's examples.
juce_add_console_app(btg_namlib_tests PRODUCT_NAME "btg_namlib_tests")
target_sources(btg_namlib_tests PRIVATE NamLibraryTests.cpp NamLibrary.cpp Storage.cpp)
target_compile_definitions(btg_namlib_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0 BTG_NAM_EXAMPLES="${FETCHCONTENT_BASE_DIR}/nam-src/example_models")
target_link_libraries(btg_namlib_tests
    PRIVATE
        btg_core
        juce::juce_core
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME namlib COMMAND btg_namlib_tests)

# The export's own parts (AvExport.h): the MP3 and MP4 writer read back with the system's reader, the video's picture at known places (with the
# app's fonts), the sound on several threads against one engine.
juce_add_console_app(btg_export_tests PRODUCT_NAME "btg_export_tests")
target_sources(btg_export_tests PRIVATE ExportTests.cpp ExportFrame.cpp MediaWriter.cpp SongSound.cpp WaveRenderer.cpp)
target_compile_definitions(btg_export_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0
    BTG_NAM_EXAMPLES="${FETCHCONTENT_BASE_DIR}/nam-src/example_models" BTG_SAMPLES="${CMAKE_SOURCE_DIR}/assets/samples")
target_link_libraries(btg_export_tests
    PRIVATE
        btg_core
        juce::juce_audio_basics
        juce::juce_graphics
        juce::juce_events
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME export COMMAND btg_export_tests ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/fonts ${CMAKE_SOURCE_DIR}/core/tests/track-funk.json)

# The device the sound follows (DefaultDevice.h), on made-up devices.
juce_add_console_app(btg_device_tests PRODUCT_NAME "btg_device_tests")
target_sources(btg_device_tests PRIVATE DefaultDeviceTests.cpp)
target_compile_definitions(btg_device_tests PRIVATE JUCE_USE_CURL=0 JUCE_WEB_BROWSER=0)
target_link_libraries(btg_device_tests
    PRIVATE
        juce::juce_audio_devices
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
add_test(NAME device COMMAND btg_device_tests)

# The app's pages (native/app/ui) load nothing from outside their folder (native/tools/ui-imports.mjs).
if(NODE)
    add_test(NAME ui_imports COMMAND ${NODE} ${CMAKE_SOURCE_DIR}/tools/ui-imports.mjs)
endif()
