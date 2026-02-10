# RecastCLI - Command-line tool for navmesh generation and pathfinding

add_executable(RecastCLI)

set_target_properties(RecastCLI PROPERTIES
    FOLDER "Tools"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

target_sources(RecastCLI
    PRIVATE
        Source/main.cpp
        Source/CliContext.cpp
        Source/MeshLoaderObj.cpp
        Source/NavMeshFormat.cpp
        Source/BuildNavMesh.cpp
        Source/FindPath.cpp
)

target_compile_features(RecastCLI PRIVATE cxx_std_11)

target_include_directories(RecastCLI
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Include
)

target_link_libraries(RecastCLI
    PRIVATE
        RecastNavigation::Recast
        RecastNavigation::Detour
        RecastNavigation::DebugUtils
)

if(MSVC)
    target_compile_options(RecastCLI PRIVATE /W3)
else()
    target_compile_options(RecastCLI PRIVATE -Wall)
endif()

install(TARGETS RecastCLI
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)
