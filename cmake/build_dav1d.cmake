# dav1d is linked by the MSVC/Clang player, so it is built with that toolchain.

if(NOT CODEC_SOURCE OR NOT CODEC_BUILD OR NOT CODEC_MESON OR NOT CODEC_NINJA OR NOT CODEC_CC)
    message(FATAL_ERROR "build_dav1d.cmake is missing required arguments.")
endif()

set(compiler_id "${CODEC_CC}|${CODEC_VCRT}|${CODEC_X64}")
set(native_file "")
if(CODEC_CC STREQUAL "clang-cl" AND NOT CODEC_X64)
    # The x64 clang-cl driver defaults to a 64-bit target. Win32 needs the 32-bit one.
    set(native_file "${CODEC_BUILD}-native.ini")
    file(WRITE "${native_file}"
        "[binaries]\n"
        "c = ['clang-cl', '/clang:--target=i686-pc-windows-msvc']\n"
        "cpp = ['clang-cl', '/clang:--target=i686-pc-windows-msvc']\n")
endif()

set(ENV{CC} "${CODEC_CC}")
set(ENV{CXX} "${CODEC_CC}")
get_filename_component(ninja_dir "${CODEC_NINJA}" DIRECTORY)
file(TO_NATIVE_PATH "${ninja_dir}" ninja_native)
file(TO_NATIVE_PATH "C:/NASM" nasm_native)
set(ENV{PATH} "${ninja_native};${nasm_native};$ENV{PATH}")

set(stamp "${CODEC_BUILD}/mpcbe-compiler.txt")
set(need_setup TRUE)
if(EXISTS "${CODEC_BUILD}/build.ninja" AND EXISTS "${stamp}")
    file(READ "${stamp}" built_cc)
    if(built_cc STREQUAL "${compiler_id}")
        set(need_setup FALSE)
    endif()
endif()

if(need_setup)
    file(REMOVE_RECURSE "${CODEC_BUILD}")
    set(setup_args setup "${CODEC_BUILD}" "${CODEC_SOURCE}"
            --default-library=static
            --buildtype=release
            -Db_vscrt=${CODEC_VCRT}
            -Denable_tools=false
            -Denable_tests=false)
    if(native_file)
        list(APPEND setup_args --native-file "${native_file}")
    endif()
    execute_process(
        COMMAND "${CODEC_MESON}" ${setup_args}
        RESULT_VARIABLE setup_rc)
    if(NOT setup_rc EQUAL 0)
        message(FATAL_ERROR "dav1d meson setup failed.")
    endif()
    file(WRITE "${stamp}" "${compiler_id}")
endif()

execute_process(
    COMMAND "${CODEC_NINJA}" -C "${CODEC_BUILD}"
    RESULT_VARIABLE build_rc)
if(NOT build_rc EQUAL 0)
    message(FATAL_ERROR "dav1d build failed.")
endif()

set(built_lib "")
foreach(candidate
        "${CODEC_BUILD}/src/dav1d.lib"
        "${CODEC_BUILD}/src/libdav1d.a"
        "${CODEC_BUILD}/src/libdav1d.lib")
    if(EXISTS "${candidate}")
        set(built_lib "${candidate}")
        break()
    endif()
endforeach()
if(NOT built_lib)
    message(FATAL_ERROR "dav1d library was not produced.")
endif()
file(COPY_FILE "${built_lib}" "${CODEC_BUILD}/dav1d.lib" ONLY_IF_DIFFERENT)
