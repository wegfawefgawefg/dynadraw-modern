cmake_minimum_required(VERSION 3.16)
project(dynadraw_modern VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(DYNADRAW_USE_BUNDLED_SDL "Fetch SDL2 from source when a system package is unavailable" OFF)

add_executable(dynadraw_modern
    src/main.cpp
    src/app/App.cpp
    src/cli/Options.cpp
    src/core/Model.cpp
    src/io/PostScript.cpp
)

target_include_directories(dynadraw_modern PRIVATE src)

if (MSVC)
    target_compile_options(dynadraw_modern PRIVATE /W4 /permissive-)
else()
    target_compile_options(dynadraw_modern PRIVATE -Wall -Wextra -Wpedantic)
endif()

if (DYNADRAW_USE_BUNDLED_SDL)
    include(FetchContent)
    FetchContent_Declare(
        SDL2
        URL https://github.com/libsdl-org/SDL/archive/refs/tags/release-2.30.9.zip
    )
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(SDL2)

    if (TARGET SDL2::SDL2)
        target_link_libraries(dynadraw_modern PRIVATE SDL2::SDL2)
    elseif (TARGET SDL2-static)
        target_link_libraries(dynadraw_modern PRIVATE SDL2-static)
    else()
        message(FATAL_ERROR "Bundled SDL2 enabled but no expected SDL2 target was created.")
    endif()

    if (TARGET SDL2main)
        target_link_libraries(dynadraw_modern PRIVATE SDL2main)
    endif()
else()
    find_package(SDL2 QUIET)
    if (TARGET SDL2::SDL2)
        target_link_libraries(dynadraw_modern PRIVATE SDL2::SDL2)
    elseif (TARGET SDL2::SDL2-static)
        target_link_libraries(dynadraw_modern PRIVATE SDL2::SDL2-static)
    else()
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(SDL2 REQUIRED sdl2)
        target_include_directories(dynadraw_modern PRIVATE ${SDL2_INCLUDE_DIRS})
        target_link_libraries(dynadraw_modern PRIVATE ${SDL2_LIBRARIES})
        target_compile_options(dynadraw_modern PRIVATE ${SDL2_CFLAGS_OTHER})
        target_link_options(dynadraw_modern PRIVATE ${SDL2_LDFLAGS_OTHER})
    endif()
endif()
