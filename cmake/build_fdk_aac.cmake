# FDK-AAC is C++, so the MSVC/Clang player cannot link a MinGW archive.

if(NOT CODEC_SOURCE OR NOT CODEC_BUILD OR NOT CODEC_CMAKE OR NOT CODEC_GENERATOR OR NOT CODEC_ARCH)
    message(FATAL_ERROR "build_fdk_aac.cmake is missing required arguments.")
endif()

set(stamp "${CODEC_BUILD}/mpcbe-compiler.txt")
set(need_setup TRUE)
if(EXISTS "${CODEC_BUILD}/CMakeCache.txt" AND EXISTS "${stamp}")
    file(READ "${stamp}" built_cc)
    if(built_cc STREQUAL "${CODEC_GENERATOR}|${CODEC_ARCH}|${CODEC_TOOLSET}")
        set(need_setup FALSE)
    endif()
endif()

if(need_setup)
    file(REMOVE_RECURSE "${CODEC_BUILD}")
    set(configure_args
        -S "${CODEC_SOURCE}"
        -B "${CODEC_BUILD}"
        -G "${CODEC_GENERATOR}"
        -A "${CODEC_ARCH}"
        -DBUILD_SHARED_LIBS=OFF
        -DBUILD_PROGRAMS=OFF
        -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded)
    if(CODEC_TOOLSET)
        list(APPEND configure_args -T "${CODEC_TOOLSET}")
    endif()
    execute_process(
        COMMAND "${CODEC_CMAKE}" ${configure_args}
        RESULT_VARIABLE setup_rc)
    if(NOT setup_rc EQUAL 0)
        message(FATAL_ERROR "FDK-AAC configure failed.")
    endif()
    file(WRITE "${stamp}" "${CODEC_GENERATOR}|${CODEC_ARCH}|${CODEC_TOOLSET}")
endif()

execute_process(
    COMMAND "${CODEC_CMAKE}" --build "${CODEC_BUILD}" --config Release
    RESULT_VARIABLE build_rc)
if(NOT build_rc EQUAL 0)
    message(FATAL_ERROR "FDK-AAC build failed.")
endif()

set(built_lib "")
foreach(candidate
        "${CODEC_BUILD}/Release/fdk-aac.lib"
        "${CODEC_BUILD}/fdk-aac.lib"
        "${CODEC_BUILD}/libfdk-aac.a")
    if(EXISTS "${candidate}")
        set(built_lib "${candidate}")
        break()
    endif()
endforeach()
if(NOT built_lib)
    message(FATAL_ERROR "FDK-AAC library was not produced.")
endif()
file(COPY_FILE "${built_lib}" "${CODEC_BUILD}/fdk-aac.lib" ONLY_IF_DIFFERENT)
