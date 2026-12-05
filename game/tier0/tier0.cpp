#include "tier0.hpp"

#include <cstdlib>
#include <cstring>

namespace cs2::tier0 {

std::uint32_t MurmurHash2(const void* key, std::size_t len, std::uint32_t seed) noexcept {
    constexpr std::uint32_t m = 0x5bd1e995u;
    std::uint32_t h = seed ^ static_cast<std::uint32_t>(len);
    const auto* data = static_cast<const std::uint8_t*>(key);

    while (len >= 4) {
        std::uint32_t k = 0;
        std::memcpy(&k, data, 4);
        k *= m;
        k ^= k >> 24;
        k *= m;
        h *= m;
        h ^= k;
        data += 4;
        len -= 4;
    }

    switch (len) {
        case 3: h ^= static_cast<std::uint32_t>(data[2]) << 16; [[fallthrough]];
        case 2: h ^= static_cast<std::uint32_t>(data[1]) << 8;  [[fallthrough]];
        case 1: h ^= static_cast<std::uint32_t>(data[0]);
                h *= m;
                break;
        default: break;
    }

    h ^= h >> 13;
    h *= m;
    h ^= h >> 15;
    return h;
}

std::uint64_t MurmurHash64A(const void* key, std::size_t len, std::uint64_t seed) noexcept {
    constexpr std::uint64_t m = 0xc6a4a7935bd1e995ull;
    std::uint64_t h = seed ^ (len * m);
    const auto* data = static_cast<const std::uint8_t*>(key);

    while (len >= 8) {
        std::uint64_t k = 0;
        std::memcpy(&k, data, 8);
        k *= m;
        k ^= k >> 47;
        k *= m;
        h ^= k;
        h *= m;
        data += 8;
        len -= 8;
    }

    switch (len) {
        case 7: h ^= static_cast<std::uint64_t>(data[6]) << 48; [[fallthrough]];
        case 6: h ^= static_cast<std::uint64_t>(data[5]) << 40; [[fallthrough]];
        case 5: h ^= static_cast<std::uint64_t>(data[4]) << 32; [[fallthrough]];
        case 4: h ^= static_cast<std::uint64_t>(data[3]) << 24; [[fallthrough]];
        case 3: h ^= static_cast<std::uint64_t>(data[2]) << 16; [[fallthrough]];
        case 2: h ^= static_cast<std::uint64_t>(data[1]) << 8;  [[fallthrough]];
        case 1: h ^= static_cast<std::uint64_t>(data[0]);
                h *= m;
                break;
        default: break;
    }

    h ^= h >> 47;
    h *= m;
    h ^= h >> 47;
    return h;
}

void* CTier0MemAlloc::Alloc(std::size_t size) {
    void* ptr = std::malloc(size == 0 ? 1 : size);
    if (ptr != nullptr) {
        alloc_sizes_[ptr] = size;
        total_allocated_ += size;
    }
    return ptr;
}

void* CTier0MemAlloc::Realloc(void* mem, std::size_t size) {
    if (mem == nullptr) {
        return Alloc(size);
    }
    const std::size_t old_size = GetSize(mem);
    void* next = std::realloc(mem, size == 0 ? 1 : size);
    if (next != nullptr) {
        alloc_sizes_.erase(mem);
        alloc_sizes_[next] = size;
        total_allocated_ = (total_allocated_ - old_size) + size;
    }
    return next;
}

void CTier0MemAlloc::Free(void* mem) {
    if (mem == nullptr) {
        return;
    }
    const auto it = alloc_sizes_.find(mem);
    if (it != alloc_sizes_.end()) {
        total_allocated_ -= it->second;
        alloc_sizes_.erase(it);
    }
    std::free(mem);
}

std::size_t CTier0MemAlloc::GetSize(void* mem) const {
    const auto it = alloc_sizes_.find(mem);
    return (it != alloc_sizes_.end()) ? it->second : 0;
}

} // namespace cs2::tier0
