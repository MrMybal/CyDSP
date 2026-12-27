#pragma once
#include "detail/KernelLinkage.h"
#include <cstddef>
#if defined(__ARM_FEATURE_SVE) && defined(CYDSP_DENSE_SVE)
#include <arm_sve.h>
#elif defined(CYDSP_DENSE_NEON)
#if defined(_MSC_VER) && !defined(__clang__) && defined(_M_ARM64)
#include <arm64_neon.h>
#else
#include <arm_neon.h>
#endif
#elif defined(CYDSP_DENSE_X86)
#include <immintrin.h>
#endif
// Float kernels of the dense networks, the same operations at every width: the results do not
// depend on the processor. Values are finite.
#if defined(_MSC_VER) && !defined(__clang__)
#define CYDSP_DENSE_INLINE __forceinline
#else
#define CYDSP_DENSE_INLINE inline __attribute__((always_inline))
#endif
namespace cydsp::detail {
namespace {
struct Float1 {
    using Reg = float;
    static constexpr std::size_t lanes() noexcept {
        return 1;
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return x;
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return *p;
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        *p = x;
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return a + b;
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return a * b;
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
        return a / b;
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return a < b ? a : b;
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return a > b ? a : b;
    }
    // The first n lanes, 0 < n < lanes().
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t) noexcept {
        return *p;
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t, Reg x) noexcept {
        *p = x;
    }
};
#if defined(__ARM_FEATURE_SVE) && defined(CYDSP_DENSE_SVE)
struct FloatVector {
    using Reg = svfloat32_t;
    static std::size_t lanes() noexcept {
        return svcntw();
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return svdup_n_f32(x);
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return svld1_f32(svptrue_b32(), p);
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        svst1_f32(svptrue_b32(), p, x);
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return svadd_f32_x(svptrue_b32(), a, b);
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return svmul_f32_x(svptrue_b32(), a, b);
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
        return svdiv_f32_x(svptrue_b32(), a, b);
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return svmin_f32_x(svptrue_b32(), a, b);
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return svmax_f32_x(svptrue_b32(), a, b);
    }
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t n) noexcept {
        return svld1_f32(svwhilelt_b32(std::size_t{0}, n), p);
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t n, Reg x) noexcept {
        svst1_f32(svwhilelt_b32(std::size_t{0}, n), p, x);
    }
};
#elif defined(CYDSP_DENSE_NEON)
struct FloatVector {
    using Reg = float32x4_t;
    static constexpr std::size_t lanes() noexcept {
        return 4;
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return vdupq_n_f32(x);
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return vld1q_f32(p);
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        vst1q_f32(p, x);
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return vaddq_f32(a, b);
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return vmulq_f32(a, b);
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
#if defined(__aarch64__) || defined(_M_ARM64)
        return vdivq_f32(a, b);
#else
        float x[4], y[4];
        vst1q_f32(x, a);
        vst1q_f32(y, b);
        for (int i = 0; i < 4; ++i)
            x[i] /= y[i];
        return vld1q_f32(x);
#endif
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return vminq_f32(a, b);
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return vmaxq_f32(a, b);
    }
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t n) noexcept {
        float part[4]{};
        for (std::size_t i = 0; i < n; ++i)
            part[i] = p[i];
        return vld1q_f32(part);
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t n, Reg x) noexcept {
        float part[4];
        vst1q_f32(part, x);
        for (std::size_t i = 0; i < n; ++i)
            p[i] = part[i];
    }
};
#elif defined(CYDSP_DENSE_X86) && CYDSP_DENSE_X86 == 512
struct FloatVector {
    using Reg = __m512;
    static constexpr std::size_t lanes() noexcept {
        return 16;
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return _mm512_set1_ps(x);
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return _mm512_loadu_ps(p);
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        _mm512_storeu_ps(p, x);
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return _mm512_add_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return _mm512_mul_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
        return _mm512_div_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return _mm512_min_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return _mm512_max_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t n) noexcept {
        return _mm512_maskz_loadu_ps(static_cast<__mmask16>((1u << n) - 1), p);
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t n, Reg x) noexcept {
        _mm512_mask_storeu_ps(p, static_cast<__mmask16>((1u << n) - 1), x);
    }
};
#elif defined(CYDSP_DENSE_X86) && CYDSP_DENSE_X86 == 256
struct FloatVector {
    using Reg = __m256;
    static constexpr std::size_t lanes() noexcept {
        return 8;
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return _mm256_set1_ps(x);
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return _mm256_loadu_ps(p);
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        _mm256_storeu_ps(p, x);
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return _mm256_add_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return _mm256_mul_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
        return _mm256_div_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return _mm256_min_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return _mm256_max_ps(a, b);
    }
    static CYDSP_DENSE_INLINE __m256i firstLanes(std::size_t n) noexcept {
        alignas(4) static constexpr int lanes[16]{-1, -1, -1, -1, -1, -1, -1, -1};
        return _mm256_loadu_si256(reinterpret_cast<const __m256i*>(lanes + 8 - n));
    }
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t n) noexcept {
        return _mm256_maskload_ps(p, firstLanes(n));
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t n, Reg x) noexcept {
        _mm256_maskstore_ps(p, firstLanes(n), x);
    }
};
#elif defined(CYDSP_DENSE_X86)
struct FloatVector {
    using Reg = __m128;
    static constexpr std::size_t lanes() noexcept {
        return 4;
    }
    static CYDSP_DENSE_INLINE Reg set(float x) noexcept {
        return _mm_set1_ps(x);
    }
    static CYDSP_DENSE_INLINE Reg load(const float* p) noexcept {
        return _mm_loadu_ps(p);
    }
    static CYDSP_DENSE_INLINE void store(float* p, Reg x) noexcept {
        _mm_storeu_ps(p, x);
    }
    static CYDSP_DENSE_INLINE Reg add(Reg a, Reg b) noexcept {
        return _mm_add_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg mul(Reg a, Reg b) noexcept {
        return _mm_mul_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg div(Reg a, Reg b) noexcept {
        return _mm_div_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg min(Reg a, Reg b) noexcept {
        return _mm_min_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg max(Reg a, Reg b) noexcept {
        return _mm_max_ps(a, b);
    }
    static CYDSP_DENSE_INLINE Reg loadPart(const float* p, std::size_t n) noexcept {
        float part[4]{};
        for (std::size_t i = 0; i < n; ++i)
            part[i] = p[i];
        return _mm_loadu_ps(part);
    }
    static CYDSP_DENSE_INLINE void storePart(float* p, std::size_t n, Reg x) noexcept {
        float part[4];
        _mm_storeu_ps(part, x);
        for (std::size_t i = 0; i < n; ++i)
            p[i] = part[i];
    }
};
#else
using FloatVector = Float1;
#endif
// out[i] += gains[r * gainStride] * rows[r * stride + i], row after row. The sums stay in registers
// from one row to the next. `out` overlaps nothing.
CYDSP_KERNEL_LINKAGE inline void addRowsF32(const float* rows, std::size_t stride,
                                            const float* gains, std::size_t gainStride,
                                            std::size_t rowCount, float* out,
                                            std::size_t count) noexcept {
    using V = FloatVector;
    const std::size_t width = V::lanes();
    std::size_t i = 0;
    for (; count - i >= 6 * width; i += 6 * width) {
        auto s0 = V::load(out + i), s1 = V::load(out + i + width),
             s2 = V::load(out + i + 2 * width), s3 = V::load(out + i + 3 * width),
             s4 = V::load(out + i + 4 * width), s5 = V::load(out + i + 5 * width);
        const float *row = rows + i, *gain = gains;
        for (std::size_t r = 0; r < rowCount; ++r, row += stride, gain += gainStride) {
            const auto g = V::set(*gain);
            s0 = V::add(s0, V::mul(g, V::load(row)));
            s1 = V::add(s1, V::mul(g, V::load(row + width)));
            s2 = V::add(s2, V::mul(g, V::load(row + 2 * width)));
            s3 = V::add(s3, V::mul(g, V::load(row + 3 * width)));
            s4 = V::add(s4, V::mul(g, V::load(row + 4 * width)));
            s5 = V::add(s5, V::mul(g, V::load(row + 5 * width)));
        }
        V::store(out + i, s0);
        V::store(out + i + width, s1);
        V::store(out + i + 2 * width, s2);
        V::store(out + i + 3 * width, s3);
        V::store(out + i + 4 * width, s4);
        V::store(out + i + 5 * width, s5);
    }
    for (; count - i >= 2 * width; i += 2 * width) {
        auto s0 = V::load(out + i), s1 = V::load(out + i + width);
        const float *row = rows + i, *gain = gains;
        for (std::size_t r = 0; r < rowCount; ++r, row += stride, gain += gainStride) {
            const auto g = V::set(*gain);
            s0 = V::add(s0, V::mul(g, V::load(row)));
            s1 = V::add(s1, V::mul(g, V::load(row + width)));
        }
        V::store(out + i, s0);
        V::store(out + i + width, s1);
    }
    for (; count - i >= width; i += width) {
        auto s0 = V::load(out + i);
        const float *row = rows + i, *gain = gains;
        for (std::size_t r = 0; r < rowCount; ++r, row += stride, gain += gainStride)
            s0 = V::add(s0, V::mul(V::set(*gain), V::load(row)));
        V::store(out + i, s0);
    }
    if (const auto left = count - i; left) {
        auto s0 = V::loadPart(out + i, left);
        const float *row = rows + i, *gain = gains;
        for (std::size_t r = 0; r < rowCount; ++r, row += stride, gain += gainStride)
            s0 = V::add(s0, V::mul(V::set(*gain), V::loadPart(row, left)));
        V::storePart(out + i, left, s0);
    }
}
template <class F>
CYDSP_DENSE_INLINE void eachVector(float* values, std::size_t count, F function) noexcept {
    using V = FloatVector;
    const std::size_t width = V::lanes();
    std::size_t i = 0;
    for (; count - i >= width; i += width)
        V::store(values + i, function(V::load(values + i)));
    if (const auto left = count - i; left)
        V::storePart(values + i, left, function(V::loadPart(values + i, left)));
}
// tanh within 4e-7: a quotient of polynomials fitted for this library, constant past 9.
CYDSP_KERNEL_LINKAGE inline void tanhF32(float* values, std::size_t count) noexcept {
    using V = FloatVector;
    eachVector(values, count, [](V::Reg x) noexcept {
        const auto limited = V::min(V::set(9), V::max(V::set(-9), x)), u = V::mul(limited, limited);
        // A register of SVE cannot be captured by copy: `u` is an argument.
        const auto then = [](V::Reg sum, V::Reg by, float next) noexcept {
            return V::add(V::mul(sum, by), V::set(next));
        };
        auto over = V::set(1.3354771713e-08f), under = V::set(7.7766089873e-07f);
        over = then(over, u, 2.0609181529e-05f);
        over = then(over, u, 3.4955951779e-03f);
        over = then(over, u, 1.3381032009e-01f);
        over = then(over, u, 9.9999997961e-01f);
        under = then(under, u, 3.2856455880e-04f);
        under = then(under, u, 2.5877010285e-02f);
        under = then(under, u, 4.6714347649e-01f);
        under = then(under, u, 1.f);
        return V::min(V::set(1), V::max(V::set(-1), V::div(V::mul(limited, over), under)));
    });
}
// values = clamp(offset + scale * values, low, high).
CYDSP_KERNEL_LINKAGE inline void rampF32(float* values, std::size_t count, float offset,
                                         float scale, float low, float high) noexcept {
    using V = FloatVector;
    const auto o = V::set(offset), s = V::set(scale), l = V::set(low), h = V::set(high);
    eachVector(values, count,
               [&](V::Reg x) noexcept { return V::min(h, V::max(l, V::add(o, V::mul(s, x)))); });
}
} // namespace
} // namespace cydsp::detail
