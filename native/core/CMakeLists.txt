# The core: generator, sampler and engine, analysis. No JUCE, no platform code.
include(FetchContent)
set(JSON_BuildTests OFF CACHE INTERNAL "")
FetchContent_Declare(json
    URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(json)

# Time stretching for loaded tracks (another speed at the same pitch): header-only, MIT, pinned.
# Declared in this order: signalsmith-stretch looks for the target signalsmith-linear and fetches it itself otherwise.
FetchContent_Declare(signalsmith-linear
    URL https://github.com/Signalsmith-Audio/linear/archive/refs/tags/0.6.6.tar.gz
    URL_HASH SHA256=e6d6a914189894fd728111b2a3209445ecd065aa9a5c1958f41b64ac3cef8b32
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(signalsmith-stretch
    URL https://github.com/Signalsmith-Audio/signalsmith-stretch/archive/88061fd4eda56a2353c5d65c74aa3f4ccf76f9da.tar.gz
    URL_HASH SHA256=4dc468e46f208415ca66567cacfd8fb22b01d321fcdb4c2452278fee2426b09d
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(signalsmith-linear signalsmith-stretch)

# NAM amp models (NeuralAmpModelerCore, MIT) and its linear algebra (Eigen, MPL-2.0), pinned. The core's json.hpp is ours (the same 3.12.0).
FetchContent_Declare(nam
    URL https://github.com/sdatkinson/NeuralAmpModelerCore/archive/refs/tags/v0.6.2.tar.gz
    URL_HASH SHA256=c5431689c06970f4314d7457558b0de6a399a7a2ec373cd9c41a3a28517ed4af
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_Declare(eigen
    URL https://gitlab.com/libeigen/eigen/-/archive/5.0.1/eigen-5.0.1.tar.gz
    URL_HASH SHA256=e9c326dc8c05cd1e044c71f30f1b2e34a6161a3b6ecf445d56b53ff1669e3dec
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_GetProperties(nam)
if(NOT nam_POPULATED)
    FetchContent_Populate(nam)
endif()
FetchContent_GetProperties(eigen)
if(NOT eigen_POPULATED)
    FetchContent_Populate(eigen) # headers only: Eigen's own CMake builds tests and docs we do not want
endif()
file(GLOB btg_nam_sources ${nam_SOURCE_DIR}/NAM/*.cpp ${nam_SOURCE_DIR}/NAM/*/*.cpp)
list(FILTER btg_nam_sources EXCLUDE REGEX "/a2_fast\\.cpp$") # ours instead: the same with a fast path for AVX2
add_library(btg_nam STATIC ${btg_nam_sources} src/nam_a2_fast.cpp)
target_include_directories(btg_nam SYSTEM PUBLIC ${nam_SOURCE_DIR} ${eigen_SOURCE_DIR} ${json_SOURCE_DIR}/single_include/nlohmann)
target_compile_definitions(btg_nam PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST EIGEN_MPL2_ONLY PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN) # EIGEN_MPL2_ONLY: a part of Eigen under another licence does not compile
target_compile_features(btg_nam PUBLIC cxx_std_20)
# The models register their parsers in static initialisers: whoever links btg_nam takes it whole (LINK_LIBRARY:WHOLE_ARCHIVE), or none is found
if(MSVC)
    target_compile_options(btg_nam PRIVATE /O2 /W0 /bigobj)
endif()

# FLAC decoder for the sample packs: one header, pinned to a commit.
set(dr_libs_dir ${CMAKE_BINARY_DIR}/dr_libs)
set(dr_libs_url https://raw.githubusercontent.com/mackron/dr_libs/c2d31fed078120f67263fd36237c0dcaae6bc07b)
file(DOWNLOAD ${dr_libs_url}/dr_flac.h ${dr_libs_dir}/dr_flac.h EXPECTED_HASH SHA256=bd569c910a7c465e481fd50af84e2871e81e2154e30ac510d98f953cc0d5a546)
# MP3 and WAV for loaded tracks (src/decode.cpp): the app and the analysis tool decode the same way
file(DOWNLOAD ${dr_libs_url}/dr_mp3.h ${dr_libs_dir}/dr_mp3.h EXPECTED_HASH SHA256=0bf9ae11a1cae49283ad80143de77358aff4f74cdf42d49effc5ae115f5f11cf)
file(DOWNLOAD ${dr_libs_url}/dr_wav.h ${dr_libs_dir}/dr_wav.h EXPECTED_HASH SHA256=7c9660d75361ad6175e6217c63a1075c9512445c06bc951197fc479179f76b39)

# The data tables of data/*.json as bytes in the library. They are sources: edited by hand (they were once written from the web app).
# A byte array, not a string literal: MSVC caps string literals at 16 KB.
foreach(data grooves sound music collation)
    set(data_file ${CMAKE_CURRENT_SOURCE_DIR}/data/${data}.json)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${data_file})
    file(READ ${data_file} data_hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," data_bytes "${data_hex}")
    file(CONFIGURE OUTPUT ${data}_bytes.cpp CONTENT
"extern const unsigned char btg_${data}_json[] = {${data_bytes}};
extern const unsigned int btg_${data}_json_size = sizeof(btg_${data}_json);
" @ONLY)
endforeach()

add_library(btg_core STATIC
    src/generator.cpp
    src/band.cpp
    src/band_rock.cpp
    src/band_reggae_country.cpp
    src/band_soft.cpp
    src/band_synth.cpp
    src/band_ballad.cpp
    src/band_lofi.cpp
    src/band_metal.cpp
    src/band_jazz.cpp
    src/band_funk_blues.cpp
    src/keys.cpp
    src/drone.cpp
    src/sequence.cpp
    src/shapes.cpp
    src/articulation.cpp
    src/articulation_harmony.cpp
    src/organ.cpp
    src/lead.cpp
    src/percussion.cpp
    src/pack.cpp
    src/engine.cpp
    src/sampler.cpp
    src/sound_model.cpp
    src/convolver.cpp
    src/compressor.cpp
    src/guitar_fx.cpp
    src/amp_model.cpp
    src/amp_probe.cpp
    src/nam_amp.cpp
    src/tape.cpp
    src/mod_fx.cpp
    src/osc.cpp
    src/param.cpp
    src/patch.cpp
    src/modeld.cpp
    src/synth_values.cpp
    src/voices/classic.cpp
    src/voices/drums.cpp
    src/voices/epiano.cpp
    src/voices/organ.cpp
    src/voices/organ_chain.cpp
    src/voices/percussion.cpp
    src/voices/string.cpp
    src/voices/modeld.cpp
    src/string_model.cpp
    src/analysis.cpp
    src/file_player.cpp
    src/decode.cpp
    src/dr_flac_impl.cpp
    src/sound_data.cpp
    src/track.cpp
    src/harmony.cpp
    src/guide.cpp
    src/form_roll.cpp
    src/form_edit.cpp
    src/timbre.cpp
    src/session.cpp
    src/profiles.cpp
    src/profile_tree.cpp
    src/lanes.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/grooves_bytes.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/sound_bytes.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/music_bytes.cpp
    ${CMAKE_CURRENT_BINARY_DIR}/collation_bytes.cpp)
target_include_directories(btg_core PUBLIC include PRIVATE ${dr_libs_dir})
target_link_libraries(btg_core PRIVATE nlohmann_json::nlohmann_json signalsmith-stretch)
target_link_libraries(btg_core PUBLIC "$<LINK_LIBRARY:WHOLE_ARCHIVE,btg_nam>") # the NAM models register their parsers in static initialisers
# For measuring only: the numbers of the analysis can then be set through the environment (native/tools/analysis-sweep.ps1).
option(BTG_TUNING "Let the environment set the numbers of the analysis (for measuring)" OFF)
if(BTG_TUNING)
    target_compile_definitions(btg_core PRIVATE BTG_TUNING)
endif()
if(MSVC)
    target_compile_options(btg_core PRIVATE /W4 /fp:precise)
    set_source_files_properties(src/dr_flac_impl.cpp PROPERTIES COMPILE_OPTIONS /W0)
    set_source_files_properties(src/file_player.cpp PROPERTIES COMPILE_OPTIONS "/bigobj;/W3") # the stretcher is template-heavy and not /W4 clean
else()
    # no fused multiply-add: the generator must round as the frozen references (taken from the web app's) say
    target_compile_options(btg_core PRIVATE -Wall -Wextra -ffp-contract=off)
    set_source_files_properties(src/dr_flac_impl.cpp PROPERTIES COMPILE_OPTIONS -w)
    set_source_files_properties(src/file_player.cpp PROPERTIES COMPILE_OPTIONS -w)
endif()

# Beat tracking with the Beat This! model through ONNX Runtime (both MIT): the prebuilt library of its package,
# pinned by checksum. The model itself is not in the repository: native/tools/get-models.mjs downloads it to
# native/models. Without the model the analysis falls back to its own beat tracker.
option(BTG_BEAT_MODEL "Beat tracking with the Beat This! model through ONNX Runtime" ON)
if(BTG_BEAT_MODEL)
    # Microsoft's NuGet package (a zip): one file for the three systems, headers under build/native/include, libraries under
    # runtimes/<system>/native. Until 2026-11-22 the build took 1.30.1 from the GitHub release, whose address then answered 404.
    set(ort_version 1.32.0)
    FetchContent_Declare(onnxruntime
        URL https://api.nuget.org/v3-flatcontainer/microsoft.ml.onnxruntime/${ort_version}/microsoft.ml.onnxruntime.${ort_version}.nupkg
        URL_HASH SHA256=a9150bc2992cbbb6722070da9910e1ffa989a8bfc67bdd5bb8e745ca755641db
        DOWNLOAD_NAME onnxruntime-${ort_version}.zip # by this name CMake takes it for the zip it is
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        SOURCE_SUBDIR none) # a prebuilt package: nothing to configure
    FetchContent_MakeAvailable(onnxruntime)
    add_library(btg_onnxruntime SHARED IMPORTED GLOBAL)
    target_include_directories(btg_onnxruntime INTERFACE ${onnxruntime_SOURCE_DIR}/build/native/include)
    if(WIN32)
        set(ort_dir ${onnxruntime_SOURCE_DIR}/runtimes/win-x64/native)
        set_target_properties(btg_onnxruntime PROPERTIES
            IMPORTED_LOCATION ${ort_dir}/onnxruntime.dll
            IMPORTED_IMPLIB ${ort_dir}/onnxruntime.lib)
    elseif(APPLE)
        # The library calls itself @rpath/libonnxruntime.1.dylib and the package's file is libonnxruntime.dylib: a program linked
        # against it looks for the first name, so a copy of that name lies beside it. Not built on the development machine.
        set(ort_dir ${onnxruntime_SOURCE_DIR}/runtimes/osx-arm64/native)
        file(COPY_FILE ${ort_dir}/libonnxruntime.dylib ${ort_dir}/libonnxruntime.1.dylib ONLY_IF_DIFFERENT)
        set_target_properties(btg_onnxruntime PROPERTIES IMPORTED_LOCATION ${ort_dir}/libonnxruntime.1.dylib)
    else()
        # The same on Linux: the library's own name is libonnxruntime.so.1, the package's file libonnxruntime.so.
        set(ort_dir ${onnxruntime_SOURCE_DIR}/runtimes/linux-x64/native)
        file(COPY_FILE ${ort_dir}/libonnxruntime.so ${ort_dir}/libonnxruntime.so.1 ONLY_IF_DIFFERENT)
        set_target_properties(btg_onnxruntime PROPERTIES IMPORTED_LOCATION ${ort_dir}/libonnxruntime.so.1)
    endif()

    add_library(btg_beats STATIC src/beat_model.cpp src/note_model.cpp)
    target_include_directories(btg_beats PUBLIC include)
    target_link_libraries(btg_beats PRIVATE btg_onnxruntime)
    get_filename_component(btg_models "${PROJECT_SOURCE_DIR}/models" ABSOLUTE)
    target_compile_definitions(btg_beats PUBLIC BTG_BEAT_MODEL=1 BTG_MODELS_DIR="${btg_models}")
    if(MSVC)
        target_compile_options(btg_beats PRIVATE /W4)
    else()
        target_compile_options(btg_beats PRIVATE -Wall -Wextra)
    endif()
endif()
# Windows looks for a DLL next to the program first (and has an old onnxruntime.dll of its own in System32).
function(btg_uses_beats target)
    if(BTG_BEAT_MODEL)
        target_link_libraries(${target} PRIVATE btg_beats)
        if(WIN32)
            add_custom_command(TARGET ${target} POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:btg_onnxruntime> $<TARGET_FILE_DIR:${target}>)
        endif()
    endif()
endfunction()

# The sample packs; the engine tests and the offline render read them from the repository.
get_filename_component(btg_samples "${PROJECT_SOURCE_DIR}/assets/samples" ABSOLUTE)

add_executable(btg_engine_tests tests/test_engine.cpp)
target_link_libraries(btg_engine_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
target_compile_definitions(btg_engine_tests PRIVATE BTG_NAM_EXAMPLES="${nam_SOURCE_DIR}/example_models" BTG_SAMPLES="${btg_samples}")
# On CI (GitHub sets CI) the engine test prints its load and does not assert it; told by an argument (std::getenv warns under MSVC).
if(DEFINED ENV{CI})
    set(btg_on_ci --ci)
endif()
add_test(NAME engine COMMAND btg_engine_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/track-funk.json ${btg_on_ci})

# The NAM core: its example models (from the fetched source tree) load and play
add_executable(btg_nam_tests tests/test_nam.cpp)
target_link_libraries(btg_nam_tests PRIVATE btg_core)
target_compile_definitions(btg_nam_tests PRIVATE BTG_NAM_EXAMPLES="${nam_SOURCE_DIR}/example_models")
add_test(NAME nam COMMAND btg_nam_tests)

add_executable(btg_switch_tests tests/test_switch.cpp)
target_link_libraries(btg_switch_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
target_compile_definitions(btg_switch_tests PRIVATE BTG_NAM_EXAMPLES="${nam_SOURCE_DIR}/example_models")
add_test(NAME switch COMMAND btg_switch_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/track-funk.json)

add_executable(btg_modeld_tests tests/test_modeld.cpp)
target_link_libraries(btg_modeld_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME modeld COMMAND btg_modeld_tests)

add_executable(btg_fx_tests tests/test_fx.cpp)
target_link_libraries(btg_fx_tests PRIVATE btg_core)
add_test(NAME fx COMMAND btg_fx_tests)

add_executable(btg_count_in_tests tests/test_count_in.cpp)
target_link_libraries(btg_count_in_tests PRIVATE btg_core)
add_test(NAME count_in COMMAND btg_count_in_tests)

# The building blocks of the synth voices: wave tables and oscillator, AudioParam timeline, the synth tone.
add_executable(btg_synth_tests tests/test_synth.cpp)
target_link_libraries(btg_synth_tests PRIVATE btg_core)
add_test(NAME synth COMMAND btg_synth_tests)

add_executable(btg_analysis_tests tests/test_analysis.cpp)
target_link_libraries(btg_analysis_tests PRIVATE btg_core)
btg_uses_beats(btg_analysis_tests)
add_test(NAME analysis COMMAND btg_analysis_tests)
if(BTG_BEAT_MODEL)
    add_executable(btg_notes_tests tests/test_notes.cpp)
    target_link_libraries(btg_notes_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
    btg_uses_beats(btg_notes_tests)
    add_test(NAME notes COMMAND btg_notes_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests ${btg_models}/nmp.onnx)
endif()

# Offline render to WAV. As a test: the real packs load and the song is not silent.
add_executable(btg_render tools/render.cpp)
target_link_libraries(btg_render PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME render COMMAND btg_render ${CMAKE_CURRENT_SOURCE_DIR}/tests/track-funk.json ${btg_samples} ${PROJECT_BINARY_DIR}/render-test.wav)

# An amp preset alone on a raw file, for native/tools/amp-fit.mjs (fitting the presets to the user's Helix renders).
add_executable(btg_amp tools/amp.cpp)
target_link_libraries(btg_amp PRIVATE btg_core nlohmann_json::nlohmann_json)

# The compressor alone on a raw file, for native/tools/compressor-compare.mjs (against Chromium's DynamicsCompressorNode).
add_executable(btg_compressor tools/compressor.cpp)
target_link_libraries(btg_compressor PRIVATE btg_core)

# A list of actions played on a session, what the shell gives the page after each: the reference of native/tools/shell-check.mjs.
add_executable(btg_session tools/session.cpp)
target_link_libraries(btg_session PRIVATE btg_core nlohmann_json::nlohmann_json)

# Analysis of an audio file to JSON (tempo, beats, chords, key).
add_executable(btg_analyze tools/analyze.cpp)
target_link_libraries(btg_analyze PRIVATE btg_core)
btg_uses_beats(btg_analyze)

# The generator's events against the frozen file: per track the count of the events and a checksum (see tests/test_parity.cpp for how to accept a change).
add_executable(btg_parity_tests tests/test_parity.cpp)
target_link_libraries(btg_parity_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME parity COMMAND btg_parity_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/parity.json)

# The logic of the core function by function against the frozen set: per function a file of cases with the checksum of the result (see tests/test_logic.cpp).
add_executable(btg_logic_tests tests/test_logic.cpp)
target_link_libraries(btg_logic_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
target_compile_definitions(btg_logic_tests PRIVATE BTG_NAM_EXAMPLES="${nam_SOURCE_DIR}/example_models")
if(MSVC)
    target_compile_options(btg_logic_tests PRIVATE /bigobj) # its many lambdas outgrow the sections of a plain object file
endif()
add_test(NAME logic COMMAND btg_logic_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden/logic)

# The band's plan and its players (see tests/test_band.cpp).
add_executable(btg_band_tests tests/test_band.cpp)
target_link_libraries(btg_band_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME band COMMAND btg_band_tests ${CMAKE_CURRENT_SOURCE_DIR}/tests/track-funk.json)
add_executable(btg_undo_tests tests/test_undo.cpp)
target_link_libraries(btg_undo_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME undo COMMAND btg_undo_tests)

# "Weiterwürfeln": what the next song takes over and what it rolls, the way back
add_executable(btg_roll_on_tests tests/test_roll_on.cpp)
target_link_libraries(btg_roll_on_tests PRIVATE btg_core nlohmann_json::nlohmann_json)
add_test(NAME roll_on COMMAND btg_roll_on_tests ${CMAKE_CURRENT_SOURCE_DIR}/data/music.json)

# Not for the tests of this folder: the app's ui_imports needs it.
find_program(NODE node)
