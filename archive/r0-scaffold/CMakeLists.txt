cmake_minimum_required(VERSION 3.20)
project(WinterPostcards CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Platform-specific flags
if(MSVC)
    add_compile_options(/W4 /permissive- /EHsc)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

# Find dependencies
find_package(OpenGL REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(glfw3 3.3 REQUIRED)

# Shared libraries
add_library(motion_core INTERFACE)
target_include_directories(motion_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/shared/motion
    ${CMAKE_CURRENT_SOURCE_DIR}/shared/render
)
target_link_libraries(motion_core INTERFACE glm::glm)

add_library(render_core INTERFACE)
target_include_directories(render_core INTERFACE
    ${CMAKE_CURRENT_SOURCE_DIR}/shared/render
    ${CMAKE_CURRENT_SOURCE_DIR}/shared/src
)
target_link_libraries(render_core INTERFACE glm::glm OpenGL::GL glfw)

# Unified WinterPostcards player (style picker via 'S' key)
add_executable(WinterPostcards
    shared/src/main.cpp
    shared/src/unified_renderer.cpp
    rev01-stylised/src/geometry.cpp
    rev01-stylised/src/renderer.cpp
    rev02-miniature/src/geometry.cpp
    rev02-miniature/src/renderer.cpp
)
target_link_libraries(WinterPostcards
    motion_core render_core glfw OpenGL::GL
)
target_include_directories(WinterPostcards PRIVATE
    shared/src
    shared/render
    shared/motion
    rev01-stylised/src
    rev02-miniature/src
)

# Install target
install(TARGETS WinterPostcards DESTINATION bin)
