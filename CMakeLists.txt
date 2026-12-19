cmake_minimum_required(VERSION 3.22)

# Set policies for better practices
cmake_policy(SET CMP0048 NEW)  # project() sets VERSION variables
cmake_policy(SET CMP0054 NEW)  # Only interpret if() arguments as variables or keywords when unquoted
cmake_policy(SET CMP0076 NEW)  # target_sources() converts relative paths to absolute

project(RecastNavigation
    VERSION 1.6.0
    DESCRIPTION "State-of-the-art navmesh generation and navigation for games"
    HOMEPAGE_URL "https://recastnav.com"
    LANGUAGES C CXX
)

# Set library SOVERSION
set(SOVERSION 1)
string(REPLACE "." "," LIB_VERSION_NUM "${PROJECT_VERSION}.0")

# Include required modules
include(CMakePackageConfigHelpers)
include(GNUInstallDirs)
include(CheckIPOSupported)

# Options with better descriptions
option(RECASTNAVIGATION_DEMO "Build RecastDemo sample application" ON)
option(RECASTNAVIGATION_TESTS "Build unit tests" ON)
option(RECASTNAVIGATION_EXAMPLES "Build example applications" ON)
option(RECASTNAVIGATION_CLI "Build RecastCLI command-line tool" ON)
option(RECASTNAVIGATION_FUZZ "Build libFuzzer fuzz targets (Clang only)" OFF)
option(RECASTNAVIGATION_BENCHMARKS "Build performance benchmarks" ON)
option(RECASTNAVIGATION_DT_POLYREF64 "Use 64-bit polygon references instead of 32-bit for Detour" OFF)
option(RECASTNAVIGATION_DT_VIRTUAL_QUERYFILTER "Enable virtual dispatch for dtQueryFilter to support custom filters" OFF)

# Use generator expression for debug/release specific defaults
option(RECASTNAVIGATION_ENABLE_ASSERTS "Enable custom recastnavigation assertions" "$<CONFIG:Debug>")

# Build type configuration
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Build type" FORCE)
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS "Debug" "Release" "MinSizeRel" "RelWithDebInfo")
endif()

# Enable folders for IDE project organization
set_property(GLOBAL PROPERTY USE_FOLDERS ON)

# Set default C++ standard for the project (can be overridden per target)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Windows-specific settings
if(MSVC)
    # Enable proper debug information format
    set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>")

    # Export all symbols for shared libraries
    if(BUILD_SHARED_LIBS)
        set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)
    endif()

    # Set warning level
    add_compile_options(/W4)
else()
    # GCC/Clang warning flags
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Check for Link Time Optimization support
check_ipo_supported(RESULT LTO_SUPPORTED OUTPUT LTO_ERROR)
if(LTO_SUPPORTED AND CMAKE_BUILD_TYPE STREQUAL "Release")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION ON)
endif()

# Create a compile definitions interface target for global definitions
add_library(recastnavigation_compile_definitions INTERFACE)
add_library(RecastNavigation::CompileDefinitions ALIAS recastnavigation_compile_definitions)

target_compile_definitions(recastnavigation_compile_definitions INTERFACE
    $<$<BOOL:${RECASTNAVIGATION_DT_POLYREF64}>:DT_POLYREF64>
    $<$<BOOL:${RECASTNAVIGATION_DT_VIRTUAL_QUERYFILTER}>:DT_VIRTUAL_QUERYFILTER>
    $<$<NOT:$<BOOL:${RECASTNAVIGATION_ENABLE_ASSERTS}>>:NDEBUG>
)

# Generate version header
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/version.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/version.h"
    @ONLY
)

