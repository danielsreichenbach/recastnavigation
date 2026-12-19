# Define the Tests executable
add_executable(Tests)

# Set executable properties
set_target_properties(Tests PROPERTIES
    FOLDER "Tests"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Define test source files explicitly
target_sources(Tests
    PRIVATE
        Detour/Tests_Detour.cpp
        Detour/Tests_DetourCommon.cpp
        Detour/Tests_DetourNavMeshBasics.cpp
        Detour/Tests_DetourPathfinding.cpp
        Detour/Tests_DetourAdvancedNavigation.cpp
        Detour/Tests_DetourCommonGeometry.cpp
        DetourCrowd/Tests_DetourPathCorridor.cpp
        DetourCrowd/Tests_DetourCrowd.cpp
        DetourTileCache/Tests_DetourTileCache.cpp
        Recast/Tests_Alloc.cpp
        Recast/Tests_Recast.cpp
        Recast/Tests_RecastFilter.cpp
        Recast/Tests_RecastRasterization.cpp
        Recast/Tests_RecastCore.cpp
        Recast/Tests_RecastArea.cpp
        Recast/Tests_RecastContour.cpp
        Recast/Tests_RecastMesh.cpp
        Recast/Tests_RecastConnectivity.cpp
        Recast/Tests_RecastAreaMarking.cpp
        Recast/Tests_RecastRegionBuilders.cpp
        Recast/Tests_RecastAdvancedMesh.cpp
        Recast/Tests_RecastHeightfieldLayers.cpp
        Recast/Tests_RecastUtility.cpp
)

# Set C++ standard - tests require C++17
target_compile_features(Tests PRIVATE cxx_std_17)

# Link to library dependencies using namespace aliases
target_link_libraries(Tests
    PRIVATE
        RecastNavigation::Recast
        RecastNavigation::Detour
        RecastNavigation::DetourCrowd
        RecastNavigation::DetourTileCache
)

# Catch2: prefer a system package, otherwise fetch the pinned release.
find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
    include(FetchContent)
    message(STATUS "Catch2 not found locally, fetching v3.12.0")
    # Do not build Catch2's own test suite; it is not needed here.
    set(CATCH_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.12.0
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()
target_link_libraries(Tests PRIVATE Catch2::Catch2WithMain)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(Tests
        PRIVATE
            /W4  # Warning level 4
            /WX- # Don't treat warnings as errors for tests
    )
else()
    # GCC/Clang flags
    target_compile_options(Tests
        PRIVATE
            -Wall -Wextra
            -Wno-unused-parameter  # Catch2 generates some unused parameters
    )
endif()

# Register tests with CTest
add_test(NAME Tests COMMAND Tests)

# Set test properties
set_tests_properties(Tests PROPERTIES
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    LABELS "unit"
)

# Add a custom target to run tests with verbose output
add_custom_target(run-tests
    COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure -C $<CONFIG>
    DEPENDS Tests
    WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
    COMMENT "Running unit tests..."
)

# Enable code coverage if requested
option(ENABLE_COVERAGE "Enable code coverage reporting" OFF)
if(ENABLE_COVERAGE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(Tests PRIVATE --coverage)
    target_link_options(Tests PRIVATE --coverage)

    # Add coverage target
    add_custom_target(coverage
        COMMAND ${CMAKE_COMMAND} -E remove_directory ${CMAKE_BINARY_DIR}/coverage
        COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/coverage
        COMMAND gcovr --root ${CMAKE_SOURCE_DIR} --html --html-details -o ${CMAKE_BINARY_DIR}/coverage/index.html
        WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
        COMMENT "Generating code coverage report..."
    )
endif()
