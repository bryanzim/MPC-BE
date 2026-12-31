# Configures and builds the four Release variants:
#   MSVC x86, MSVC x64, ClangCL x86, ClangCL x64

find_program(MPCBE_VSWHERE vswhere
    PATHS
        "$ENV{ProgramFiles\(x86\)}/Microsoft Visual Studio/Installer"
        "$ENV{ProgramFiles}/Microsoft Visual Studio/Installer")
if(NOT MPCBE_VSWHERE)
    message(FATAL_ERROR "vswhere.exe was not found. Install Visual Studio with the MSVC x86/x64 toolset.")
endif()

execute_process(
    COMMAND "${MPCBE_VSWHERE}" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64
            -property installationVersion
    OUTPUT_VARIABLE MPCBE_VS_VERSION
    OUTPUT_STRIP_TRAILING_WHITESPACE
    RESULT_VARIABLE MPCBE_VS_RESULT)
if(NOT MPCBE_VS_RESULT EQUAL 0 OR MPCBE_VS_VERSION STREQUAL "")
    message(FATAL_ERROR "Visual Studio with the MSVC x86 and x64 toolsets was not found.")
endif()
string(REGEX MATCH "^[0-9]+" MPCBE_VS_MAJOR "${MPCBE_VS_VERSION}")

execute_process(COMMAND "${CMAKE_COMMAND}" --help OUTPUT_VARIABLE MPCBE_CMAKE_HELP)
string(REGEX MATCH "Visual Studio ${MPCBE_VS_MAJOR} [0-9]+" MPCBE_VS_GENERATOR "${MPCBE_CMAKE_HELP}")
if(NOT MPCBE_VS_GENERATOR)
    message(FATAL_ERROR
        "CMake has no Visual Studio ${MPCBE_VS_MAJOR} generator. "
        "Install a CMake build that knows this Visual Studio version.")
endif()

execute_process(
    COMMAND "${MPCBE_VSWHERE}" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang
            -property installationPath
    OUTPUT_VARIABLE MPCBE_CLANG_VS
    OUTPUT_STRIP_TRAILING_WHITESPACE)
if(MPCBE_CLANG_VS STREQUAL "")
    message(FATAL_ERROR
        "The Visual Studio C++ Clang tools are not installed. "
        "Install the \"C++ Clang tools for Windows\" component (toolset ClangCL).")
endif()

include(ExternalProject)

function(mpc_add_variant target_name platform toolset)
    set(generator_args
        SOURCE_DIR "${CMAKE_SOURCE_DIR}"
        BINARY_DIR "${CMAKE_BINARY_DIR}/${target_name}"
        CMAKE_GENERATOR "${MPCBE_VS_GENERATOR}"
        CMAKE_GENERATOR_PLATFORM "${platform}")
    if(NOT toolset STREQUAL "")
        list(APPEND generator_args CMAKE_GENERATOR_TOOLSET "${toolset}")
    endif()

    ExternalProject_Add(${target_name}
        ${generator_args}
        CMAKE_ARGS
            -DMPCBE_BUILD_ALL=OFF
            -DMPCBE_BUILD_AX_FILTERS=${MPCBE_BUILD_AX_FILTERS}
        INSTALL_COMMAND ""
        BUILD_ALWAYS TRUE
        USES_TERMINAL_CONFIGURE TRUE
        USES_TERMINAL_BUILD TRUE)
endfunction()

mpc_add_variant(mpc-msvc-x86  Win32 "")
mpc_add_variant(mpc-msvc-x64  x64   "")
mpc_add_variant(mpc-clang-x86 Win32 ClangCL)
mpc_add_variant(mpc-clang-x64 x64   ClangCL)

add_custom_target(mpc-all
    DEPENDS mpc-msvc-x86 mpc-msvc-x64 mpc-clang-x86 mpc-clang-x64)
