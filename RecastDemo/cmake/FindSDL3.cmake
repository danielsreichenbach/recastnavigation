# - Find SDL3
# Find the SDL3 headers and libraries
#
#  SDL3::SDL3 - Imported target to use for building a library
#  SDL3::SDL3main - Imported interface target to use if you want SDL and SDLmain.
#  SDL3_FOUND - True if SDL3 was found.
#  SDL3_DYNAMIC - If we found a DLL version of SDL (meaning you might want to copy a DLL from SDL3::SDL3)
#
# Based on FindSDL2.cmake
# Adapted for SDL3

# Set up architectures (for windows) and prefixes (for mingw builds)
if(WIN32)
	if(MINGW)
		include(MinGWSearchPathExtras OPTIONAL)
		if(MINGWSEARCH_TARGET_TRIPLE)
			set(SDL3_PREFIX ${MINGWSEARCH_TARGET_TRIPLE})
		endif()
	endif()
	if(CMAKE_SIZEOF_VOID_P EQUAL 8)
		set(SDL3_LIB_PATH_SUFFIX lib/x64)
		if(NOT MSVC AND NOT SDL3_PREFIX)
			set(SDL3_PREFIX x86_64-w64-mingw32)
		endif()
	else()
		set(SDL3_LIB_PATH_SUFFIX lib/x86)
		if(NOT MSVC AND NOT SDL3_PREFIX)
			set(SDL3_PREFIX i686-w64-mingw32)
		endif()
	endif()
endif()

if(SDL3_PREFIX)
	set(SDL3_ORIGPREFIXPATH ${CMAKE_PREFIX_PATH})
	if(SDL3_ROOT_DIR)
		list(APPEND CMAKE_PREFIX_PATH "${SDL3_ROOT_DIR}")
	endif()
	if(CMAKE_PREFIX_PATH)
		foreach(_prefix ${CMAKE_PREFIX_PATH})
			list(APPEND CMAKE_PREFIX_PATH "${_prefix}/${SDL3_PREFIX}")
		endforeach()
	endif()
	if(MINGWSEARCH_PREFIXES)
		list(APPEND CMAKE_PREFIX_PATH ${MINGWSEARCH_PREFIXES})
	endif()
endif()

# Invoke pkgconfig for hints
find_package(PkgConfig QUIET)
set(SDL3_INCLUDE_HINTS)
set(SDL3_LIB_HINTS)
if(PKG_CONFIG_FOUND)
	pkg_search_module(SDL3PC QUIET sdl3)
	if(SDL3PC_INCLUDE_DIRS)
		set(SDL3_INCLUDE_HINTS ${SDL3PC_INCLUDE_DIRS})
	endif()
	if(SDL3PC_LIBRARY_DIRS)
		set(SDL3_LIB_HINTS ${SDL3PC_LIBRARY_DIRS})
	endif()
endif()

include(FindPackageHandleStandardArgs)

find_library(SDL3_LIBRARY
	NAMES
	SDL3
	HINTS
	${SDL3_LIB_HINTS}
	PATHS
	${SDL3_ROOT_DIR}
	ENV SDL3DIR
	PATH_SUFFIXES lib SDL3 ${SDL3_LIB_PATH_SUFFIX})

set(_sdl3_framework FALSE)
# Some special-casing if we've found/been given a framework.
# Handles whether we're given the library inside the framework or the framework itself.
if(APPLE AND "${SDL3_LIBRARY}" MATCHES "(/[^/]+)*.framework(/.*)?$")
	set(_sdl3_framework TRUE)
	set(SDL3_FRAMEWORK "${SDL3_LIBRARY}")
	# Move up in the directory tree as required to get the framework directory.
	while("${SDL3_FRAMEWORK}" MATCHES "(/[^/]+)*.framework(/.*)$" AND NOT "${SDL3_FRAMEWORK}" MATCHES "(/[^/]+)*.framework$")
		get_filename_component(SDL3_FRAMEWORK "${SDL3_FRAMEWORK}" DIRECTORY)
	endwhile()
	if("${SDL3_FRAMEWORK}" MATCHES "(/[^/]+)*.framework$")
		set(SDL3_FRAMEWORK_NAME ${CMAKE_MATCH_1})
		# If we found a framework, do a search for the header ahead of time that will be more likely to get the framework header.
		find_path(SDL3_INCLUDE_DIR
			NAMES
			SDL_events.h # this file exists in SDL3
			HINTS
			"${SDL3_FRAMEWORK}/Headers/")
	else()
		# For some reason we couldn't get the framework directory itself.
		# Shouldn't happen, but might if something is weird.
		unset(SDL3_FRAMEWORK)
	endif()
