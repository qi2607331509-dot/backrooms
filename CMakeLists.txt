cmake_minimum_required(VERSION 3.16)
project(backrooms LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# ---- 第三方库：GLFW 随仓库提供，直接作为子工程编译 ----
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory(third_party/glfw-3.4 EXCLUDE_FROM_ALL)

find_package(OpenGL REQUIRED)

add_executable(backrooms
    src/main.cpp
    src/Level.cpp
    src/Renderer.cpp
    src/Minimap.cpp
    src/Capture.cpp
    third_party/glad/src/glad.c
)

target_include_directories(backrooms PRIVATE
    third_party/glad_include
    third_party
    third_party/glfw-3.4/include
)

target_link_libraries(backrooms PRIVATE glfw OpenGL::GL)

# 着色器目录只在运行时需要，编译期不受影响；这里复制到输出目录，方便直接双击运行
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/shaders
            $<TARGET_FILE_DIR:backrooms>/shaders
)

if (MSVC)
    target_compile_options(backrooms PRIVATE /utf-8 /W3)
endif()