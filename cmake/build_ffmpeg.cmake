# Invoked by the FFmpeg custom command. PATH must use native separators.

if(NOT FFMPEG_SOURCE OR NOT FFMPEG_MAKE OR NOT FFMPEG_BINDIR OR NOT FFMPEG_MSYS OR NOT FFMPEG_MINGW OR NOT FFMPEG_SHIM)
    message(FATAL_ERROR "build_ffmpeg.cmake is missing required arguments.")
endif()

include("${CMAKE_CURRENT_LIST_DIR}/apply_ffmpeg_overlay.cmake")

file(TO_NATIVE_PATH "${FFMPEG_SHIM}" shim_native)
file(TO_NATIVE_PATH "${FFMPEG_MINGW}/bin" mingw_native)
file(TO_NATIVE_PATH "${FFMPEG_MSYS}/usr/bin" msys_native)
set(ENV{PATH} "${shim_native};${mingw_native};${msys_native};C:\\NASM;$ENV{PATH}")

set(make_args -f ffmpeg.mak -j "BIN_DIR=${FFMPEG_BINDIR}")
if(FFMPEG_X64)
    list(APPEND make_args 64BIT=yes)
endif()
if(FFMPEG_DEBUG)
    list(APPEND make_args DEBUG=yes)
endif()

set(log_file "${FFMPEG_BINDIR}/ffmpeg-build.log")
execute_process(
    COMMAND "${FFMPEG_MAKE}" ${make_args}
    WORKING_DIRECTORY "${FFMPEG_SOURCE}"
    RESULT_VARIABLE rc
    OUTPUT_FILE "${log_file}"
    ERROR_FILE "${log_file}")

# MSVC treats any build line containing "error" as a failure, including FFmpeg comments.
if(EXISTS "${log_file}")
    file(STRINGS "${log_file}" log_lines)
    foreach(line IN LISTS log_lines)
        if(line MATCHES "error:|Error |fatal error|\\*\\*\\*")
            message("${line}")
        endif()
    endforeach()
endif()

if(NOT rc EQUAL 0)
    message(FATAL_ERROR "FFmpeg build failed with exit code ${rc}. See ${log_file}.")
endif()
