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