endif()

# SDL3 headers live under an "SDL3" subdirectory and are included as
# <SDL3/SDL.h>, so the include directory must be the parent of that
# subdirectory. Search for SDL3/SDL_events.h to land on the parent.
find_path(SDL3_INCLUDE_DIR
	NAMES
	SDL3/SDL_events.h # this file exists in SDL3
	HINTS
	${SDL3_INCLUDE_HINTS}
	PATHS
	${SDL3_ROOT_DIR}
	ENV SDL3DIR
	PATH_SUFFIXES include)

if(WIN32 AND SDL3_LIBRARY)
	find_file(SDL3_RUNTIME_LIBRARY
		NAMES
		SDL3.dll
		libSDL3.dll
		HINTS
		${SDL3_LIB_HINTS}
		PATHS
		${SDL3_ROOT_DIR}
		ENV SDL3DIR
		PATH_SUFFIXES bin lib ${SDL3_LIB_PATH_SUFFIX})
endif()


if(WIN32 OR ANDROID OR IOS OR (APPLE AND NOT _sdl3_framework))
	# SDL3 exposes SDL_main as a header-only interface (SDL_main_impl.h), so
	# there is no SDL3main library to link. Search for it anyway, because
	# SDL2-style packages may still ship it, but do not require it.
	find_library(SDL3_SDLMAIN_LIBRARY
		NAMES
		SDL3main
		PATHS
		${SDL3_ROOT_DIR}
		ENV SDL3DIR
		PATH_SUFFIXES lib ${SDL3_LIB_PATH_SUFFIX})
endif()

if(MINGW AND NOT SDL3PC_FOUND)
	find_library(SDL3_MINGW_LIBRARY mingw32)
	find_library(SDL3_MWINDOWS_LIBRARY mwindows)
endif()

if(SDL3_PREFIX)
	# Restore things the way they used to be.
	set(CMAKE_PREFIX_PATH ${SDL3_ORIGPREFIXPATH})
endif()

# handle the QUIETLY and REQUIRED arguments and set SDL3_FOUND to TRUE if
# all listed variables are TRUE
include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(SDL3
	DEFAULT_MSG
	SDL3_LIBRARY
	SDL3_INCLUDE_DIR
	${SDL3_EXTRA_REQUIRED})

