# Define the Detour library
add_library(Detour)
add_library(RecastNavigation::Detour ALIAS Detour)

# Set library properties
set_target_properties(Detour PROPERTIES
    DEBUG_POSTFIX -d
    SOVERSION ${SOVERSION}
    VERSION ${PROJECT_VERSION}
    FOLDER "Libraries"
)

# Define source files explicitly
target_sources(Detour
    PRIVATE
        Source/DetourAlloc.cpp
        Source/DetourAssert.cpp
        Source/DetourCommon.cpp
        Source/DetourNavMesh.cpp
        Source/DetourNavMeshBuilder.cpp
        Source/DetourNavMeshQuery.cpp
        Source/DetourNode.cpp
)

# Define headers
set(DETOUR_HEADERS
    Include/DetourAlloc.h
    Include/DetourAssert.h
    Include/DetourCommon.h
    Include/DetourMath.h
    Include/DetourNavMesh.h
    Include/DetourNavMeshBuilder.h
    Include/DetourNavMeshQuery.h
    Include/DetourNode.h
    Include/DetourStatus.h
)

# Set include directories
target_include_directories(Detour
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation>
)

# Link to compile definitions
target_link_libraries(Detour PUBLIC RecastNavigation::CompileDefinitions)

# Set C++ standard
target_compile_features(Detour PUBLIC cxx_std_98)

# Add specific compile definitions
target_compile_definitions(Detour
    PUBLIC
        $<$<NOT:$<BOOL:${RECASTNAVIGATION_ENABLE_ASSERTS}>>:DT_DISABLE_ASSERTS>
)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(Detour
        PRIVATE
            /W4  # Warning level 4
            $<$<CONFIG:Release>:/O2>  # Optimize for speed
    )
else()
    # GCC/Clang flags
    target_compile_options(Detour
        PRIVATE
            -Wall -Wextra
            $<$<CONFIG:Release>:-O3>
            $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Export and install targets
install(TARGETS Detour
    EXPORT recastnavigation-targets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Install headers
install(FILES ${DETOUR_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Generate export header for shared library builds
if(BUILD_SHARED_LIBS)
    include(GenerateExportHeader)
    generate_export_header(Detour
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/detour_export.h
    )

    target_include_directories(Detour
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    )

    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/detour_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
    )
endif()
