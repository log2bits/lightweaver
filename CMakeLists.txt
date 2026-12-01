cmake_minimum_required(VERSION 3.24)
project(lightweaver LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Export compile_commands.json
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(FetchContent)

# SDL3
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
	SDL3
	GIT_REPOSITORY https://github.com/libsdl-org/SDL.git
	GIT_TAG release-3.2.0
	GIT_SHALLOW TRUE
)

# glm
FetchContent_Declare(
	glm
	GIT_REPOSITORY https://github.com/g-truc/glm.git
	GIT_TAG 1.0.1
	GIT_SHALLOW TRUE
)

# Vulkan
find_package(Vulkan REQUIRED)

# VMA
FetchContent_Declare(
	vma
	GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator
	GIT_TAG v3.4.0
	GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(SDL3 glm vma)

add_executable(
	lightweaver
	src/main.cpp
	src/application.h
	src/application.cpp
	src/vk_context.h
	src/vk_context.cpp
	src/window.h
	src/window.cpp
	src/vk_swapchain.h
	src/vk_swapchain.cpp
	src/vk_renderer.cpp
	src/vk_renderer.h
	src/vk_pipeline.h
	src/vk_pipeline.cpp
	src/vk_shader.h
	src/vma_impl.cpp
	src/assets.h
	src/assets.cpp
	src/fatal.h
	src/log.h
	src/vk_image.cpp
	src/vk_image.h
	src/camera.cpp
	src/camera.h
)

target_link_libraries(lightweaver PRIVATE SDL3::SDL3-static glm::glm Vulkan::Headers GPUOpen::VulkanMemoryAllocator)

target_compile_definitions(lightweaver PRIVATE
    # No link against vulkan-1, Vulkan-Hpp loads every entry point at runtime
    VK_NO_PROTOTYPES
    # Resizing the window is normal, so do not let it throw out of acquire/present
    VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
	# glm defaults to opengl's -1..1 depth, vulkan wants 0..1
	GLM_FORCE_DEPTH_ZERO_TO_ONE
	GLM_FORCE_RADIANS
)

# VMA is third party, so stop /W4 from shouting about its internals
get_target_property(vma_include_dirs GPUOpen::VulkanMemoryAllocator INTERFACE_INCLUDE_DIRECTORIES)
target_include_directories(lightweaver SYSTEM PRIVATE ${vma_include_dirs})

if (MSVC)
    target_compile_options(lightweaver PRIVATE /W4 /permissive-)
else ()
    target_compile_options(lightweaver PRIVATE -Wall -Wextra)
endif ()


# SHADERS
# Only standalone stages are listed. A shared .glsl is pulled in by #include and tracked through
# the depfile below, so compiling it on its own would just fail
file(GLOB shader_sources CONFIGURE_DEPENDS
	${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert
	${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag
	${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.comp
)
set(shader_spv "")

foreach (shader ${shader_sources})
	get_filename_component(shader_name ${shader} NAME)
	set(spv ${CMAKE_CURRENT_BINARY_DIR}/shaders/${shader_name}.spv)

	add_custom_command(
		OUTPUT ${spv}
		COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_CURRENT_BINARY_DIR}/shaders
		# -MD writes the list of files the shader #includes, and DEPFILE feeds it to ninja, so
		# editing a shared .glsl rebuilds everything that includes it
		COMMAND Vulkan::glslc -MD -MF ${spv}.d ${shader} -o ${spv}
		DEPFILE ${spv}.d
		DEPENDS ${shader}
		COMMENT "glslc ${shader_name}"
		VERBATIM
	)

	list(APPEND shader_spv ${spv})
endforeach ()

add_custom_target(shaders DEPENDS ${shader_spv})
add_dependencies(lightweaver shaders)