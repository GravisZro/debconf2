cmake_minimum_required(VERSION 3.16)

project(libdebconf VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DEBCONF_BUILD_TESTS "Build the libdebconf unit tests" ON)

find_package(Iconv REQUIRED)

set(DEBCONF_SOURCES
    src/cli.cpp
    src/config.cpp
    src/confmodule.cpp
    src/db.cpp
    src/driver.cpp
    src/cache_driver.cpp
    src/directory_driver.cpp
    src/encoding.cpp
    src/file_driver.cpp
    src/format822.cpp
    src/iterator.cpp
    src/priority.cpp
    src/question.cpp
    src/stack_driver.cpp
    src/template.cpp
    src/transient.cpp
    src/util.cpp
)

set(DEBCONF_HEADERS
    src/debconf/cache_driver.hpp
    src/debconf/cli.hpp
    src/debconf/config.hpp
    src/debconf/confmodule.hpp
    src/debconf/db.hpp
    src/debconf/directory_driver.hpp
    src/debconf/driver.hpp
    src/debconf/encoding.hpp
    src/debconf/file_driver.hpp
    src/debconf/format.hpp
    src/debconf/format822.hpp
    src/debconf/item.hpp
    src/debconf/iterator.hpp
    src/debconf/priority.hpp
    src/debconf/question.hpp
    src/debconf/stack_driver.hpp
    src/debconf/template.hpp
    src/debconf/transient.hpp
    src/debconf/util.hpp
)

add_library(libdebconf ${DEBCONF_SOURCES} ${DEBCONF_HEADERS})
add_library(debconf::debconf ALIAS libdebconf)
set_target_properties(libdebconf PROPERTIES EXPORT_NAME debconf)

target_include_directories(libdebconf
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(libdebconf PUBLIC Iconv::Iconv)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(libdebconf PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_target_properties(libdebconf PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    PUBLIC_HEADER "${DEBCONF_HEADERS}"
)

install(TARGETS libdebconf
    EXPORT debconfTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    PUBLIC_HEADER DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/debconf
)

install(EXPORT debconfTargets
    FILE debconfTargets.cmake
    NAMESPACE debconf::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/debconf
)

set(DEBCONF_COMMANDS
    debconf
    debconf-apt-progress
    debconf-communicate
    debconf-copydb
    debconf-escape
    debconf-get-selections
    debconf-getlang
    debconf-loadtemplate
    debconf-mergetemplate
    debconf-set-selections
    debconf-show
    frontend
)

foreach(command IN LISTS DEBCONF_COMMANDS)
    add_executable(${command} src/${command}.cpp)
    target_link_libraries(${command} PRIVATE debconf::debconf)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${command} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endforeach()

install(TARGETS ${DEBCONF_COMMANDS}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

foreach(command dpkg-preconfigure dpkg-reconfigure)
    add_executable(${command} src/${command}.cpp)
    target_link_libraries(${command} PRIVATE debconf::debconf)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${command} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    install(TARGETS ${command} RUNTIME DESTINATION ${CMAKE_INSTALL_SBINDIR})
endforeach()

add_executable(check_db src/check_db.cpp)
target_link_libraries(check_db PRIVATE debconf::debconf)
set_target_properties(check_db PROPERTIES OUTPUT_NAME check_db.pl)
install(TARGETS check_db RUNTIME DESTINATION ${CMAKE_INSTALL_SBINDIR})

add_executable(fix_db src/fix_db.cpp)
target_link_libraries(fix_db PRIVATE debconf::debconf)
set_target_properties(fix_db PROPERTIES OUTPUT_NAME fix_db.pl)
install(TARGETS fix_db RUNTIME DESTINATION ${CMAKE_INSTALL_SBINDIR})

add_executable(test_debconf src/test_debconf.cpp)
target_link_libraries(test_debconf PRIVATE debconf::debconf)
set_target_properties(test_debconf PROPERTIES OUTPUT_NAME test_debconf.pl)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(check_db PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(fix_db PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(test_debconf PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(DEBCONF_BUILD_TESTS)
    target_compile_definitions(test_debconf PRIVATE
        DEBCONF_TEST_BINARY_DIR="${CMAKE_BINARY_DIR}"
    )
    enable_testing()
    add_subdirectory(units)
endif()
