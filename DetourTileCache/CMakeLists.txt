# Define the DetourTileCache library
add_library(DetourTileCache)
add_library(RecastNavigation::DetourTileCache ALIAS DetourTileCache)

# Set library properties
set_target_properties(DetourTileCache PROPERTIES
    DEBUG_POSTFIX -d
    SOVERSION ${SOVERSION}
    VERSION ${PROJECT_VERSION}
    FOLDER "Libraries"
)

# Define source files explicitly
target_sources(DetourTileCache
    PRIVATE
        Source/DetourTileCache.cpp
        Source/DetourTileCacheBuilder.cpp
)

# Define headers
set(DETOURTILECACHE_HEADERS
    Include/DetourTileCache.h
    Include/DetourTileCacheBuilder.h
)

# Set include directories
target_include_directories(DetourTileCache
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation>
)

# Link dependencies - use namespace alias for better practice
target_link_libraries(DetourTileCache
    PUBLIC
        RecastNavigation::Detour
)

# Inherit compile definitions and features from dependencies
# DetourTileCache uses the same C++ standard as Detour (C++98)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(DetourTileCache
        PRIVATE
            /W4  # Warning level 4
            $<$<CONFIG:Release>:/O2>  # Optimize for speed
    )
else()
    # GCC/Clang flags
    target_compile_options(DetourTileCache
        PRIVATE
            -Wall -Wextra
            $<$<CONFIG:Release>:-O3>
            $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Export and install targets
install(TARGETS DetourTileCache
    EXPORT recastnavigation-targets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Install headers
install(FILES ${DETOURTILECACHE_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Generate export header for shared library builds
if(BUILD_SHARED_LIBS)
    include(GenerateExportHeader)
    generate_export_header(DetourTileCache
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/detourtilecache_export.h
    )

    target_include_directories(DetourTileCache
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    )

    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/detourtilecache_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
    )
endif()
