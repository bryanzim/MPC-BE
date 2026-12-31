#define PACKAGE_VERSION "1.5.0"

#define FLAC__HAS_X86INTRIN 1
#define FLAC__ALIGN_MALLOC_DATA 1
#define FLAC__NO_DLL 1
#define FLAC__HAS_OGG 0
#define HAVE_LROUND 1

#ifdef _DEBUG
#define FLAC__OVERFLOW_DETECT 1
#endif

#if defined(_M_X64) || defined(_M_IX86)
#define CPU_IS_BIG_ENDIAN 0
#define WORDS_BIGENDIAN 0
#endif

#ifdef _WIN32
#define FLAC__SYS_WINDOWS 1
#endif
