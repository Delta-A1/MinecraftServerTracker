cmake_minimum_required(VERSION 3.20)
project(MinecraftServerTracker LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_WIN32_EXECUTABLE TRUE)

add_executable(MinecraftServerTracker main.cpp app_icon.rc)
target_compile_definitions(MinecraftServerTracker PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_link_libraries(MinecraftServerTracker PRIVATE
    ws2_32 gdi32 user32 gdiplus crypt32 ole32 winhttp comctl32 shell32
    propsys shlwapi uuid runtimeobject advapi32
)

if(MSVC)
    target_compile_options(MinecraftServerTracker PRIVATE /O2 /GL /MT /GS /sdl /guard:cf /utf-8)
    target_link_options(MinecraftServerTracker PRIVATE /DYNAMICBASE /HIGHENTROPYVA /NXCOMPAT /guard:cf /OPT:REF /OPT:ICF)
endif()
