#pragma once
#include <cstddef>
#include <cstring>
// A file compiled with a wider ISA than the archive baseline defines CYDSP_ISA_UNIT
// before its first include. Shared helpers then get internal linkage there: the linker
// keeps a single copy of an external inline or template function, and could otherwise
// give the AVX copy to baseline callers. For the same reason those files use the block
// helpers below instead of std::copy_n and std::fill, which are emitted out of line.
#ifdef CYDSP_ISA_UNIT
#define CYDSP_KERNEL_LINKAGE static
#else
#define CYDSP_KERNEL_LINKAGE
#endif
namespace cydsp::detail {
namespace {
// Disjoint blocks. Returns the end of the target.
template <class T> inline T* copyBlock(const T* source, std::size_t count, T* target) noexcept {
    std::memcpy(target, source, count * sizeof(T));
    return target + count;
}
template <class T> inline void fillBlock(T* first, T* last, T value) noexcept {
    for (; first != last; ++first)
        *first = value;
}
} // namespace
} // namespace cydsp::detail
