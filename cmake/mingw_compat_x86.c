/* UCRT x86 implements these float math functions as header inlines.
 * GCC-built FFmpeg objects still call the out-of-line symbols. */

double atan(double x);
double floor(double x);

float atanf(float x)
{
    return (float)atan((double)x);
}

float floorf(float x)
{
    return (float)floor((double)x);
}

#if defined(__clang__)
double acos(double x);
double ceil(double x);
double log10(double x);

float acosf(float x)
{
    return (float)acos((double)x);
}

float ceilf(float x)
{
    return (float)ceil((double)x);
}

float log10f(float x)
{
    return (float)log10((double)x);
}
#endif
