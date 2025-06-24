# Define the Recast library
add_library(Recast)
add_library(RecastNavigation::Recast ALIAS Recast)

# Set library properties
set_target_properties(Recast PROPERTIES
    DEBUG_POSTFIX -d
    SOVERSION ${SOVERSION}
    VERSION ${PROJECT_VERSION}
    FOLDER "Libraries"
)

# Define source files explicitly (more maintainable than GLOB)
target_sources(Recast
    PRIVATE
        Source/Recast.cpp
        Source/RecastAlloc.cpp
        Source/RecastArea.cpp
        Source/RecastAssert.cpp
        Source/RecastContour.cpp
        Source/RecastFilter.cpp
        Source/RecastLayers.cpp
        Source/RecastMesh.cpp
        Source/RecastMeshDetail.cpp
        Source/RecastRasterization.cpp
        Source/RecastRegion.cpp
)

# Define headers using FILE_SET (CMake 3.23+)
# For now, we'll use the traditional approach for CMake 3.22 compatibility
set(RECAST_HEADERS
    Include/Recast.h
    Include/RecastAlloc.h
    Include/RecastAssert.h
)

# Set include directories
target_include_directories(Recast
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation>
)

# Link to compile definitions
target_link_libraries(Recast PUBLIC RecastNavigation::CompileDefinitions)

# Set C++ standard
target_compile_features(Recast PUBLIC cxx_std_98)

# Add specific compile definitions
target_compile_definitions(Recast
    PUBLIC
        $<$<NOT:$<BOOL:${RECASTNAVIGATION_ENABLE_ASSERTS}>>:RC_DISABLE_ASSERTS>
)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(Recast
        PRIVATE
            /W4  # Warning level 4
            $<$<CONFIG:Release>:/O2>  # Optimize for speed
    )
else()
    # GCC/Clang flags
    target_compile_options(Recast
        PRIVATE
            -Wall -Wextra
            $<$<CONFIG:Release>:-O3>
            $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Export and install targets
install(TARGETS Recast
    EXPORT recastnavigation-targets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Install headers
install(FILES ${RECAST_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Generate export header for shared library builds
if(BUILD_SHARED_LIBS)
    include(GenerateExportHeader)
    generate_export_header(Recast
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/recast_export.h
    )

    target_include_directories(Recast
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    )

    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/recast_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
    )
endif()
