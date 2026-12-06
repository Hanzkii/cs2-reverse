cmake_minimum_required(VERSION 3.20)
project(cs2_reverse LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4 /EHsc)
endif()

if(WIN32)
    add_executable(cs2_sandbox sandbox/main.cpp)
    target_include_directories(cs2_sandbox PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(cs2_sandbox PRIVATE user32 d3d11 dxgi d3dcompiler)
endif()
