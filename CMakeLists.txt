cmake_minimum_required(VERSION 3.20)
project(dynamic_audio LANGUAGES CXX RC)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(dynamic_audio WIN32
    src/main.cpp
    src/app.rc
)

target_compile_definitions(dynamic_audio PRIVATE
    UNICODE
    _UNICODE
    _WIN32_WINNT=0x0A00
)

target_link_libraries(dynamic_audio PRIVATE
    ole32
    uuid
    shell32
    user32
    gdi32
    advapi32
    dwmapi
    uxtheme
)

if(MINGW)
    target_link_options(dynamic_audio PRIVATE
        -municode
        -static-libgcc
        -static-libstdc++
    )
endif()

set_target_properties(dynamic_audio PROPERTIES
    OUTPUT_NAME "DynamicAudio"
)
