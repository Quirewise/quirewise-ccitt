cmake_minimum_required(VERSION 3.21)
project(QuirewiseCcitt VERSION 0.9.0 LANGUAGES C)

# Quirewise CCITT: a standalone ITU-T T.4/T.6 fax codec with no dependencies.
# Extracted from quirewise-base so the format can evolve, be tested and be
# shipped on its own.

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)
include(CTest)

option(QUIREWISE_CCITT_BUILD_SHARED "Build as a shared library" OFF)
option(QUIREWISE_CCITT_BUILD_TOOL "Build the ccitt command line tool" ON)

if(QUIREWISE_CCITT_BUILD_SHARED)
    set(QW_LIBRARY_TYPE SHARED)
else()
    set(QW_LIBRARY_TYPE STATIC)
endif()

if(NOT TARGET Quirewise::Types)
    if(QUIREWISE_TYPES_SOURCE_DIR)
        add_subdirectory("${QUIREWISE_TYPES_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/quirewise-types")
    else()
        find_package(QuirewiseTypes CONFIG REQUIRED)
    endif()
endif()

add_library(quirewise_ccitt ${QW_LIBRARY_TYPE} src/ccitt.c)
add_library(Quirewise::Ccitt ALIAS quirewise_ccitt)
set_target_properties(quirewise_ccitt PROPERTIES
    EXPORT_NAME Ccitt
    OUTPUT_NAME quirewise_ccitt
    POSITION_INDEPENDENT_CODE ON
    C_STANDARD 11
    C_STANDARD_REQUIRED ON)
target_link_libraries(quirewise_ccitt PUBLIC Quirewise::Types)
target_compile_features(quirewise_ccitt PUBLIC c_std_11)
target_include_directories(quirewise_ccitt
    PUBLIC
        "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>"
        "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>"
    PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(MSVC)
    target_compile_options(quirewise_ccitt PRIVATE /W4)
else()
    target_compile_options(quirewise_ccitt PRIVATE -Wall -Wextra -Wpedantic
        -Wshadow -Wstrict-prototypes -Wmissing-prototypes)
endif()

if(QUIREWISE_CCITT_BUILD_TOOL)
    add_executable(ccitt tools/ccitttool.c)
    target_compile_features(ccitt PRIVATE c_std_11)
    target_link_libraries(ccitt PRIVATE Quirewise::Ccitt)
    if(MSVC)
        target_compile_options(ccitt PRIVATE /W4)
    else()
        target_compile_options(ccitt PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    install(TARGETS ccitt RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

install(TARGETS quirewise_ccitt EXPORT QuirewiseCcittTargets
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT QuirewiseCcittTargets
    NAMESPACE Quirewise::
    FILE QuirewiseCcittTargets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseCcitt)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/QuirewiseCcittConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseCcittConfig.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseCcitt)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseCcittConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)
install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseCcittConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/QuirewiseCcittConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/QuirewiseCcitt)

if(BUILD_TESTING)
    function(qw_ccitt_test name source)
        add_executable(${name} ${source})
        target_compile_features(${name} PRIVATE c_std_11)
        target_link_libraries(${name} PRIVATE Quirewise::Ccitt)
        add_test(NAME ${name} COMMAND ${name})
        set_tests_properties(${name} PROPERTIES
            ENVIRONMENT "QW_CCITT_DATA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/tests/data/ccitt")
    endfunction()

    qw_ccitt_test(quirewise_ccitt_test tests/ccitt_test.c)
    qw_ccitt_test(quirewise_ccitt_fuzz_smoke tests/ccitt_fuzz_smoke.c)

    if(TARGET ccitt)
        find_package(Python3 COMPONENTS Interpreter QUIET)
        if(Python3_Interpreter_FOUND)
            add_test(NAME quirewise_ccitt_tool
                COMMAND "${Python3_EXECUTABLE}"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/ccitt_tool_test.py"
                        "$<TARGET_FILE:ccitt>"
                        "${CMAKE_CURRENT_SOURCE_DIR}/tests/data/ccitt")
        else()
            message(STATUS "Python3 not found; quirewise_ccitt_tool is skipped")
        endif()
    endif()
endif()
