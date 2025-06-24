# Define the DetourCrowd library
add_library(DetourCrowd)
add_library(RecastNavigation::DetourCrowd ALIAS DetourCrowd)

# Set library properties
set_target_properties(DetourCrowd PROPERTIES
    DEBUG_POSTFIX -d
    SOVERSION ${SOVERSION}
    VERSION ${PROJECT_VERSION}
    FOLDER "Libraries"
)

# Define source files explicitly
target_sources(DetourCrowd
    PRIVATE
        Source/DetourCrowd.cpp
        Source/DetourLocalBoundary.cpp
        Source/DetourObstacleAvoidance.cpp
        Source/DetourPathCorridor.cpp
        Source/DetourPathQueue.cpp
        Source/DetourProximityGrid.cpp
)

# Define headers
set(DETOURCROWD_HEADERS
    Include/DetourCrowd.h
    Include/DetourLocalBoundary.h
    Include/DetourObstacleAvoidance.h
    Include/DetourPathCorridor.h
    Include/DetourPathQueue.h
    Include/DetourProximityGrid.h
)

# Set include directories
target_include_directories(DetourCrowd
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation>
)

# Link dependencies - use namespace alias for better practice
target_link_libraries(DetourCrowd
    PUBLIC
        RecastNavigation::Detour
)

# Inherit compile definitions and features from dependencies
# DetourCrowd uses the same C++ standard as Detour (C++98)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(DetourCrowd
        PRIVATE
            /W4  # Warning level 4
            $<$<CONFIG:Release>:/O2>  # Optimize for speed
    )
else()
    # GCC/Clang flags
    target_compile_options(DetourCrowd
        PRIVATE
            -Wall -Wextra
            $<$<CONFIG:Release>:-O3>
            $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Export and install targets
install(TARGETS DetourCrowd
    EXPORT recastnavigation-targets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Install headers
install(FILES ${DETOURCROWD_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Generate export header for shared library builds
if(BUILD_SHARED_LIBS)
    include(GenerateExportHeader)
    generate_export_header(DetourCrowd
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/detourcrowd_export.h
    )

    target_include_directories(DetourCrowd
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    )

    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/detourcrowd_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
    )
endif()
