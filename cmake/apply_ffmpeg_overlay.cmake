# Copy MPC-BE FFmpeg makefile, config, and decoder patches onto the submodule tree.

if(NOT MPCBE_ROOT)
    set(MPCBE_ROOT "${CMAKE_CURRENT_LIST_DIR}/..")
endif()

set(MPCBE_FFMPEG_OVERLAY "${MPCBE_ROOT}/src/ExtLib/ffmpeg-overlay")
set(MPCBE_FFMPEG_TREE "${MPCBE_ROOT}/src/ExtLib/ffmpeg")
if(EXISTS "${MPCBE_FFMPEG_OVERLAY}" AND EXISTS "${MPCBE_FFMPEG_TREE}")
    file(GLOB_RECURSE MPCBE_FFMPEG_OVERLAY_FILES LIST_DIRECTORIES false "${MPCBE_FFMPEG_OVERLAY}/*")
    foreach(overlay_file IN LISTS MPCBE_FFMPEG_OVERLAY_FILES)
        file(RELATIVE_PATH overlay_rel "${MPCBE_FFMPEG_OVERLAY}" "${overlay_file}")
        get_filename_component(overlay_dir "${MPCBE_FFMPEG_TREE}/${overlay_rel}" DIRECTORY)
        file(MAKE_DIRECTORY "${overlay_dir}")
        file(COPY_FILE "${overlay_file}" "${MPCBE_FFMPEG_TREE}/${overlay_rel}" ONLY_IF_DIFFERENT)
    endforeach()
endif()
