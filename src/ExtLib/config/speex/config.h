#define inline __inline

#if _M_IX86_FP >= 1 || defined(_M_X64)
#define _USE_SSE
#endif

#if _M_IX86_FP >= 2 || defined(_M_X64)
#define _USE_SSE2
#endif

#ifndef _USE_SSE
#define USE_ALLOCA
#endif

#ifndef FIXED_POINT
#define FLOATING_POINT
#define USE_SMALLFT
#else
#define USE_KISS_FFT
#endif

#define EXPORT
