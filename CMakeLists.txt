cmake_minimum_required(VERSION 3.20)
project(rectbench LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CTest)
option(RECTBENCH_BUILD_BENCHMARKS "Build the rendering benchmarks" ON)

add_library(rectbench_common INTERFACE)
target_include_directories(rectbench_common INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src/common)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

if(NOT RECTBENCH_BUILD_BENCHMARKS)
    return()
endif()

include(ExternalProject)

# =============================================================================
# Options
# =============================================================================

option(
    RECTBENCH_BUILD_THORVG
    "Build ThorVG from source instead of using pkg-config"
    OFF
)

# =============================================================================
# Find Dependencies
# =============================================================================

find_package(PkgConfig REQUIRED)

# -----------------------------------------------------------------------------
# Skia
# -----------------------------------------------------------------------------

find_package(unofficial-skia CONFIG QUIET)

if(unofficial-skia_FOUND)
    set(SKIA_LIBS unofficial::skia::skia)
else()
    message(FATAL_ERROR
        "Skia not found.\n"
        "Install it with:\n"
        "  ~/vcpkg/vcpkg install skia sdl3 --triplet arm64-osx\n"
        "Then configure CMake with:\n"
        "  -DCMAKE_TOOLCHAIN_FILE=~/vcpkg/scripts/buildsystems/vcpkg.cmake"
    )
endif()

# -----------------------------------------------------------------------------
# SDL3
# -----------------------------------------------------------------------------

pkg_check_modules(SDL3 QUIET IMPORTED_TARGET sdl3)

if(SDL3_FOUND)
    set(SDL3_LIBS PkgConfig::SDL3)
else()
    find_package(SDL3 CONFIG REQUIRED)

    if(TARGET SDL3::SDL3)
        set(SDL3_LIBS SDL3::SDL3)
    elseif(TARGET SDL3::SDL3-static)
        set(SDL3_LIBS SDL3::SDL3-static)
    else()
        message(FATAL_ERROR "SDL3 target not found.")
    endif()
endif()

# -----------------------------------------------------------------------------
# WebGPU
# -----------------------------------------------------------------------------

pkg_check_modules(WGPU REQUIRED IMPORTED_TARGET wgpu_native)
set(WGPU_LIBS PkgConfig::WGPU)

# =============================================================================
# ThorVG
# =============================================================================

if(RECTBENCH_BUILD_THORVG)

    # Build ThorVG from source using Meson.

    set(THORVG_INSTALL_DIR "${CMAKE_BINARY_DIR}/thorvg-install")
    set(THORVG_LIBRARY_DIR "${THORVG_INSTALL_DIR}/lib")

    ExternalProject_Add(
        thorvg_build

        GIT_REPOSITORY https://github.com/thorvg/thorvg.git
        GIT_TAG main
        GIT_SHALLOW TRUE

        PREFIX "${CMAKE_BINARY_DIR}/thorvg"

        CONFIGURE_COMMAND
            meson setup
                <SOURCE_DIR>/build
                <SOURCE_DIR>
                --prefix=${THORVG_INSTALL_DIR}
                --libdir=lib
                --buildtype=release
                -Ddefault_library=shared
                -Dbindings=cpp
                -Dloaders=all
                -Dsavers=all

        BUILD_COMMAND
            meson compile -C <SOURCE_DIR>/build

        INSTALL_COMMAND
            meson install -C <SOURCE_DIR>/build

        BUILD_BYPRODUCTS
            "${THORVG_LIBRARY_DIR}/${CMAKE_SHARED_LIBRARY_PREFIX}thorvg${CMAKE_SHARED_LIBRARY_SUFFIX}"
    )

    add_library(rectbench_thorvg UNKNOWN IMPORTED GLOBAL)

    set_target_properties(rectbench_thorvg PROPERTIES
        IMPORTED_LOCATION
            "${THORVG_LIBRARY_DIR}/${CMAKE_SHARED_LIBRARY_PREFIX}thorvg${CMAKE_SHARED_LIBRARY_SUFFIX}"

        INTERFACE_INCLUDE_DIRECTORIES
            "${THORVG_INSTALL_DIR}/include"
    )

    add_dependencies(rectbench_thorvg thorvg_build)

    set(THORVG_TARGET rectbench_thorvg)

else()

    # Use an installed ThorVG package through pkg-config.
    #
    # If thorvg.pc is not installed in a standard location,
    # add its directory to PKG_CONFIG_PATH.
    #
    # Example:
    #
    # export PKG_CONFIG_PATH=/path/to/thorvg/lib/pkgconfig:$PKG_CONFIG_PATH
    #

    pkg_check_modules(THORVG REQUIRED IMPORTED_TARGET thorvg-1)

    set(THORVG_TARGET PkgConfig::THORVG)

endif()

# =============================================================================
# Platform Frameworks
# =============================================================================

