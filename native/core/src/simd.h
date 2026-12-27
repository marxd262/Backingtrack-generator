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

// Two doubles worked on at once, left and right: every x86-64 processor has them, elsewhere the compiler does what it can. The bits are those of two plain doubles.
#if defined(BTG_X64)
struct Pair {
    __m128d v;
    static Pair of(double left, double right) { return { _mm_set_pd(right, left) }; }
    static Pair of(const float* two) { return { _mm_cvtps_pd(_mm_castpd_ps(_mm_load_sd(reinterpret_cast<const double*>(two)))) }; }
    double left() const { return _mm_cvtsd_f64(v); }
    double right() const { return _mm_cvtsd_f64(_mm_unpackhi_pd(v, v)); }
    friend Pair operator+(Pair a, Pair b) { return { _mm_add_pd(a.v, b.v) }; }
    friend Pair operator-(Pair a, Pair b) { return { _mm_sub_pd(a.v, b.v) }; }
    friend Pair operator*(Pair a, Pair b) { return { _mm_mul_pd(a.v, b.v) }; }
};
#else
struct Pair {
    double l, r;
    static Pair of(double left, double right) { return { left, right }; }
    static Pair of(const float* two) { return { two[0], two[1] }; }
    double left() const { return l; }
    double right() const { return r; }
    friend Pair operator+(Pair a, Pair b) { return { a.l + b.l, a.r + b.r }; }
    friend Pair operator-(Pair a, Pair b) { return { a.l - b.l, a.r - b.r }; }
    friend Pair operator*(Pair a, Pair b) { return { a.l * b.l, a.r * b.r }; }
};
#endif

} // namespace btg::detail
