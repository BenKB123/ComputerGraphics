cmake_minimum_required(VERSION 3.12)
project(lab2)

find_package(OpenGL REQUIRED)
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

add_subdirectory(external)

include_directories(
	external/glfw-3.1.2/include/
	external/glm-0.9.7.1/
	external/glad-3.3/include/
	external/
	lab2/
)

add_executable(lab2_building
	lab2/lab2_building.cpp
	lab2/render/shader.cpp
)
target_link_libraries(lab2_building
	OpenGL::GL
	glfw
	glad
)

find_package(Python3 3.6 REQUIRED COMPONENTS Interpreter)
set(SKIER_HEADER "${CMAKE_CURRENT_BINARY_DIR}/generated/skier_data.h")
add_custom_command(
    OUTPUT "${SKIER_HEADER}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/generated"
    COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/extract_skier.py"
            "${CMAKE_CURRENT_SOURCE_DIR}/lab2/skier_n8syvt.glb" "${SKIER_HEADER}"
    DEPENDS extract_skier.py lab2/skier_n8syvt.glb
    VERBATIM
)
target_sources(lab2_building PRIVATE "${SKIER_HEADER}")
target_include_directories(lab2_building PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
