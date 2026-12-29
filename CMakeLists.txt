cmake_minimum_required(VERSION 3.16)

project(libdebconf VERSION 0.1.0 LANGUAGES CXX)

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DEBCONF_BUILD_TESTS "Build the libdebconf unit tests" ON)

find_package(Iconv REQUIRED)

set(DEBCONF_SOURCES
    src/config.cpp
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
    src/util.cpp
)

set(DEBCONF_HEADERS
    src/debconf/cache_driver.hpp
    src/debconf/config.hpp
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
    src/debconf/util.hpp
)

add_library(debconf ${DEBCONF_SOURCES} ${DEBCONF_HEADERS})
add_library(debconf::debconf ALIAS debconf)

target_include_directories(debconf
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
)

target_link_libraries(debconf PUBLIC Iconv::Iconv)

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(debconf PRIVATE -Wall -Wextra -Wpedantic)
endif()

set_target_properties(debconf PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    PUBLIC_HEADER "${DEBCONF_HEADERS}"
)

install(TARGETS debconf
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

if(DEBCONF_BUILD_TESTS)
    enable_testing()
    add_subdirectory(units)
endif()
