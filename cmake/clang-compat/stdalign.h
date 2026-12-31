#pragma once

#include_next <stdalign.h>

// UCRT stdalign.h redefines alignas/alignof to the C11 spellings. Clang then
// treats those macros as type attributes in C++.
#ifdef __cplusplus
#ifdef alignas
#undef alignas
#endif
#ifdef alignof
#undef alignof
#endif
#endif
