# dav1d and FDK-AAC are linked by the MSVC or Clang player, so they use that toolchain.
# FFmpeg still compiles against their headers with MinGW.

set(MPCBE_CODEC_BUILD_DIR "${CMAKE_BINARY_DIR}/codecs")
file(MAKE_DIRECTORY "${MPCBE_CODEC_BUILD_DIR}")

find_program(MPCBE_MESON meson
    HINTS "${MPCBE_MINGW_ROOT}/bin" "${MPCBE_MSYS_ROOT}/mingw64/bin" "${MPCBE_MSYS_ROOT}/usr/bin")
find_program(MPCBE_NINJA ninja
    HINTS "${MPCBE_MINGW_ROOT}/bin" "${MPCBE_MSYS_ROOT}/mingw64/bin" "${MPCBE_MSYS_ROOT}/usr/bin")
if(NOT MPCBE_MESON OR NOT MPCBE_NINJA)
    message(FATAL_ERROR "meson and ninja are required to build dav1d.")
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(MPCBE_CODEC_CC "clang-cl")
    set(MPCBE_CODEC_TOOLSET "ClangCL")
else()
    set(MPCBE_CODEC_CC "cl")
    set(MPCBE_CODEC_TOOLSET "")
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCBE_CODEC_ARCH "x64")
else()
    set(MPCBE_CODEC_ARCH "Win32")
endif()

set(MPCBE_DAV1D_LIB "${MPCBE_CODEC_BUILD_DIR}/dav1d/dav1d.lib")
set(MPCBE_FDK_LIB "${MPCBE_CODEC_BUILD_DIR}/fdk-aac/fdk-aac.lib")

add_custom_command(
    OUTPUT "${MPCBE_DAV1D_LIB}"
    COMMAND "${CMAKE_COMMAND}"
            -DCODEC_SOURCE=${MPCBE_ROOT}/src/ExtLib/dav1d
            -DCODEC_BUILD=${MPCBE_CODEC_BUILD_DIR}/dav1d
            -DCODEC_MESON=${MPCBE_MESON}
            -DCODEC_NINJA=${MPCBE_NINJA}
            -DCODEC_CC=${MPCBE_CODEC_CC}
            -DCODEC_VCRT=mt
            -DCODEC_X64=${MPCBE_FFMPEG_X64}
            -P "${MPCBE_ROOT}/cmake/build_dav1d.cmake"
    COMMENT "Building dav1d"
    VERBATIM)
add_custom_target(dav1d_build DEPENDS "${MPCBE_DAV1D_LIB}")

add_custom_command(
    OUTPUT "${MPCBE_FDK_LIB}"
    COMMAND "${CMAKE_COMMAND}"
            -DCODEC_SOURCE=${MPCBE_ROOT}/src/ExtLib/fdk-aac
            -DCODEC_BUILD=${MPCBE_CODEC_BUILD_DIR}/fdk-aac
            -DCODEC_CMAKE=${CMAKE_COMMAND}
            -DCODEC_GENERATOR=${CMAKE_GENERATOR}
            -DCODEC_ARCH=${MPCBE_CODEC_ARCH}
            -DCODEC_TOOLSET=${MPCBE_CODEC_TOOLSET}
            -P "${MPCBE_ROOT}/cmake/build_fdk_aac.cmake"
    COMMENT "Building FDK-AAC"
    VERBATIM)
add_custom_target(fdk_aac_build DEPENDS "${MPCBE_FDK_LIB}")

# MSVC and the decoder pragmas consume .lib names from the codec library directory.
set(MPCBE_DAV1D_MSVC_LIB "${MPCBE_CODEC_LIBDIR}/libdav1d.lib")
set(MPCBE_DAV1D_MSVC_A "${MPCBE_CODEC_LIBDIR}/libdav1d.a")
set(MPCBE_FDK_MSVC_LIB "${MPCBE_CODEC_LIBDIR}/fdk-aac.lib")

add_custom_command(
    OUTPUT "${MPCBE_DAV1D_MSVC_LIB}" "${MPCBE_DAV1D_MSVC_A}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MPCBE_DAV1D_LIB}" "${MPCBE_DAV1D_MSVC_LIB}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MPCBE_DAV1D_LIB}" "${MPCBE_DAV1D_MSVC_A}"
    DEPENDS dav1d_build
    COMMENT "Staging dav1d for the MSVC link"
    VERBATIM)
add_custom_target(dav1d_stage DEPENDS "${MPCBE_DAV1D_MSVC_LIB}" "${MPCBE_DAV1D_MSVC_A}")

add_custom_command(
    OUTPUT "${MPCBE_FDK_MSVC_LIB}"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${MPCBE_FDK_LIB}" "${MPCBE_FDK_MSVC_LIB}"
    DEPENDS fdk_aac_build
    COMMENT "Staging FDK-AAC for the MSVC link"
    VERBATIM)
add_custom_target(fdk_aac_stage DEPENDS "${MPCBE_FDK_MSVC_LIB}")

add_library(mpc_codec_libs INTERFACE)
target_link_directories(mpc_codec_libs INTERFACE "${MPCBE_CODEC_LIBDIR}")
target_link_libraries(mpc_codec_libs INTERFACE
    "${MPCBE_FDK_MSVC_LIB}"
    "${MPCBE_DAV1D_MSVC_LIB}")
add_dependencies(mpc_codec_libs dav1d_stage fdk_aac_stage)
