function(mpc_write_revision)
    find_package(Git QUIET)
    set(rev_hash "0")
    set(rev_count "0")
    set(rev_branch "LOCAL")
    set(rev_date "0")
    if(GIT_FOUND)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
            WORKING_DIRECTORY "${MPCBE_ROOT}"
            OUTPUT_VARIABLE rev_hash
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" rev-list --count HEAD
            WORKING_DIRECTORY "${MPCBE_ROOT}"
            OUTPUT_VARIABLE rev_count
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" symbolic-ref --short HEAD
            WORKING_DIRECTORY "${MPCBE_ROOT}"
            OUTPUT_VARIABLE rev_branch
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" log -1 --date=format:%Y-%m-%d --pretty=format:%ad
            WORKING_DIRECTORY "${MPCBE_ROOT}"
            OUTPUT_VARIABLE rev_date
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
    endif()
    if(rev_hash STREQUAL "")
        set(rev_hash "0")
    endif()
    if(rev_count STREQUAL "")
        set(rev_count "0")
    endif()
    if(rev_branch STREQUAL "")
        set(rev_branch "LOCAL")
    endif()

    set(revision_h "${MPCBE_ROOT}/revision.h")
    set(revision_body
"#pragma once
#define REV_DATE \"${rev_date}\"
#define REV_BRANCH \"${rev_branch}\"
#define REV_HASH \"${rev_hash}\"
#define REV_NUM ${rev_count}
")
    set(write_revision TRUE)
    if(EXISTS "${revision_h}")
        file(READ "${revision_h}" existing)
        if(existing STREQUAL revision_body)
            set(write_revision FALSE)
        endif()
    endif()
    if(write_revision)
        file(WRITE "${revision_h}" "${revision_body}")
    endif()

    set(manifest_conf "${MPCBE_ROOT}/src/apps/mplayerc/res/mpc-be.exe.manifest.conf")
    set(manifest_out "${MPCBE_ROOT}/src/apps/mplayerc/res/mpc-be.exe.manifest")
    file(READ "${manifest_conf}" manifest_text)
    string(REPLACE "_REV_NUM_" "${rev_count}" manifest_text "${manifest_text}")
    file(WRITE "${manifest_out}" "${manifest_text}")
endfunction()

if(CMAKE_SCRIPT_MODE_FILE)
    mpc_write_revision()
endif()

