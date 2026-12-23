cmake_minimum_required(VERSION 3.20)
project(rnscratch LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)

add_library(quickjs STATIC
    third_party/quickjs/dtoa.c 
    third_party/quickjs/libregexp.c 
    third_party/quickjs/libunicode.c 
    third_party/quickjs/quickjs.c
)

target_include_directories(quickjs PUBLIC third_party/quickjs)
target_compile_definitions(quickjs PRIVATE _GNU_SOURCE)
target_link_libraries(quickjs PUBLIC m)

find_package(SDL3 REQUIRED)
find_package(Threads REQUIRED)

add_executable(rnscratch
    main.cpp
    src/libs/jsRuntime/js_runtime.cpp
    src/libs/renderingEngine/clip_stack.cpp
    src/libs/renderingEngine/sdl_window.cpp
)
target_link_libraries(rnscratch PRIVATE quickjs SDL3::SDL3 Threads::Threads)
