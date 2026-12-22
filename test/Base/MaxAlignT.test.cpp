#include "Zancle/Base/MaxAlignT.hpp"

#include <cstddef>


#if defined(__MINGW32__) && defined(__i386__) // the `std::max_align_t` of 32-bit MinGW does not cover `__float128`
static_assert(alignof(za::MaxAlignT) >= alignof(std::max_align_t));
#else
static_assert(sizeof(za::MaxAlignT) == sizeof(std::max_align_t));
static_assert(alignof(za::MaxAlignT) == alignof(std::max_align_t));
#endif
