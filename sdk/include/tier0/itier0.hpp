#pragma once

// ============================================================================
// Source 2 Tier0 Foundation SDK Interface (tier0.dll)
// Target Binary: tier0.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace cs2::tier0 {

/// Pure virtual interface for Source 2 `IMemAlloc` (`g_pMemAlloc` in `tier0.dll`).
class IMemAlloc {
public:
    virtual ~IMemAlloc() = default;
    virtual void* Alloc(std::size_t size) = 0;
    virtual void* Realloc(void* mem, std::size_t size) = 0;
    virtual void Free(void* mem) = 0;
    virtual std::size_t GetSize(void* mem) const = 0;
};

/// Computes 32-bit MurmurHash2 used by `CUtlStringToken` across Source 2.
[[nodiscard]] std::uint32_t MurmurHash2(const void* key, std::size_t len, std::uint32_t seed = 0x31415926u) noexcept;

/// Computes 64-bit MurmurHash64A for `CUtlSymbolLarge` and resource IDs.
[[nodiscard]] std::uint64_t MurmurHash64A(const void* key, std::size_t len, std::uint64_t seed = 0xED123456789ABCDEull) noexcept;

} // namespace cs2::tier0
