# Generate headers and include shims that the pinned upstream trees do not ship.

if(NOT MPCBE_ROOT)
    set(MPCBE_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
endif()

set(MPCBE_FDK_API "${MPCBE_ROOT}/src/ExtLib/fdk-aac-api/fdk-aac")
file(MAKE_DIRECTORY "${MPCBE_FDK_API}")
foreach(header
        "${MPCBE_ROOT}/src/ExtLib/fdk-aac/cpp/libAACdec/include/aacdecoder_lib.h"
        "${MPCBE_ROOT}/src/ExtLib/fdk-aac/cpp/libSYS/include/machine_type.h"
        "${MPCBE_ROOT}/src/ExtLib/fdk-aac/cpp/libSYS/include/genericStds.h"
        "${MPCBE_ROOT}/src/ExtLib/fdk-aac/cpp/libSYS/include/FDK_audio.h"
        "${MPCBE_ROOT}/src/ExtLib/fdk-aac/cpp/libSYS/include/syslib_channelMapDescr.h")
    if(EXISTS "${header}")
        get_filename_component(header_name "${header}" NAME)
        file(COPY_FILE "${header}" "${MPCBE_FDK_API}/${header_name}" ONLY_IF_DIFFERENT)
    endif()
endforeach()

set(vvdec_header_in "${MPCBE_ROOT}/src/ExtLib/vvdec/vvdec/include/vvdec/vvdec.h.in")
set(vvdec_header_out "${MPCBE_ROOT}/src/ExtLib/vvdec/vvdec.h")
if(EXISTS "${vvdec_header_in}")
    file(READ "${vvdec_header_in}" vvdec_header)
    string(REPLACE "@VVDEC_USE_UNSTABLE_API@" "0" vvdec_header "${vvdec_header}")
    file(WRITE "${vvdec_header_out}" "${vvdec_header}")
endif()

file(WRITE "${MPCBE_ROOT}/src/ExtLib/vvdec/version.h"
"\#if !defined( VVDEC_VERSION )\n"
"\#define VVDEC_VERSION \"3.3.0\"\n"
"\#define VVDEC_VERSION_MAJOR 3\n"
"\#define VVDEC_VERSION_MINOR 3\n"
"\#define VVDEC_VERSION_PATCH 0\n"
"\#ifdef _WIN32\n"
"\#define VVDEC_VS_VERSION      3,3,0\n"
"\#define VVDEC_VS_VERSION_STR \"3.3.0\"\n"
"\#endif\n"
"\#endif\n")

file(WRITE "${MPCBE_ROOT}/src/ExtLib/uavs3d/version.h"
"\#ifndef __VERSION_H__\n"
"\#define __VERSION_H__\n"
"\#define VER_MAJOR  1\n"
"\#define VER_MINOR  2\n"
"\#define VER_BUILD  0\n"
"\#define VERSION_TYPE \"release\"\n"
"\#define VERSION_STR  \"1.2\"\n"
"\#define VERSION_SHA1 \"0e20d2c291853f196c68922a264bcd8471d75b68\"\n"
"\#endif\n")

file(COPY_FILE
    "${MPCBE_ROOT}/src/ExtLib/libpng/scripts/pnglibconf.h.prebuilt"
    "${MPCBE_ROOT}/src/ExtLib/config/pnglibconf.h"
    ONLY_IF_DIFFERENT)

include("${CMAKE_CURRENT_LIST_DIR}/apply_ffmpeg_overlay.cmake")
