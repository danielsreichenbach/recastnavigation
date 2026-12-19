add_library(Contrib STATIC
	fastlz/fastlz.c
	imgui/imgui.cpp
	imgui/imgui_demo.cpp
	imgui/imgui_draw.cpp
	imgui/imgui_tables.cpp
	imgui/imgui_widgets.cpp
	implot/implot.cpp
	implot/implot_demo.cpp
	implot/implot_items.cpp
	imgui/backends/imgui_impl_sdl3.cpp
	imgui/backends/imgui_impl_opengl2.cpp
)

set_target_properties(Contrib PROPERTIES
	CXX_STANDARD 20
	CXX_STANDARD_REQUIRED ON
	CXX_EXTENSIONS OFF
)

# Remove warnings-as-errors for third-party code
if(MSVC)
	target_compile_options(Contrib PRIVATE /W3 /WX-)
else()
	target_compile_options(Contrib PRIVATE -Wno-error -w)
endif()

# Public include directories so consumers can use these headers
target_include_directories(Contrib PUBLIC
	${CMAKE_CURRENT_SOURCE_DIR}
	${CMAKE_CURRENT_SOURCE_DIR}/fastlz
	${CMAKE_CURRENT_SOURCE_DIR}/imgui
	${CMAKE_CURRENT_SOURCE_DIR}/implot
	${CMAKE_CURRENT_SOURCE_DIR}/imgui/backends
)

# SDL3 includes needed for imgui_impl_sdl3.cpp
if(WIN32)
	target_include_directories(Contrib PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/SDL/include)
elseif(APPLE)
	if(SDL3_LIBRARY)
		# SDL3 is a framework bundle. imgui_impl_sdl3.cpp includes
		# <SDL3/SDL.h>, which resolves via the framework search path:
		# -F on the framework's parent directory maps it to
		# SDL3.framework/Headers/SDL.h.
		get_filename_component(SDL3_FW_PARENT "${SDL3_LIBRARY}" DIRECTORY)
		target_compile_options(Contrib PRIVATE "-F${SDL3_FW_PARENT}")
	endif()
elseif(TARGET SDL3::SDL3)
	target_link_libraries(Contrib PRIVATE SDL3::SDL3)
else()
	target_include_directories(Contrib PRIVATE ${SDL3_INCLUDE_DIRS})
endif()