if(SDL3_FOUND)
	if(NOT TARGET SDL3::SDL3)
		# Create SDL3::SDL3
		if(WIN32 AND SDL3_RUNTIME_LIBRARY)
			set(SDL3_DYNAMIC TRUE)
			add_library(SDL3::SDL3 SHARED IMPORTED)
			set_target_properties(SDL3::SDL3
				PROPERTIES
				IMPORTED_IMPLIB "${SDL3_LIBRARY}"
				IMPORTED_LOCATION "${SDL3_RUNTIME_LIBRARY}"
				INTERFACE_INCLUDE_DIRECTORIES "${SDL3_INCLUDE_DIR}"
			)
		else()
			add_library(SDL3::SDL3 UNKNOWN IMPORTED)
			if(SDL3_FRAMEWORK AND SDL3_FRAMEWORK_NAME)
				# Handle the case that SDL3 is a framework and we were able to decompose it above.
				set_target_properties(SDL3::SDL3 PROPERTIES
					IMPORTED_LOCATION "${SDL3_FRAMEWORK}/${SDL3_FRAMEWORK_NAME}")
			elseif(_sdl3_framework AND SDL3_LIBRARY MATCHES "(/[^/]+)*.framework$")
				# Handle the case that SDL3 is a framework and SDL_LIBRARY is just the framework itself.

				# This takes the basename of the framework, without the extension,
				# and sets it (as a child of the framework) as the imported location for the target.
				# This is the library symlink inside of the framework.
				set_target_properties(SDL3::SDL3 PROPERTIES
					IMPORTED_LOCATION "${SDL3_LIBRARY}/${CMAKE_MATCH_1}")
			else()
				# Handle non-frameworks (including non-Mac), as well as the case that we're given the library inside of the framework
				set_target_properties(SDL3::SDL3 PROPERTIES
					IMPORTED_LOCATION "${SDL3_LIBRARY}")
			endif()
			set_target_properties(SDL3::SDL3
				PROPERTIES
				INTERFACE_INCLUDE_DIRECTORIES "${SDL3_INCLUDE_DIR}"
			)
		endif()

		if(APPLE)
			# Need Cocoa here, is always a framework
			find_library(SDL3_COCOA_LIBRARY Cocoa)
			list(APPEND SDL3_EXTRA_REQUIRED SDL3_COCOA_LIBRARY)
			if(SDL3_COCOA_LIBRARY)
				set_target_properties(SDL3::SDL3 PROPERTIES
						IMPORTED_LINK_INTERFACE_LIBRARIES ${SDL3_COCOA_LIBRARY})
			endif()
		endif()


		# Compute what to do with SDL3main
		set(SDL3MAIN_LIBRARIES SDL3::SDL3)
		add_library(SDL3::SDL3main INTERFACE IMPORTED)
		if(SDL3_SDLMAIN_LIBRARY)
			add_library(SDL3::SDL3main_real STATIC IMPORTED)
			set_target_properties(SDL3::SDL3main_real
				PROPERTIES
				IMPORTED_LOCATION "${SDL3_SDLMAIN_LIBRARY}")
			set(SDL3MAIN_LIBRARIES SDL3::SDL3main_real ${SDL3MAIN_LIBRARIES})
		endif()
		if(MINGW)
			# MinGW requires some additional libraries to appear earlier in the link line.
			if(SDL3PC_LIBRARIES)
				# Use pkgconfig-suggested extra libraries if available.
				list(REMOVE_ITEM SDL3PC_LIBRARIES SDL3main SDL3)
				set(SDL3MAIN_LIBRARIES ${SDL3PC_LIBRARIES} ${SDL3MAIN_LIBRARIES})
			else()
				# fall back to extra libraries specified in pkg-config in
				# an official binary distro of SDL3 for MinGW I downloaded
				if(SDL3_MINGW_LIBRARY)
					set(SDL3MAIN_LIBRARIES ${SDL3_MINGW_LIBRARY} ${SDL3MAIN_LIBRARIES})
				endif()
				if(SDL3_MWINDOWS_LIBRARY)
					set(SDL3MAIN_LIBRARIES ${SDL3_MWINDOWS_LIBRARY} ${SDL3MAIN_LIBRARIES})
				endif()
			endif()
			set_target_properties(SDL3::SDL3main
				PROPERTIES
				INTERFACE_COMPILE_DEFINITIONS "main=SDL_main")
		endif()
		set_target_properties(SDL3::SDL3main
			PROPERTIES
			INTERFACE_LINK_LIBRARIES "${SDL3MAIN_LIBRARIES}")
	endif()
	mark_as_advanced(SDL3_ROOT_DIR)
endif()

mark_as_advanced(SDL3_LIBRARY
	SDL3_RUNTIME_LIBRARY
	SDL3_INCLUDE_DIR
	SDL3_SDLMAIN_LIBRARY
	SDL3_COCOA_LIBRARY
	SDL3_MINGW_LIBRARY
	SDL3_MWINDOWS_LIBRARY)
