#pragma once

// The processor's wide instructions (AVX2 and FMA: x86 processors since about 2013), asked once per run. A function marked BTG_AVX2 may use them and is only
// called while `avx2` is true; every such function has a portable twin beside it that does the same in plain C++ (older processors, ARM).

#if defined(_M_X64) || defined(__x86_64__)
#define BTG_X64 1
#include <immintrin.h>
#if defined(_MSC_VER)
#include <intrin.h>
#define BTG_AVX2
#else
#define BTG_AVX2 __attribute__((target("avx2,fma")))
#endif
#endif

namespace btg::detail {

inline bool hasAvx2() {
#if defined(BTG_X64) && defined(_MSC_VER)
    int r[4];
    __cpuid(r, 0);
    if (r[0] < 7) return false;
    __cpuidex(r, 1, 0);
    const int need = 1 << 12 | 1 << 27 | 1 << 28; // FMA, OSXSAVE, AVX
    if ((r[2] & need) != need || (_xgetbv(0) & 6) != 6) return false; // the system saves the wide registers
    __cpuidex(r, 7, 0);
    return (r[1] >> 5 & 1) != 0;
#elif defined(BTG_X64)
    return __builtin_cpu_supports("avx2") && __builtin_cpu_supports("fma");
#else
    return false;
#endif
}

inline bool avx2 = hasAvx2(); // the tests turn it off to hold both twins against each other

} // namespace btg::detail
