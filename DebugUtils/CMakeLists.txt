# Define the DebugUtils library
add_library(DebugUtils)
add_library(RecastNavigation::DebugUtils ALIAS DebugUtils)

# Set library properties
set_target_properties(DebugUtils PROPERTIES
    DEBUG_POSTFIX -d
    SOVERSION ${SOVERSION}
    VERSION ${PROJECT_VERSION}
    FOLDER "Libraries"
)

# Define source files explicitly
target_sources(DebugUtils
    PRIVATE
        Source/DebugDraw.cpp
        Source/DetourDebugDraw.cpp
        Source/RecastDebugDraw.cpp
        Source/RecastDump.cpp
)

# Define headers
set(DEBUGUTILS_HEADERS
    Include/DebugDraw.h
    Include/DetourDebugDraw.h
    Include/RecastDebugDraw.h
    Include/RecastDump.h
)

# Set include directories
target_include_directories(DebugUtils
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/Include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation>
)

# Link dependencies - use namespace aliases for better practice
target_link_libraries(DebugUtils
    PUBLIC
        RecastNavigation::Recast
        RecastNavigation::Detour
        RecastNavigation::DetourTileCache
)

# Inherit compile definitions and features from dependencies
# DebugUtils uses the same C++ standard as other libraries (C++98)

# Platform-specific settings
if(MSVC)
    # MSVC-specific flags
    target_compile_options(DebugUtils
        PRIVATE
            /W4  # Warning level 4
            $<$<CONFIG:Release>:/O2>  # Optimize for speed
    )
else()
    # GCC/Clang flags
    target_compile_options(DebugUtils
        PRIVATE
            -Wall -Wextra
            $<$<CONFIG:Release>:-O3>
            $<$<CONFIG:Debug>:-O0 -g>
    )
endif()

# Export and install targets
install(TARGETS DebugUtils
    EXPORT recastnavigation-targets
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Install headers
install(FILES ${DEBUGUTILS_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
)

# Generate export header for shared library builds
if(BUILD_SHARED_LIBS)
    include(GenerateExportHeader)
    generate_export_header(DebugUtils
        EXPORT_FILE_NAME ${CMAKE_CURRENT_BINARY_DIR}/debugutils_export.h
    )

    target_include_directories(DebugUtils
        PUBLIC
            $<BUILD_INTERFACE:${CMAKE_CURRENT_BINARY_DIR}>
    )

    install(FILES ${CMAKE_CURRENT_BINARY_DIR}/debugutils_export.h
        DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/recastnavigation
    )
endif()
