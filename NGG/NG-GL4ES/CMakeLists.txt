cmake_minimum_required(VERSION 3.10)

project(ng_gl4es)

option(NGG_ENABLE_LTO "Enable interprocedural optimization (LTO)" ON)
if (NGG_ENABLE_LTO AND NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    include(CheckIPOSupported)
    check_ipo_supported(RESULT LTOSupported OUTPUT LTOError)
    if (LTOSupported)
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
    endif()
endif()

if (NOT CMAKE_BUILD_TYPE STREQUAL "Debug")
    if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
        add_compile_options(-g0 -O3 -ffunction-sections -fdata-sections)
        add_link_options(-Wl,--gc-sections)
    elseif (CMAKE_CXX_COMPILER_ID MATCHES "MSVC")
        add_compile_options(/O2 /GL)
    endif()
endif()

# glslang & SPIRV-Cross

set(ENABLE_RTTI                ON  CACHE BOOL "Enables RTTI (will be took by glslang)" FORCE)
set(ENABLE_HLSL                OFF CACHE BOOL "Disable HLSL input for glslang" FORCE)
set(BUILD_EXTERNAL             OFF CACHE BOOL "Disable build external dependencies for glslang" FORCE)
set(ENABLE_GLSLANG_BINARIES    OFF CACHE BOOL "Disable glslangValidator/spirv-remap" FORCE)
set(ENABLE_OPT                 OFF CACHE BOOL "Disable SPIRV-Tools opt usage in glslang" FORCE)
set(BUILD_EXTERNAL             OFF CACHE BOOL "Don't build external deps in External/" FORCE)

set(SPIRV_CROSS_ENABLE_C_API   ON  CACHE BOOL "Enable C API" FORCE)
set(SPIRV_CROSS_ENABLE_GLSL    ON  CACHE BOOL "Enable GLSL backend" FORCE)
set(SPIRV_CROSS_ENABLE_REFLECT OFF CACHE BOOL "Disable reflect" FORCE)
set(SPIRV_CROSS_ENABLE_HLSL    OFF CACHE BOOL "Disable HLSL backend" FORCE)
set(SPIRV_CROSS_ENABLE_MSL     OFF CACHE BOOL "Disable MSL backend" FORCE)
set(SPIRV_CROSS_ENABLE_CPP     OFF CACHE BOOL "Disable C++ API target" FORCE)
set(SPIRV_CROSS_CLI            OFF CACHE BOOL "Disable CLI binary" FORCE)
set(SPIRV_CROSS_STATIC         ON  CACHE BOOL "Prefer static libs" FORCE)
set(SPIRV_CROSS_ENABLE_UTIL    OFF  CACHE BOOL "Disable util" FORCE)

add_subdirectory(3rdparty/glslang)
if(TARGET glslang AND NOT TARGET glslang::glslang)
    add_library(glslang::glslang ALIAS glslang)
endif()
add_subdirectory(3rdparty/SPIRV-Cross)

enable_language(CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -fvisibility=hidden")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -fPIC -DNO_GBM -DDEFAULT_ES=3 -fvisibility=hidden")

if(ANDROID)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -DNOX11")
endif()

include_directories(${CMAKE_SOURCE_DIR}/include )

set(C_SRC_FILES
    src/gl/string_utils.c
    src/gl/cJSON.c
    src/gl/config.c
    src/gl/arbconverter.c
    src/gl/arbgenerator.c
    src/gl/arbhelper.c
    src/gl/arbparser.c
    src/gl/array.c
    src/gl/blend.c
    src/gl/blit.c
    src/gl/buffers.c
    src/gl/build_info.c
    src/gl/debug.c
    src/gl/decompress.c
    src/gl/depth.c
    src/gl/directstate.c
    src/gl/drawing.c
    src/gl/enable.c
    src/gl/envvars.c
    src/gl/eval.c
    src/gl/face.c
    src/gl/fog.c
    src/gl/fpe.c
    src/gl/fpe_cache.c
    src/gl/fpe_shader.c
    src/gl/framebuffers.c
    src/gl/gl_lookup.c
    src/gl/gl4es.c
    src/gl/glstate.c
    src/gl/hint.c
    src/gl/init.c
    src/gl/light.c
    src/gl/line.c
    src/gl/list.c
    src/gl/listdraw.c
    src/gl/listrl.c
    src/gl/loader.c
    src/gl/logs.c
    src/gl/ngg_rust.c
    src/gl/ngg_perf.c
    src/gl/ngg_upscale.c
    src/gl/ngg_gl32.c
    src/gl/ngg_gl_compat.c
    src/gl/matrix.c
    src/gl/matvec.c
    src/gl/oldprogram.c
    src/gl/pixel.c
    src/gl/planes.c
    src/gl/pointsprite.c
    src/gl/preproc.c
    src/gl/program.c
    src/gl/queries.c
    src/gl/raster.c
    src/gl/render.c
    src/gl/shader.c
    src/gl/shaderconv.c
    src/gl/shader_hacks.c
    src/gl/stack.c
    src/gl/stencil.c
    src/gl/stubs.c
    src/gl/texenv.c
    src/gl/texgen.c
    src/gl/texture.c
    src/gl/texture_compressed.c
    src/gl/texture_params.c
    src/gl/texture_read.c
    src/gl/texture_3d.c
    src/gl/uniform.c
    src/gl/vertexattrib.c
    src/gl/wrap/gl4eswraps.c
    src/gl/wrap/gles.c
    src/gl/wrap/glstub.c
    src/gl/wrap/glesnative.cpp
    src/gl/math/matheval.c
    src/glx/hardext.c
    src/glx/lookup.c
    src/glx/gbm.c
    src/glx/streaming.c
    src/gl/vgpu/shaderconv.c
    src/gl/samplers.c
)

if(NOT ANDROID)
    list(APPEND C_SRC_FILES src/glx/glx.c)
endif()

set(CPP_SRC_FILES
    src/gl/glsl/glsl_for_es.cpp
    src/gl/getter.cpp
)

set(SRC_FILES ${CPP_SRC_FILES} ${C_SRC_FILES})

add_library(ng_gl4es SHARED ${SRC_FILES})

target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE
    glslang::glslang
    spirv-cross-c
)