# Install version header
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/version.h"
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Configure pkg-config file for Unix systems
if(UNIX)
    set(prefix ${CMAKE_INSTALL_PREFIX})
    set(exec_prefix "\${prefix}")
    set(libdir "${CMAKE_INSTALL_FULL_LIBDIR}")
    set(bindir "${CMAKE_INSTALL_FULL_BINDIR}")
    set(includedir "${CMAKE_INSTALL_FULL_INCLUDEDIR}")
    set(PACKAGE_VERSION "${PROJECT_VERSION}")

    # Build pkg-config flags
    unset(PKG_CONFIG_CFLAGS)
    if(RECASTNAVIGATION_DT_POLYREF64)
        string(APPEND PKG_CONFIG_CFLAGS " -DDT_POLYREF64")
    endif()
    if(RECASTNAVIGATION_DT_VIRTUAL_QUERYFILTER)
        string(APPEND PKG_CONFIG_CFLAGS " -DDT_VIRTUAL_QUERYFILTER")
    endif()

    configure_file(
        "${CMAKE_CURRENT_SOURCE_DIR}/recastnavigation.pc.in"
        "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation.pc"
        @ONLY
    )

    install(FILES "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation.pc"
        DESTINATION "${CMAKE_INSTALL_LIBDIR}/pkgconfig"
    )
endif()

# Add subdirectories for library modules
add_subdirectory(Recast)
add_subdirectory(Detour)
add_subdirectory(DetourCrowd)
add_subdirectory(DetourTileCache)
add_subdirectory(DebugUtils)

# Enable CTest for the test and benchmark targets. This must run before either
# subdirectory is added, since both register tests with add_test().
if(RECASTNAVIGATION_TESTS OR RECASTNAVIGATION_BENCHMARKS)
    enable_testing()
endif()

# Add optional components
if(RECASTNAVIGATION_DEMO)
    add_subdirectory(RecastDemo)
endif()

if(RECASTNAVIGATION_CLI)
    add_subdirectory(RecastCLI)
endif()

if(RECASTNAVIGATION_FUZZ)
    add_subdirectory(Fuzz)
endif()

if(RECASTNAVIGATION_BENCHMARKS)
    add_subdirectory(Benchmarks)
endif()

if(RECASTNAVIGATION_TESTS)
    add_subdirectory(Tests)
endif()

# Export targets for build tree
export(
    TARGETS recastnavigation_compile_definitions
    NAMESPACE RecastNavigation::
    FILE "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-compile-definitions.cmake"
)

export(
    EXPORT recastnavigation-targets
    NAMESPACE RecastNavigation::
    FILE "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-targets.cmake"
)

# Configure package config files
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/recastnavigation-config.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-config.cmake"
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/recastnavigation
)

write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-config-version.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY AnyNewerVersion
)

# Install compile definitions target
install(
    TARGETS recastnavigation_compile_definitions
    EXPORT recastnavigation-compile-definitions
)

install(
    EXPORT recastnavigation-compile-definitions
    NAMESPACE RecastNavigation::
    FILE recastnavigation-compile-definitions.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/recastnavigation
)

# Install CMake files
install(
    EXPORT recastnavigation-targets
    NAMESPACE RecastNavigation::
    FILE recastnavigation-targets.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/recastnavigation
)

install(
    FILES
        "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-config.cmake"
        "${CMAKE_CURRENT_BINARY_DIR}/recastnavigation-config-version.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/recastnavigation
)

# Summary of configuration
message(STATUS "RecastNavigation configuration summary:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "  Build shared libs: ${BUILD_SHARED_LIBS}")
message(STATUS "  Build demo: ${RECASTNAVIGATION_DEMO}")
message(STATUS "  Build tests: ${RECASTNAVIGATION_TESTS}")
message(STATUS "  Build CLI: ${RECASTNAVIGATION_CLI}")
message(STATUS "  Build fuzz targets: ${RECASTNAVIGATION_FUZZ}")
message(STATUS "  Build benchmarks: ${RECASTNAVIGATION_BENCHMARKS}")
message(STATUS "  64-bit polyrefs: ${RECASTNAVIGATION_DT_POLYREF64}")
message(STATUS "  Virtual query filter: ${RECASTNAVIGATION_DT_VIRTUAL_QUERYFILTER}")
message(STATUS "  Enable asserts: ${RECASTNAVIGATION_ENABLE_ASSERTS}")
if(LTO_SUPPORTED AND CMAKE_BUILD_TYPE STREQUAL "Release")
    message(STATUS "  Link Time Optimization: ON")
endif()
