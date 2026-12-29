/* Win32 UCRT exposes atanf as an inline. MSVC can emit that inline as a
 * global symbol, which collides with the FFmpeg compatibility stub. */

#include <math.h>

static float mpc_soxr_atanf(float value)
{
    return (float)atan((double)value);
}

#define atanf mpc_soxr_atanf
#include "../../soxr/src/fft4g32.c"
