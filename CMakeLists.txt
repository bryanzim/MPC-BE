cmake_minimum_required(VERSION 3.24)

# MPCBE_BUILD_ALL configures four inner builds (MSVC and Clang, x86 and x64).
# Each inner build includes this file again with MPCBE_BUILD_ALL left OFF.
option(MPCBE_BUILD_ALL "Build x86 and x64 MPC-BE with both MSVC and Clang" OFF)
option(MPCBE_BUILD_AX_FILTERS "Build standalone .ax filter DLLs" ON)

if(MPCBE_BUILD_ALL)
    project(MPC-BE LANGUAGES NONE)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/MatrixBuild.cmake")
    return()
endif()

cmake_policy(SET CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
set(CMAKE_MFC_FLAG 1)

project(MPC-BE LANGUAGES C CXX RC)

if(NOT WIN32)
    message(FATAL_ERROR "MPC-BE builds on Windows.")
endif()
if(NOT MSVC)
    message(FATAL_ERROR
        "MPC-BE builds with MSVC or clang-cl (the Visual Studio ClangCL toolset). "
        "Configure with the Visual Studio generator, or pass -T ClangCL for Clang.")
endif()

# The Windows SDK dxva.h enum masks left-shift (~0), which is not a constant
# expression in C++17. Clang accepts the same expressions in C++20.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(CMAKE_CXX_STANDARD 20)
else()
    set(CMAKE_CXX_STANDARD 17)
endif()
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(MPCBE_ROOT "${CMAKE_SOURCE_DIR}")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCBE_ARCH "x64")
else()
    set(MPCBE_ARCH "x86")
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(MPCBE_COMPILER_TAG "clang")
else()
    set(MPCBE_COMPILER_TAG "msvc")
endif()
set(MPCBE_OUTPUT_DIR "${CMAKE_BINARY_DIR}/bin")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake")
mpc_write_revision()
add_custom_target(revision
    COMMAND "${CMAKE_COMMAND}" -DMPCBE_ROOT=${MPCBE_ROOT} -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.cmake"
    BYPRODUCTS "${MPCBE_ROOT}/revision.h" "${MPCBE_ROOT}/src/apps/mplayerc/res/mpc-be.exe.manifest")

add_compile_definitions(
    _WINDOWS
    WINDOWS
    WINVER=0x0A00
    _WIN32_WINNT=0x0A00
    _WIN32_IE=0x0800
    PSAPI_VERSION=2
    _USE_MATH_DEFINES
    __STDC_CONSTANT_MACROS
    _HAS_STD_BYTE=0
    $<$<CONFIG:Debug>:_DEBUG>
    $<$<CONFIG:Debug>:DEBUG>
    $<$<CONFIG:Release>:NDEBUG>
    $<$<CONFIG:Release>:_CRT_SECURE_NO_WARNINGS>)
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    add_compile_definitions(_WIN64 WIN64)
else()
    add_compile_definitions(WIN32)
endif()

add_compile_options(/MP /EHsc)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # MSVC accepts SSE4/AVX/AVX2 intrinsics without an /arch flag. Clang does not.
    add_compile_options(/arch:AVX2)
elseif(CMAKE_SIZEOF_VOID_P EQUAL 4)
    add_compile_options(/arch:SSE2)
endif()
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    add_compile_options(
        /clang:-Wno-non-pod-varargs
        /clang:-Wno-c++11-narrowing
        /clang:-Wno-register
        /clang:-fms-compatibility
        /clang:-fms-extensions
        /clang:-fno-delete-null-pointer-checks)
    include_directories(BEFORE
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/clang-mfc"
        "${CMAKE_CURRENT_SOURCE_DIR}/cmake/clang-compat")
endif()

add_library(mpc_platform INTERFACE)
target_include_directories(mpc_platform INTERFACE
    "${MPCBE_ROOT}"
    "${MPCBE_ROOT}/include"
    "${MPCBE_ROOT}/src"
    "${MPCBE_ROOT}/src/ExtLib/config"
    "${MPCBE_ROOT}/src/ExtLib/BaseClasses"
    "${MPCBE_ROOT}/src/ExtLib/ffmpeg"
    "${MPCBE_ROOT}/src/ExtLib/ffmpeg/compat/atomics/win32")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/mpc_helpers.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/prepare_deps.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ffmpeg.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/codecs.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/shaders.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/mpc_targets.cmake")

if((CMAKE_SIZEOF_VOID_P EQUAL 4) AND (NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang"))
    add_library(mpc_ucrt_x86_math STATIC "${MPCBE_ROOT}/cmake/ucrt_x86_math.c")
    mpc_set_output_dirs(mpc_ucrt_x86_math)
    if(TARGET MpaDecFilter_ax)
        target_link_libraries(MpaDecFilter_ax PRIVATE mpc_ucrt_x86_math)
    endif()
    if(TARGET MPCVideoDec_ax)
        target_link_libraries(MPCVideoDec_ax PRIVATE mpc_ucrt_x86_math)
    endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # ClangCL /O2 /Ob2 inlines Detours helpers and then emits empty function stubs.
    target_compile_options(Detours PRIVATE /Ob1)
endif()

message(STATUS "MPC-BE ${MPCBE_COMPILER_TAG} ${MPCBE_ARCH} -> ${MPCBE_OUTPUT_DIR}")
