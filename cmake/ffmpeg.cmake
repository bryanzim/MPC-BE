# FFmpeg is still built with the existing MinGW makefile. The player and
# filters are compiled with MSVC or clang-cl, matching the Visual Studio build.

set(MPCBE_MSYS_ROOT "C:/msys64" CACHE PATH "MSYS2 root used to build FFmpeg")
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCBE_MINGW_ROOT "${MPCBE_MSYS_ROOT}/mingw64")
    set(MPCBE_MINGW_TRIPLE "x86_64-w64-mingw32")
    set(MPCBE_FFMPEG_BIT "64")
    set(MPCBE_CODEC_LIBDIR "${MPCBE_ROOT}/lib64")
else()
    set(MPCBE_MINGW_ROOT "${MPCBE_MSYS_ROOT}/mingw32")
    set(MPCBE_MINGW_TRIPLE "i686-w64-mingw32")
    set(MPCBE_FFMPEG_BIT "32")
    set(MPCBE_CODEC_LIBDIR "${MPCBE_ROOT}/lib")
endif()

# MSYS make handles the long FFmpeg archive command lines. mingw32-make does not.
if(MPCBE_MAKE MATCHES "mingw32-make")
    unset(MPCBE_MAKE CACHE)
endif()
find_program(MPCBE_MAKE NAMES make
    HINTS "${MPCBE_MSYS_ROOT}/usr/bin" "${MPCBE_MINGW_ROOT}/bin")
find_program(MPCBE_NASM nasm HINTS "C:/NASM")
find_program(MPCBE_MINGW_AR NAMES ar HINTS "${MPCBE_MINGW_ROOT}/bin" NO_DEFAULT_PATH)
if(NOT MPCBE_MAKE)
    message(FATAL_ERROR "MSYS make was not found. Install MSYS2 to build FFmpeg.")
endif()
if(NOT MPCBE_NASM)
    message(FATAL_ERROR "nasm.exe was not found. FFmpeg needs NASM on PATH or in C:/NASM.")
endif()
if(NOT MPCBE_MINGW_AR)
    message(FATAL_ERROR "MinGW ar.exe was not found under ${MPCBE_MINGW_ROOT}/bin.")
endif()

# Current MSYS2 packages ship unprefixed ar.exe. ffmpeg.mak invokes ${GCC_PREFIX}ar.
set(MPCBE_MINGW_SHIM "${CMAKE_BINARY_DIR}/mingw-shim")
file(MAKE_DIRECTORY "${MPCBE_MINGW_SHIM}")
file(COPY_FILE "${MPCBE_MINGW_AR}" "${MPCBE_MINGW_SHIM}/${MPCBE_MINGW_TRIPLE}-ar.exe" ONLY_IF_DIFFERENT)
file(COPY_FILE "${MPCBE_MINGW_AR}" "${MPCBE_MINGW_SHIM}/ar.exe" ONLY_IF_DIFFERENT)

file(GLOB MPCBE_LIBGCC_CANDIDATES "${MPCBE_MINGW_ROOT}/lib/gcc/${MPCBE_MINGW_TRIPLE}/*/libgcc.a")
list(SORT MPCBE_LIBGCC_CANDIDATES)
list(REVERSE MPCBE_LIBGCC_CANDIDATES)
list(GET MPCBE_LIBGCC_CANDIDATES 0 MPCBE_LIBGCC)
set(MPCBE_LIBMINGWEX_SRC "${MPCBE_MINGW_ROOT}/lib/libmingwex.a")
if(EXISTS "${MPCBE_CODEC_LIBDIR}/libmingwex.a")
    set(MPCBE_LIBMINGWEX_SRC "${MPCBE_CODEC_LIBDIR}/libmingwex.a")
endif()
if(EXISTS "${MPCBE_CODEC_LIBDIR}/libgcc.a")
    set(MPCBE_LIBGCC "${MPCBE_CODEC_LIBDIR}/libgcc.a")
endif()
if(NOT EXISTS "${MPCBE_LIBGCC}" OR NOT EXISTS "${MPCBE_LIBMINGWEX_SRC}")
    message(FATAL_ERROR "MinGW runtime libraries were not found under ${MPCBE_MINGW_ROOT}.")
endif()

# Stock MSYS2 libmingwex exports CRT names such as strtold and _fpreset.
# Keep the objects and hide those names so the MSVC CRT remains unique.
find_program(MPCBE_MINGW_OBJCOPY NAMES objcopy HINTS "${MPCBE_MINGW_ROOT}/bin" NO_DEFAULT_PATH)
if(NOT MPCBE_MINGW_OBJCOPY)
    message(FATAL_ERROR "MinGW objcopy was not found under ${MPCBE_MINGW_ROOT}/bin.")
