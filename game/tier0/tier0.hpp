#pragma once

// ============================================================================
// Source 2 Tier0 Foundation Implementation Header (tier0.dll)
// Provenance:
//   V_tier0_memcmp:     tier0.dll @ 0x180007270
//   V_tier0_memcpy:     tier0.dll @ 0x180007280
//   V_tier0_memset:     tier0.dll @ 0x180007290
//   V_CopyMemory3D:     tier0.dll @ 0x1800072a0
//   CThread::GetThreadID: tier0.dll @ 0x180007110
// ============================================================================

#include "../../sdk/include/tier0/itier0.hpp"
#include <unordered_map>

namespace cs2::tier0 {

class CTier0MemAlloc final : public IMemAlloc {
public:
    CTier0MemAlloc() noexcept = default;
    ~CTier0MemAlloc() override = default;

    void* Alloc(std::size_t size) override;
    void* Realloc(void* mem, std::size_t size) override;
    void Free(void* mem) override;
    std::size_t GetSize(void* mem) const override;

    [[nodiscard]] std::size_t GetTotalAllocatedBytes() const noexcept { return total_allocated_; }

private:
    std::size_t total_allocated_{0};
    std::unordered_map<void*, std::size_t> alloc_sizes_;
};

} // namespace cs2::tier0
