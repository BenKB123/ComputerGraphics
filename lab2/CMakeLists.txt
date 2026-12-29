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
	external/tinygltf-2.9.3/
	external/
	lab2/
)

add_executable(main
	lab2/main.cpp
	lab2/render/shader.cpp
)
target_compile_features(main PRIVATE cxx_std_17)
target_link_libraries(main
	OpenGL::GL
	glfw
	glad
)


if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lab2/tests/ray_queries.cpp")
    # Run from lab2/lab2 so the test uses the same relative shader paths as main.
    add_executable(ray_tests EXCLUDE_FROM_ALL
        lab2/tests/ray_queries.cpp
        lab2/render/shader.cpp
    )
    target_compile_features(ray_tests PRIVATE cxx_std_17)
    target_link_libraries(ray_tests OpenGL::GL glfw glad)
endif()