endif()
set(MPCBE_LIBMINGWEX "${CMAKE_BINARY_DIR}/libmingwex.a")
file(COPY_FILE "${MPCBE_LIBMINGWEX_SRC}" "${MPCBE_LIBMINGWEX}")
set(MPCBE_MINGWEX_TMP "${CMAKE_BINARY_DIR}/mingwex-tmp")
file(MAKE_DIRECTORY "${MPCBE_MINGWEX_TMP}")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/hide_mingwex_crt.cmake")
mpc_hide_mingwex_crt_symbols()

set(MPCBE_MINGW_COMPAT_SOURCES "${MPCBE_ROOT}/cmake/mingw_compat.c")
if(CMAKE_SIZEOF_VOID_P EQUAL 4)
    list(APPEND MPCBE_MINGW_COMPAT_SOURCES "${MPCBE_ROOT}/cmake/mingw_compat_x86.c")
endif()
add_library(mpc_mingw_runtime STATIC ${MPCBE_MINGW_COMPAT_SOURCES})
target_link_libraries(mpc_mingw_runtime PUBLIC "${MPCBE_LIBGCC}" "${MPCBE_LIBMINGWEX}")
mpc_set_output_dirs(mpc_mingw_runtime)

add_library(mpc_codec_libs INTERFACE)
target_link_directories(mpc_codec_libs INTERFACE "${MPCBE_CODEC_LIBDIR}")
target_link_libraries(mpc_codec_libs INTERFACE
    "${MPCBE_CODEC_LIBDIR}/fdk-aac.lib"
    "${MPCBE_CODEC_LIBDIR}/libdav1d.a")

set(MPCBE_FFMPEG_BINDIR "${CMAKE_BINARY_DIR}/ffmpeg")
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(MPCBE_FFMPEG_CONFIG "Debug")
    set(MPCBE_FFMPEG_DEBUG "debug")
else()
    # Visual Studio generators are multi-config; build the Release FFmpeg library.
    set(MPCBE_FFMPEG_CONFIG "Release")
    set(MPCBE_FFMPEG_DEBUG "")
endif()
if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCBE_FFMPEG_PLATFORM "x64")
else()
    set(MPCBE_FFMPEG_PLATFORM "Win32")
endif()
set(MPCBE_FFMPEG_LIB "${MPCBE_FFMPEG_BINDIR}/lib/${MPCBE_FFMPEG_CONFIG}_${MPCBE_FFMPEG_PLATFORM}/ffmpeg.lib")

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    set(MPCBE_FFMPEG_X64 ON)
else()
    set(MPCBE_FFMPEG_X64 OFF)
endif()
if(MPCBE_FFMPEG_DEBUG)
    set(MPCBE_FFMPEG_DEBUG_FLAG ON)
else()
    set(MPCBE_FFMPEG_DEBUG_FLAG OFF)
endif()

add_custom_command(
    OUTPUT "${MPCBE_FFMPEG_LIB}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${MPCBE_FFMPEG_BINDIR}"
    COMMAND "${CMAKE_COMMAND}"
            -DFFMPEG_SOURCE=${MPCBE_ROOT}/src/ExtLib/ffmpeg
            -DFFMPEG_MAKE=${MPCBE_MAKE}
            -DFFMPEG_BINDIR=${MPCBE_FFMPEG_BINDIR}
            -DFFMPEG_MSYS=${MPCBE_MSYS_ROOT}
            -DFFMPEG_MINGW=${MPCBE_MINGW_ROOT}
            -DFFMPEG_SHIM=${MPCBE_MINGW_SHIM}
            -DFFMPEG_X64=${MPCBE_FFMPEG_X64}
            -DFFMPEG_DEBUG=${MPCBE_FFMPEG_DEBUG_FLAG}
            -P "${MPCBE_ROOT}/cmake/build_ffmpeg.cmake"
    WORKING_DIRECTORY "${MPCBE_ROOT}/src/ExtLib/ffmpeg"
    COMMENT "Building FFmpeg with MinGW for ${MPCBE_FFMPEG_PLATFORM}"
    VERBATIM)
add_custom_target(ffmpeg_build DEPENDS "${MPCBE_FFMPEG_LIB}")
add_library(ffmpeg STATIC IMPORTED GLOBAL)
set_target_properties(ffmpeg PROPERTIES IMPORTED_LOCATION "${MPCBE_FFMPEG_LIB}")
add_dependencies(ffmpeg ffmpeg_build)
