cmake_minimum_required(VERSION 3.20)

project(Geode
    VERSION 0.1.0
    DESCRIPTION "A custom Geometry Dash mod loader project for Windows"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(GEODE_COMMON_SOURCES
    src/logger.cpp
    src/mod_manager.cpp
    src/native_mod_loader.cpp
)

if(WIN32)
    add_executable(geode WIN32
        src/win32_gui.cpp
        ${GEODE_COMMON_SOURCES}
    )
    target_link_libraries(geode PRIVATE comctl32)
else()
    add_executable(geode
        src/main.cpp
        ${GEODE_COMMON_SOURCES}
    )
endif()

target_include_directories(geode PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(geode PRIVATE /W4 /permissive-)
else()
    target_compile_options(geode PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)

if(BUILD_TESTING)
    add_executable(geode_tests
        tests/mod_manager_tests.cpp
        ${GEODE_COMMON_SOURCES}
    )

    target_include_directories(geode_tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    if(MSVC)
        target_compile_options(geode_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(geode_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME ModManagerTests COMMAND geode_tests)
endif()
