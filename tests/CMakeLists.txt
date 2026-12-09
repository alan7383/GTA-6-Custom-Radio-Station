function(add_gta6_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE gta6fm_core)
    target_compile_features(${name} PRIVATE cxx_std_20)
    set_target_properties(${name} PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
    )
    if(MSVC)
        set_target_properties(${name} PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded")
        target_compile_options(${name} PRIVATE /W3 /permissive- /utf-8)
        target_compile_definitions(${name} PRIVATE _CRT_SECURE_NO_WARNINGS)
    else()
        target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_gta6_test(test_config test_config.cpp)
add_gta6_test(test_smtc_logic test_smtc_logic.cpp)
add_gta6_test(test_tags test_tags.cpp)

if(WIN32)
    add_executable(mock_kittytune WIN32 mock_kittytune.cpp)
    target_compile_features(mock_kittytune PRIVATE cxx_std_20)
    target_compile_definitions(mock_kittytune PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    target_link_libraries(mock_kittytune PRIVATE ole32 shell32 user32 windowsapp)
    set_target_properties(mock_kittytune PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        OUTPUT_NAME "KittyTune"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/mock_kt"
        MSVC_RUNTIME_LIBRARY "MultiThreaded"
    )
    if(MSVC)
        target_compile_options(mock_kittytune PRIVATE /W3 /permissive- /utf-8)
    endif()

    add_executable(test_windows_kittytune
        test_windows_kittytune.cpp
        ../src/radio_engine.cpp
        ../src/youtube.cpp
        ../src/spotify.cpp
    )
    target_link_libraries(test_windows_kittytune PRIVATE
        gta6fm_core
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
    target_compile_features(test_windows_kittytune PRIVATE cxx_std_20)
    target_compile_definitions(test_windows_kittytune PRIVATE WIN32_LEAN_AND_MEAN NOMINMAX _CRT_SECURE_NO_WARNINGS)
    set_target_properties(test_windows_kittytune PROPERTIES
        CXX_STANDARD_REQUIRED ON
        CXX_EXTENSIONS OFF
        MSVC_RUNTIME_LIBRARY "MultiThreaded"
    )
    if(MSVC)
        target_compile_options(test_windows_kittytune PRIVATE /W3 /permissive- /utf-8)
    endif()
    add_test(NAME test_windows_kittytune COMMAND test_windows_kittytune $<TARGET_FILE:mock_kittytune>)
endif()