if(APPLE)

    set(SKIA_FRAMEWORKS
        "-framework CoreFoundation"
        "-framework CoreGraphics"
        "-framework CoreText"
        "-framework CoreServices"
        "-framework Metal"
        "-framework IOKit"
        "-framework AppKit"
        "-framework Foundation"
    )

    set(THORVG_FRAMEWORKS
        "-framework CoreGraphics"
        "-framework Metal"
        "-framework QuartzCore"
        "-framework Foundation"
        "-framework AppKit"
    )

else()

    set(SKIA_FRAMEWORKS)
    set(THORVG_FRAMEWORKS)

endif()

# =============================================================================
# Helper Functions
# =============================================================================

# SDL creates native macOS contexts. Mixing Homebrew Mesa with Apple's
# framework makes direct GL calls operate on a different context.
if(APPLE)
    set(BENCH_OPENGL "-framework OpenGL")
else()
    find_package(OpenGL REQUIRED)
    set(BENCH_OPENGL OpenGL::GL)
endif()

function(add_skia_benchmark NAME SOURCE)

    add_executable(${NAME} ${SOURCE})

    target_link_libraries(${NAME}
        PRIVATE
            rectbench_common
            ${SKIA_LIBS}
            ${SDL3_LIBS}
            ${SKIA_FRAMEWORKS}
            ${BENCH_OPENGL}
    )

endfunction()

function(add_thorvg_benchmark NAME SOURCE)

    add_executable(${NAME} ${SOURCE})

    target_link_libraries(${NAME}
        PRIVATE
            rectbench_common
            ${THORVG_TARGET}
            ${SDL3_LIBS}
            ${WGPU_LIBS}
            ${THORVG_FRAMEWORKS}
    )

    if(RECTBENCH_BUILD_THORVG)
        add_dependencies(${NAME} thorvg_build)
    endif()

endfunction()

# =============================================================================
# Skia Benchmarks
# =============================================================================

add_skia_benchmark(blend_skia_sdl          src/skia/blend_skia_sdl.cpp)
add_skia_benchmark(rect_skia_sdl           src/skia/rectbench_skia_sdl.cpp)
add_skia_benchmark(circle_skia_sdl         src/skia/circlebench_skia_sdl.cpp)
add_skia_benchmark(stroke_skia_sdl         src/skia/strokebench_skia_sdl.cpp)
add_skia_benchmark(strokedash_skia_sdl     src/skia/strokebench_skia_sdl.cpp)
target_compile_definitions(strokedash_skia_sdl PRIVATE RECTBENCH_STROKE_DASH)
add_skia_benchmark(image_skia_sdl          src/skia/imagebench_skia_sdl.cpp)
add_skia_benchmark(multiimage_skia_sdl     src/skia/multiimagebench_skia_sdl.cpp)
add_skia_benchmark(lineargradient_skia_sdl src/skia/lineargradientbench_skia_sdl.cpp)
add_skia_benchmark(radialgradient_skia_sdl src/skia/radialgradientbench_skia_sdl.cpp)
add_skia_benchmark(strokerect_skia_sdl     src/skia/strokerectbench_skia_sdl.cpp)

# =============================================================================
# ThorVG Benchmarks
# =============================================================================

add_thorvg_benchmark(blend_tvg_sdl          src/thorvg/blend_thorvg_sdl.cpp)
add_thorvg_benchmark(rect_tvg_sdl           src/thorvg/rectbench_thorvg_sdl.cpp)
add_thorvg_benchmark(circle_tvg_sdl         src/thorvg/circlebench_thorvg_sdl.cpp)
add_thorvg_benchmark(stroke_tvg_sdl         src/thorvg/strokebench_thorvg_sdl.cpp)
add_thorvg_benchmark(strokedash_tvg_sdl     src/thorvg/strokebench_thorvg_sdl.cpp)
target_compile_definitions(strokedash_tvg_sdl PRIVATE RECTBENCH_STROKE_DASH)
add_thorvg_benchmark(image_tvg_sdl          src/thorvg/imagebench_thorvg_sdl.cpp)
add_thorvg_benchmark(multiimage_tvg_sdl     src/thorvg/multiimagebench_thorvg_sdl.cpp)
add_thorvg_benchmark(lineargradient_tvg_sdl src/thorvg/lineargradientbench_thorvg_sdl.cpp)
add_thorvg_benchmark(radialgradient_tvg_sdl src/thorvg/radialgradientbench_thorvg_sdl.cpp)
add_thorvg_benchmark(strokerect_tvg_sdl     src/thorvg/strokerectbench_thorvg_sdl.cpp)

# =============================================================================
# Configuration Summary
# =============================================================================

message(STATUS "")
message(STATUS "========== Rectbench Configuration ==========")
message(STATUS "Skia        : ${SKIA_LIBS}")
message(STATUS "SDL3        : ${SDL3_LIBS}")
message(STATUS "WebGPU      : pkg-config (wgpu_native)")

if(RECTBENCH_BUILD_THORVG)
    message(STATUS "ThorVG      : source build")
    message(STATUS "Install Dir : ${THORVG_INSTALL_DIR}")
else()
    message(STATUS "ThorVG      : pkg-config")
    message(STATUS "Version     : ${THORVG_VERSION}")
endif()

message(STATUS "=============================================")
