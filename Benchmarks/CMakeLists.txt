# Benchmarks executable: Catch2-based performance benchmarks for Recast & Detour.
#
# Benchmarks are tagged [benchmark] and registered with CTest under the
# "benchmark" label. They are kept out of the normal unit-test run so that
# `ctest` stays fast; run them explicitly or with `ctest -L benchmark`.

add_executable(Benchmarks)

set_target_properties(Benchmarks PROPERTIES
    FOLDER "Benchmarks"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_sources(Benchmarks
    PRIVATE
        Bench_Micro.cpp
        Bench_NavMesh.cpp
)

# Benchmarks use C++17 (matches the test suite).
target_compile_features(Benchmarks PRIVATE cxx_std_17)

target_link_libraries(Benchmarks
    PRIVATE
        RecastNavigation::Recast
        RecastNavigation::Detour
)

# Catch2: prefer a system package, otherwise fetch the pinned release.
find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
    include(FetchContent)
    message(STATUS "Catch2 not found locally, fetching v3.12.0")
    set(CATCH_BUILD_TESTING OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.12.0
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(Catch2)
endif()
target_link_libraries(Benchmarks PRIVATE Catch2::Catch2WithMain)

# Benchmarks need optimization for meaningful numbers. Use the build
# configuration's own optimization flags; forcing /O2 collides with the
# Debug runtime-check flag /RTC1 on MSVC.
if(MSVC)
    target_compile_options(Benchmarks PRIVATE /W4 /WX-)
else()
    target_compile_options(Benchmarks PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# Register with CTest under the "benchmark" label.
add_test(NAME Benchmarks COMMAND Benchmarks)
set_tests_properties(Benchmarks PROPERTIES
    WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
    LABELS "benchmark"
)