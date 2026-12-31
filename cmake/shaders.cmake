find_program(MPCBE_FXC fxc
    HINTS
        "$ENV{WindowsSdkVerBinPath}x64"
        "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64"
        "C:/Program Files (x86)/Windows Kits/10/bin/10.0.28000.0/x64")
if(NOT MPCBE_FXC)
    file(GLOB MPCBE_FXC_CANDIDATES "C:/Program Files (x86)/Windows Kits/10/bin/*/x64/fxc.exe")
    list(SORT MPCBE_FXC_CANDIDATES)
    list(REVERSE MPCBE_FXC_CANDIDATES)
    if(MPCBE_FXC_CANDIDATES)
        list(GET MPCBE_FXC_CANDIDATES 0 MPCBE_FXC)
    endif()
endif()
if(NOT MPCBE_FXC)
    message(FATAL_ERROR "fxc.exe was not found. Install the Windows SDK.")
endif()

set(MPCBE_SHADER_DIR "${MPCBE_ROOT}/_bin/shaders")
file(MAKE_DIRECTORY "${MPCBE_SHADER_DIR}")

function(mpc_add_shader output source)
    set( extra_defs ${ARGN} )
    add_custom_command(
        OUTPUT "${MPCBE_SHADER_DIR}/${output}"
        COMMAND "${MPCBE_FXC}" /nologo /T ps_3_0 /Fo "${MPCBE_SHADER_DIR}/${output}" "${MPCBE_ROOT}/src/Shaders/${source}" ${extra_defs}
        DEPENDS "${MPCBE_ROOT}/src/Shaders/${source}"
        COMMENT "fxc ${output}"
        VERBATIM)
    list(APPEND MPCBE_SHADER_OUTPUTS "${MPCBE_SHADER_DIR}/${output}")
    set(MPCBE_SHADER_OUTPUTS "${MPCBE_SHADER_OUTPUTS}" PARENT_SCOPE)
endfunction()

set(MPCBE_SHADER_OUTPUTS)
mpc_add_shader(resizer_bspline4_x.cso Resizers/resizer_bspline4_x.hlsl)
mpc_add_shader(resizer_bspline4_y.cso Resizers/resizer_bspline4_y.hlsl)
mpc_add_shader(resizer_mitchell4_x.cso Resizers/resizer_mitchell4_x.hlsl)
mpc_add_shader(resizer_mitchell4_y.cso Resizers/resizer_mitchell4_y.hlsl)
mpc_add_shader(resizer_catmull4_x.cso Resizers/resizer_catmull4_x.hlsl)
mpc_add_shader(resizer_catmull4_y.cso Resizers/resizer_catmull4_y.hlsl)
mpc_add_shader(resizer_bicubic06_x.cso Resizers/resizer_bicubic06_x.hlsl)
mpc_add_shader(resizer_bicubic06_y.cso Resizers/resizer_bicubic06_y.hlsl)
mpc_add_shader(resizer_bicubic08_x.cso Resizers/resizer_bicubic08_x.hlsl)
mpc_add_shader(resizer_bicubic08_y.cso Resizers/resizer_bicubic08_y.hlsl)
mpc_add_shader(resizer_bicubic10_x.cso Resizers/resizer_bicubic10_x.hlsl)
mpc_add_shader(resizer_bicubic10_y.cso Resizers/resizer_bicubic10_y.hlsl)
mpc_add_shader(resizer_lanczos2_x.cso Resizers/resizer_lanczos2_x.hlsl)
mpc_add_shader(resizer_lanczos2_y.cso Resizers/resizer_lanczos2_y.hlsl)
mpc_add_shader(resizer_lanczos3_x.cso Resizers/resizer_lanczos3_x.hlsl)
mpc_add_shader(resizer_lanczos3_y.cso Resizers/resizer_lanczos3_y.hlsl)
mpc_add_shader(downscaler_simple_x.cso Resizers/downscaler_simple.hlsl /DAXIS=0)
mpc_add_shader(downscaler_simple_y.cso Resizers/downscaler_simple.hlsl /DAXIS=1)
mpc_add_shader(downscaler_box_x.cso Resizers/downscaler_box.hlsl /DAXIS=0)
mpc_add_shader(downscaler_box_y.cso Resizers/downscaler_box.hlsl /DAXIS=1)
mpc_add_shader(downscaler_bilinear_x.cso Resizers/downscaler.hlsl /DFILTER=1 /DAXIS=0)
mpc_add_shader(downscaler_bilinear_y.cso Resizers/downscaler.hlsl /DFILTER=1 /DAXIS=1)
mpc_add_shader(downscaler_hamming_x.cso Resizers/downscaler.hlsl /DFILTER=2 /DAXIS=0)
mpc_add_shader(downscaler_hamming_y.cso Resizers/downscaler.hlsl /DFILTER=2 /DAXIS=1)
mpc_add_shader(downscaler_bicubic_x.cso Resizers/downscaler.hlsl /DFILTER=3 /DAXIS=0)
mpc_add_shader(downscaler_bicubic_y.cso Resizers/downscaler.hlsl /DFILTER=3 /DAXIS=1)
mpc_add_shader(downscaler_lanczos_x.cso Resizers/downscaler.hlsl /DFILTER=4 /DAXIS=0)
mpc_add_shader(downscaler_lanczos_y.cso Resizers/downscaler.hlsl /DFILTER=4 /DAXIS=1)
mpc_add_shader(ycgco_correction.cso Transformation/ycgco_correction.hlsl)
mpc_add_shader(convert_pq_to_sdr.cso Transformation/convert_pq_to_sdr.hlsl)
mpc_add_shader(convert_bt2020_to_bt709.cso Transformation/convert_bt2020_to_bt709.hlsl)
mpc_add_shader(chroma_422_correction.cso Transformation/chroma_422_correction.hlsl)
mpc_add_shader(halfoverunder_to_interlace.cso Transformation/halfoverunder_to_interlace.hlsl)

add_custom_target(shaders DEPENDS ${MPCBE_SHADER_OUTPUTS})
