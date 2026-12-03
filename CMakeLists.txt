cmake_minimum_required(VERSION 3.16)
project(Backrooms LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 源码为 UTF-8：让 MSVC 按 UTF-8 读取，消除 C4819 警告并避免中文注释解析问题
add_compile_options("$<$<C_COMPILER_ID:MSVC>:/utf-8>" "$<$<CXX_COMPILER_ID:MSVC>:/utf-8>")

# GLFW：优先系统安装；找不到则自动编译随包附带的 GLFW 3.4 源码（third_party/glfw）
find_package(glfw3 QUIET)
if(NOT glfw3_FOUND AND EXISTS ${CMAKE_SOURCE_DIR}/third_party/glfw/CMakeLists.txt)
    set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
    if(UNIX AND NOT APPLE)
        set(GLFW_BUILD_WAYLAND OFF CACHE BOOL "" FORCE)   # 只建 X11 后端，减少依赖
        set(GLFW_BUILD_X11 ON CACHE BOOL "" FORCE)
    endif()
    add_subdirectory(third_party/glfw EXCLUDE_FROM_ALL)
endif()
if(NOT glfw3_FOUND AND NOT TARGET glfw)
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
        pkg_check_modules(GLFW REQUIRED glfw3)
    endif()
endif()

find_package(OpenGL REQUIRED)

add_executable(backrooms
    main.cpp
    src/glad.c
)
target_include_directories(backrooms PRIVATE include)

if(TARGET glfw)
    target_link_libraries(backrooms PRIVATE glfw OpenGL::GL)
else()
    target_include_directories(backrooms PRIVATE ${GLFW_INCLUDE_DIRS})
    target_link_libraries(backrooms PRIVATE ${GLFW_LIBRARIES} OpenGL::GL)
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(backrooms PRIVATE m dl pthread)
endif()

# 把 shaders 目录复制到可执行文件旁边，保证运行时能从磁盘读到 .vert/.frag
add_custom_command(TARGET backrooms POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_SOURCE_DIR}/shaders $<TARGET_FILE_DIR:backrooms>/shaders)

# 自检工具（可选）：cmake --build . --target validate
add_executable(validate EXCLUDE_FROM_ALL validate.cpp src/glad.c)
target_include_directories(validate PRIVATE include)
if(TARGET glfw)
    target_link_libraries(validate PRIVATE glfw OpenGL::GL)
else()
    target_include_directories(validate PRIVATE ${GLFW_INCLUDE_DIRS})
    target_link_libraries(validate PRIVATE ${GLFW_LIBRARIES} OpenGL::GL)
endif()
if(UNIX AND NOT APPLE)
    target_link_libraries(validate PRIVATE m dl pthread)
endif()
