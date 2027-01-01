cmake_minimum_required(VERSION 3.20)
project(LoM C CXX)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(imgui URL https://github.com/ocornut/imgui/archive/refs/tags/v1.91.5.tar.gz)
FetchContent_Declare(stb URL https://github.com/nothings/stb/archive/refs/heads/master.tar.gz)
FetchContent_MakeAvailable(imgui stb)
find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
  set(SDL_SHARED OFF)
  set(SDL_STATIC ON)
  FetchContent_Declare(SDL2 URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
  FetchContent_MakeAvailable(SDL2)
endif()
find_package(OpenGL REQUIRED)
find_package(Python3 REQUIRED COMPONENTS Interpreter)

add_executable(LoM_Launcher launcher/main.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp ${imgui_SOURCE_DIR}/imgui_draw.cpp ${imgui_SOURCE_DIR}/imgui_tables.cpp ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_sdl2.cpp ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp ${imgui_SOURCE_DIR}/misc/cpp/imgui_stdlib.cpp)
target_include_directories(LoM_Launcher PRIVATE ${imgui_SOURCE_DIR} ${imgui_SOURCE_DIR}/backends ${imgui_SOURCE_DIR}/misc/cpp ${stb_SOURCE_DIR})
target_compile_definitions(LoM_Launcher PRIVATE SDL_MAIN_HANDLED)
if(TARGET SDL2::SDL2-static)
  target_link_libraries(LoM_Launcher PRIVATE SDL2::SDL2-static OpenGL::GL)
else()
  target_link_libraries(LoM_Launcher PRIVATE SDL2::SDL2 OpenGL::GL)
endif()
if(MINGW)
  target_link_options(LoM_Launcher PRIVATE -static)
endif()
add_custom_command(TARGET LoM_Launcher POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:LoM_Launcher> ${CMAKE_SOURCE_DIR})

if(WIN32)
  set(EXT .exe)
  set(RT runtime_win64_win32.exe)
else()
  set(EXT "")
  set(RT runtime_linux_x11)
endif()
add_custom_target(runtime ALL
  COMMAND ${Python3_EXECUTABLE} switchrecomp.py --build-runtime --cc ${CMAKE_C_COMPILER}
  COMMAND ${CMAKE_COMMAND} -E copy bin/${RT} LoM${EXT}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
add_custom_target(gamecode ALL
  COMMAND ${Python3_EXECUTABLE} tools/build_code.py --cc ${CMAKE_C_COMPILER}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR} VERBATIM)