# glslang 13+ keeps GlslangToSpv() in a separate SPIRV library.
if(TARGET SPIRV)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE SPIRV)
elseif(TARGET glslang::SPIRV)
    target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE glslang::SPIRV)
endif()

if(MACOS)
    # iOS
    target_link_libraries(${CMAKE_PROJECT_NAME} PUBLIC
        "-F${CMAKE_SOURCE_DIR}/external"
        "-framework libEGL"
        "-framework libGLESv2"
        "-framework Metal"
        "-framework Foundation"
        "-framework QuartzCore"
    )
else()
if(ANDROID)
    # Android
    target_link_libraries(${CMAKE_PROJECT_NAME} PUBLIC
        android
        log
    )
else()
    # Nothing to link
endif()
endif()

target_include_directories(ng_gl4es PUBLIC
    ${CMAKE_SOURCE_DIR}/include
)

# NGG: Rust renderer core (shader fast-path + caches + device tuning).
# The crate is dependency-free and linked statically into libng_gl4es.so.
option(NGG_USE_RUST "Build and link the Rust renderer core (NGG/ngg-rs)" ON)
if(NGG_USE_RUST AND ANDROID)
    find_program(NGG_CARGO_EXECUTABLE NAMES cargo
        HINTS "$ENV{HOME}/.cargo/bin" "/root/.cargo/bin" "$ENV{CARGO_HOME}/bin")
    if(NGG_CARGO_EXECUTABLE)
        set(NGG_RS_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../ngg-rs")
        set(NGG_RS_TARGET_DIR "${CMAKE_CURRENT_BINARY_DIR}/ngg-rs-target")
        if(CMAKE_ANDROID_ARCH_ABI STREQUAL "arm64-v8a")
            set(NGG_RUST_TARGET "aarch64-linux-android")
        elseif(CMAKE_ANDROID_ARCH_ABI STREQUAL "armeabi-v7a")
            set(NGG_RUST_TARGET "armv7-linux-androideabi")
        elseif(CMAKE_ANDROID_ARCH_ABI STREQUAL "x86_64")
            set(NGG_RUST_TARGET "x86_64-linux-android")
        else()
            set(NGG_RUST_TARGET "")
        endif()
        if(NGG_RUST_TARGET)
            set(NGG_RS_LIB "${NGG_RS_TARGET_DIR}/${NGG_RUST_TARGET}/release/libngg_core.a")
            file(GLOB NGG_RS_SOURCES "${NGG_RS_DIR}/src/*.rs")
            add_custom_command(
                OUTPUT "${NGG_RS_LIB}"
                COMMAND ${CMAKE_COMMAND} -E env "CARGO_TARGET_DIR=${NGG_RS_TARGET_DIR}"
                        "${NGG_CARGO_EXECUTABLE}" build --release --offline
                        --target ${NGG_RUST_TARGET}
                        --manifest-path "${NGG_RS_DIR}/Cargo.toml"
                DEPENDS "${NGG_RS_DIR}/Cargo.toml" "${NGG_RS_DIR}/prebundle.bin" ${NGG_RS_SOURCES}
                WORKING_DIRECTORY "${NGG_RS_DIR}"
                COMMENT "Building Rust renderer core (ngg_core) for ${NGG_RUST_TARGET}"
                VERBATIM
            )
            add_custom_target(ngg_rust_core DEPENDS "${NGG_RS_LIB}")
            add_library(ngg_core STATIC IMPORTED GLOBAL)
            set_target_properties(ngg_core PROPERTIES IMPORTED_LOCATION "${NGG_RS_LIB}")
            add_dependencies(${CMAKE_PROJECT_NAME} ngg_rust_core)
            target_link_libraries(${CMAKE_PROJECT_NAME} PRIVATE ngg_core)
            target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE NGG_USE_RUST=1)
            message(STATUS "NGG: Rust core enabled (${NGG_RS_LIB})")
        else()
            message(WARNING "NGG: unsupported ABI '${CMAKE_ANDROID_ARCH_ABI}', Rust core disabled")
        endif()
    else()
        message(WARNING "NGG: cargo not found, Rust core disabled (C fallback only)")
    endif()
endif()

set_target_properties(${CMAKE_PROJECT_NAME} PROPERTIES
    LINK_FLAGS "-Wl,--strip-all"
)
