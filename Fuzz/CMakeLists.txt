# Fuzz targets for Recast & Detour, built with Clang libFuzzer + AddressSanitizer.
#
# These targets are only meaningful under Clang. The linux-fuzz preset supplies
# -fsanitize=fuzzer-no-link,address globally so the libraries are instrumented;
# each executable then links with -fsanitize=fuzzer,address to pull in the
# libFuzzer runtime and main().

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(WARNING "RECASTNAVIGATION_FUZZ is ON but the compiler is not Clang. libFuzzer requires Clang; skipping fuzz targets.")
    return()
endif()

# Helper: define one libFuzzer executable wired to the sanitizer flags.
function(recast_add_fuzz_target name)
    add_executable(${name} ${ARGN})
    set_target_properties(${name} PROPERTIES
        FOLDER "Fuzz"
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
    )
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_compile_options(${name} PRIVATE
        -fsanitize=fuzzer-no-link,address
        -fno-omit-frame-pointer
        -g
    )
    target_link_options(${name} PRIVATE -fsanitize=fuzzer,address)
endfunction()

# T1: Detour navmesh buffer parsing (dtNavMesh::init / addTile / queries).
recast_add_fuzz_target(fuzz_detour_navmesh fuzz_detour_navmesh.cpp)
target_link_libraries(fuzz_detour_navmesh PRIVATE
    RecastNavigation::Detour
    RecastNavigation::Recast
)

# T2: Recast generation pipeline from a triangle soup (ends at rcBuildPolyMeshDetail).
recast_add_fuzz_target(fuzz_recast_pipeline fuzz_recast_pipeline.cpp)
target_link_libraries(fuzz_recast_pipeline PRIVATE
    RecastNavigation::Recast
)