# Add module path for custom Find modules
list(APPEND CMAKE_MODULE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/cmake)

# Find dependencies
find_package(OpenGL REQUIRED)

# Handle SDL3 - try to find system version first, then fall back to bundled
if(NOT SDL3_ROOT_DIR AND WIN32)
    set(SDL3_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/Contrib/SDL")
endif()

if(APPLE)
    # Special handling for macOS
    find_library(SDL3_LIBRARY
        NAMES SDL3
        PATHS ${SDL3_ROOT_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/Bin
        REQUIRED
    )
    set(SDL3_FOUND TRUE)
else()
    find_package(SDL3 REQUIRED)
endif()

# Build the third-party Contrib library
add_subdirectory(Contrib)

# Define the RecastDemo executable
if(WIN32)
    add_executable(RecastDemo WIN32)
elseif(APPLE)
    add_executable(RecastDemo MACOSX_BUNDLE)
else()
    add_executable(RecastDemo)
endif()

# Set executable properties
set_target_properties(RecastDemo PROPERTIES
    FOLDER "Samples"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)

# Define source files explicitly
target_sources(RecastDemo
    PRIVATE
        # Main application
        Source/main.cpp

        # Core functionality
        Source/AppState.cpp
        Source/Sample.cpp
        Source/SampleInterfaces.cpp
        Source/InputGeom.cpp
        Source/PartitionedMesh.cpp
        Source/TestCase.cpp
        Source/PerfTimer.cpp
        Source/ValueHistory.cpp

        # Sample implementations
        Source/Sample_SoloMesh.cpp
        Source/Sample_TileMesh.cpp
        Source/Sample_TempObstacles.cpp

        # Tools
        Source/Tool_ConvexVolume.cpp
        Source/Tool_Crowd.cpp
        Source/Tool_NavMeshPrune.cpp
        Source/Tool_NavMeshTester.cpp
        Source/Tool_OffMeshConnection.cpp
)

# Set C++ standard
target_compile_features(RecastDemo PRIVATE cxx_std_20)

# Set include directories
target_include_directories(RecastDemo
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/Include
)

# Platform-specific compiler options
if(APPLE)
    # Suppress deprecated OpenGL warnings (gluPerspective, gluProject, etc.)
    target_compile_options(RecastDemo PRIVATE -Wno-deprecated-declarations)
endif()

# Link dependencies using namespace aliases
target_link_libraries(RecastDemo
    PRIVATE
        OpenGL::GL
        OpenGL::GLU
        Contrib
        RecastNavigation::DebugUtils
        RecastNavigation::Detour
        RecastNavigation::DetourCrowd
        RecastNavigation::DetourTileCache
        RecastNavigation::Recast
)

# Link SDL3
if(APPLE)
    # SDL3_LIBRARY points at the SDL3.framework bundle. Sources include
    # <SDL3/SDL.h>, which the compiler resolves through the framework
    # search path: with the framework's parent directory on -F, the include
    # maps to SDL3.framework/Headers/SDL.h.
    get_filename_component(SDL3_FW_PARENT "${SDL3_LIBRARY}" DIRECTORY)
    target_compile_options(RecastDemo PRIVATE "-F${SDL3_FW_PARENT}")
    target_link_options(RecastDemo PRIVATE "-F${SDL3_FW_PARENT}")
    target_link_libraries(RecastDemo PRIVATE "-framework" "SDL3")
elseif(TARGET SDL3::SDL3main)
    target_link_libraries(RecastDemo PRIVATE SDL3::SDL3main SDL3::SDL3)
elseif(TARGET SDL3::SDL3)
    target_link_libraries(RecastDemo PRIVATE SDL3::SDL3)
else()
    target_link_libraries(RecastDemo PRIVATE ${SDL3_LIBRARIES})
    target_include_directories(RecastDemo SYSTEM PRIVATE ${SDL3_INCLUDE_DIRS})
endif()

# Platform-specific settings
if(MSVC)
    target_compile_options(RecastDemo
        PRIVATE
            /W3  # Warning level 3 (less strict for demo)
    )

    set_target_properties(RecastDemo PROPERTIES
        LINK_FLAGS "/SUBSYSTEM:WINDOWS"
    )
else()
    target_compile_options(RecastDemo
        PRIVATE
            -Wall
    )
endif()

# Copy runtime assets using generator expressions for better cross-platform support
set(RECASTDEMO_ASSETS
    ${CMAKE_CURRENT_SOURCE_DIR}/Bin/DroidSans.ttf
)

# Copy assets to build directory
foreach(asset ${RECASTDEMO_ASSETS})
    get_filename_component(asset_name ${asset} NAME)
    add_custom_command(TARGET RecastDemo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${asset}
            $<TARGET_FILE_DIR:RecastDemo>/${asset_name}
    )
endforeach()

# Copy directories
add_custom_command(TARGET RecastDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/Bin/Meshes
        $<TARGET_FILE_DIR:RecastDemo>/Meshes
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/Bin/TestCases
        $<TARGET_FILE_DIR:RecastDemo>/TestCases
)

# Windows-specific: copy SDL3 DLL
if(WIN32 AND SDL3_RUNTIME_LIBRARY)
    add_custom_command(TARGET RecastDemo POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${SDL3_RUNTIME_LIBRARY}
            $<TARGET_FILE_DIR:RecastDemo>
    )
endif()

# Installation rules
install(TARGETS RecastDemo
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Install assets
install(FILES ${RECASTDEMO_ASSETS}
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/Bin/Meshes
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/Bin/TestCases
    DESTINATION ${CMAKE_INSTALL_BINDIR}
)

# Windows: install SDL3 runtime
if(WIN32 AND SDL3_RUNTIME_LIBRARY)
    install(FILES ${SDL3_RUNTIME_LIBRARY}
        DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
endif()

# macOS Bundle configuration
if(APPLE)
    set_target_properties(RecastDemo PROPERTIES
        MACOSX_BUNDLE_INFO_PLIST ${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in
        MACOSX_BUNDLE_BUNDLE_NAME "RecastDemo"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.recastnavigation.recastdemo"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    )
endif()
