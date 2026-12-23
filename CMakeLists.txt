cmake_minimum_required(VERSION 3.20)

project(Geode
    VERSION 0.1.0
    DESCRIPTION "A custom Geometry Dash mod loader project for Windows"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
    zlib
    GIT_REPOSITORY https://github.com/madler/zlib.git
    GIT_TAG v1.3.1
    GIT_SHALLOW TRUE
)
set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(zlib)

set(GEODE_COMMON_SOURCES
    src/archive_reader.cpp
    src/archive_safety.cpp
    src/catalog.cpp
    src/logger.cpp
    src/mod_manager.cpp
    src/package_integrity.cpp
    src/package_installer.cpp
    src/native_mod_loader.cpp
)

if(WIN32)
    add_executable(geode WIN32
        src/win32_gui.cpp
        src/remote_catalog.cpp
        ${GEODE_COMMON_SOURCES}
    )
    target_link_libraries(geode PRIVATE comctl32 ole32 shell32 winhttp bcrypt zlibstatic)
else()
    find_package(OpenSSL REQUIRED)
    add_executable(geode
        src/main.cpp
        src/remote_catalog.cpp
        ${GEODE_COMMON_SOURCES}
    )
    target_link_libraries(geode PRIVATE OpenSSL::Crypto zlibstatic)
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

    if(WIN32)
        target_link_libraries(geode_tests PRIVATE winhttp bcrypt zlibstatic)
    else()
        target_link_libraries(geode_tests PRIVATE OpenSSL::Crypto zlibstatic)
    endif()

    if(MSVC)
        target_compile_options(geode_tests PRIVATE /W4 /permissive-)
    else()
        target_compile_options(geode_tests PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    if(WIN32)
        add_library(example_hello_mod MODULE
            tests/example_hello_mod.cpp
        )
        target_include_directories(example_hello_mod PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
        )
        target_compile_definitions(example_hello_mod PRIVATE GEODE_MOD_BUILD)
        set_target_properties(example_hello_mod PROPERTIES
            PREFIX ""
            OUTPUT_NAME "example.hello"
        )

        add_library(example_reject_mod MODULE
            tests/example_reject_mod.cpp
        )
        target_include_directories(example_reject_mod PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
        )
        target_compile_definitions(example_reject_mod PRIVATE GEODE_MOD_BUILD)
        set_target_properties(example_reject_mod PROPERTIES
            PREFIX ""
            OUTPUT_NAME "example.reject"
        )

        add_library(example_missing_entry_mod MODULE
            tests/example_missing_entry_mod.cpp
        )
        set_target_properties(example_missing_entry_mod PROPERTIES
            PREFIX ""
            OUTPUT_NAME "example.missing_entry"
        )

        add_library(example_invalid_api_mod MODULE
            tests/example_invalid_api_mod.cpp
        )
        target_include_directories(example_invalid_api_mod PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
        )
        target_compile_definitions(example_invalid_api_mod PRIVATE GEODE_MOD_BUILD)
        set_target_properties(example_invalid_api_mod PROPERTIES
            PREFIX ""
            OUTPUT_NAME "example.invalid_api"
        )

        add_dependencies(geode_tests example_hello_mod)

        add_executable(native_loader_tests
            tests/native_loader_negative_tests.cpp
            src/native_mod_loader.cpp
            src/logger.cpp
        )
        target_include_directories(native_loader_tests PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
        )
        add_dependencies(native_loader_tests example_hello_mod example_reject_mod example_invalid_api_mod example_missing_entry_mod)
        add_test(NAME NativeLoaderTests COMMAND native_loader_tests
            "$<TARGET_FILE:example_hello_mod>"
            "$<TARGET_FILE:example_reject_mod>"
            "$<TARGET_FILE:example_invalid_api_mod>"
            "$<TARGET_FILE:example_missing_entry_mod>")
        set_tests_properties(NativeLoaderTests PROPERTIES TIMEOUT 60)
    endif()

    if(WIN32)
        add_test(NAME ModManagerTests COMMAND geode_tests "$<TARGET_FILE:example_hello_mod>")
    else()
        add_test(NAME ModManagerTests COMMAND geode_tests)
    endif()
    set_tests_properties(ModManagerTests PROPERTIES TIMEOUT 120)
endif()
