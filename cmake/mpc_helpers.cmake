function(mpc_unicode target)
    target_compile_definitions(${target} PRIVATE UNICODE _UNICODE)
endfunction()

function(mpc_use_mfc target)
    mpc_unicode(${target})
    # CMAKE_MFC_FLAG is applied globally; keep the target Unicode.
endfunction()

function(mpc_first_party_warnings target)
    target_compile_options(${target} PRIVATE
        /W3
        /wd4244 /wd4302 /wd4838
        $<$<AND:$<COMPILE_LANGUAGE:CXX>,$<NOT:$<CXX_COMPILER_ID:Clang>>>:/Zc:throwingNew>
        $<$<COMPILE_LANGUAGE:CXX>:/Zc:rvalueCast>
        $<$<AND:$<CONFIG:Release>,$<COMPILE_LANGUAGE:CXX>>:/Zc:inline>
        /Zo)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE
            /clang:-Wno-microsoft-exception-spec
            /clang:-Wno-microsoft-extra-qualification
            /clang:-Wno-microsoft-goto
            /clang:-Wno-unknown-pragmas
            /clang:-Wno-deprecated-declarations
            /clang:-Wno-unused-command-line-argument)
    endif()
endfunction()

function(mpc_third_party_warnings target)
    target_compile_options(${target} PRIVATE /W0)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_options(${target} PRIVATE /clang:-w)
    endif()
endfunction()

function(mpc_use_pch target header)
    target_precompile_headers(${target} PRIVATE "${header}")
endfunction()

function(mpc_skip_pch source)
    set_source_files_properties("${source}" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
endfunction()

function(mpc_set_output_dirs target)
    set_target_properties(${target} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${MPCBE_OUTPUT_DIR}"
        LIBRARY_OUTPUT_DIRECTORY "${MPCBE_OUTPUT_DIR}"
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
endfunction()

function(mpc_configure_shared target)
    target_link_libraries(${target} PRIVATE mpc_platform strmiids winmm version)
    target_link_options(${target} PRIVATE
        /SUBSYSTEM:WINDOWS
        /DEBUG
        $<$<NOT:$<CONFIG:Debug>>:/OPT:REF>
        $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>
        $<$<NOT:$<CONFIG:Debug>>:/INCREMENTAL:NO>
        /IGNORE:4217)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_link_options(${target} PRIVATE /SAFESEH:NO)
    endif()
    mpc_set_output_dirs(${target})
    # Shared filters emit an import library with the same name as the static
    # library the player links. Keep those import libraries out of lib/.
    set_target_properties(${target} PROPERTIES
        ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib/ax")
endfunction()

function(mpc_configure_player target)
    target_link_directories(${target} PRIVATE "${MPCBE_CODEC_LIBDIR}")
    target_link_libraries(${target} PRIVATE mpc_platform strmiids winmm version lgLcd)
    target_link_options(${target} PRIVATE
        /SUBSYSTEM:WINDOWS
        /DEBUG
        /DELAYLOAD:api-ms-win-core-winrt-l1-1-0.dll
        /DELAYLOAD:api-ms-win-core-winrt-string-l1-1-0.dll
        /DELAYLOAD:api-ms-win-shcore-stream-winrt-l1-1-0.dll
        /IGNORE:4049 /IGNORE:4099 /IGNORE:4217
        /MANIFEST:NO
        $<$<NOT:$<CONFIG:Debug>>:/OPT:REF>
        $<$<NOT:$<CONFIG:Debug>>:/OPT:ICF>
        $<$<NOT:$<CONFIG:Debug>>:/INCREMENTAL:NO>
        $<$<NOT:$<CONFIG:Debug>>:/RELEASE>)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        target_link_options(${target} PRIVATE /SAFESEH:NO /LARGEADDRESSAWARE)
        set_target_properties(${target} PROPERTIES OUTPUT_NAME "mpc-be")
    else()
        set_target_properties(${target} PROPERTIES OUTPUT_NAME "mpc-be64")
    endif()
    mpc_set_output_dirs(${target})
    add_dependencies(${target} shaders revision)
endfunction()
