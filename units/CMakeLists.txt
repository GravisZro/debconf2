set(DEBCONF_TEST_SOURCES
    test_cache_driver.cpp
    test_confmodule.cpp
    test_directory_driver.cpp
    test_encoding.cpp
    test_file_driver.cpp
    test_format822.cpp
    test_priority_config.cpp
    test_question_template.cpp
    test_stack_driver.cpp
    test_transient.cpp
    test_util.cpp
)

foreach(test_source IN LISTS DEBCONF_TEST_SOURCES)
    get_filename_component(test_name "${test_source}" NAME_WE)
    add_executable(${test_name} ${test_source})
    target_link_libraries(${test_name} PRIVATE debconf::debconf)
    target_include_directories(${test_name} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/../src
    )
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${test_name} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
