cmake_minimum_required(VERSION 3.24)
project(Gta6CustomRadio LANGUAGES C CXX)

option(GTA6_BUILD_PLUGIN "Build the Windows VISE .asi plugin" ${WIN32})
include(CTest)

add_library(gta6fm_core STATIC
    src/config.cpp
    src/smtc_logic.cpp
    src/tags.cpp
)
target_compile_features(gta6fm_core PUBLIC cxx_std_20)
set_target_properties(gta6fm_core PROPERTIES
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_include_directories(gta6fm_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(MSVC)
    set_target_properties(gta6fm_core PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
    target_compile_options(gta6fm_core PRIVATE /W3 /permissive- /utf-8)
    target_compile_definitions(gta6fm_core PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(gta6fm_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(GTA6_BUILD_PLUGIN OR WIN32)
    # The repo's own decoders (dr_mp3 / dr_flac / dr_wav / stb_vorbis), compiled as C.
    add_library(gta6fm_decoders STATIC src/decoders_impl.c src/vorbis_impl.c)
    if(MSVC)
        target_compile_options(gta6fm_decoders PRIVATE /W0)
        target_compile_definitions(gta6fm_decoders PRIVATE _CRT_SECURE_NO_WARNINGS)
    endif()
    set_target_properties(gta6fm_decoders PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
endif()

if(GTA6_BUILD_PLUGIN)
    # VISE SDK: installed package (CMAKE_PREFIX_PATH) or a VISE checkout (VISE_ROOT).
    set(VISE_ROOT "" CACHE PATH "Path to a VISE repository checkout")
    find_package(VISE 0.1 CONFIG QUIET)
    if(NOT TARGET vise::sdk_cpp)
        if(NOT EXISTS "${VISE_ROOT}/sdk/include/vise_game.hpp")
            message(FATAL_ERROR "VISE SDK not found. Pass -DCMAKE_PREFIX_PATH=<sdk-install> or -DVISE_ROOT=<VISE checkout>.")
        endif()
        add_library(vise_sdk_local INTERFACE)
        target_include_directories(vise_sdk_local INTERFACE "${VISE_ROOT}/sdk/include")
        target_compile_features(vise_sdk_local INTERFACE cxx_std_20)
        add_library(vise::sdk_cpp ALIAS vise_sdk_local)
    endif()

    add_library(gta6-custom-radio MODULE
        src/plugin.cpp
        src/radio_engine.cpp
        src/wheel_probe.cpp
        src/wheel_inject.cpp
        src/text_hook.cpp
        src/meta_hook.cpp
        src/song_hook.cpp
        src/overlay.cpp
        src/radio_volume_hook.cpp
        src/youtube.cpp
        src/spotify.cpp
    )
    target_link_libraries(gta6-custom-radio PRIVATE
        gta6fm_core
        vise::sdk_cpp
        gta6fm_decoders
        winmm
        winhttp
        ole32
        gdi32
        user32
        advapi32
        shell32
        windowsapp
    )
    target_compile_features(gta6-custom-radio PRIVATE cxx_std_20)
    target_compile_definitions(gta6-custom-radio PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    set_target_properties(gta6-custom-radio PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        PREFIX ""
        SUFFIX ".asi"
        MSVC_RUNTIME_LIBRARY "MultiThreaded"   # static CRT: no VC++ redist needed
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/modules"
    )
    if(MSVC)
        target_compile_options(gta6-custom-radio PRIVATE /W3 /permissive- /utf-8)
    endif()
endif()

if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/CMakeLists.txt")
    add_subdirectory(tests)
endif()
