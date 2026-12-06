#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Help & Tutorial System (helpsystem.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::helpsystem {

struct HelpTopicDesc {
    std::uint32_t topic_id{0};
    std::uint32_t priority{0};
    float display_duration_sec{5.0f};
    bool dismissed{false};
};

class IHelpSystem {
public:
    virtual ~IHelpSystem() = default;
    virtual bool RegisterTopic(const HelpTopicDesc& desc) noexcept = 0;
    virtual bool TriggerTopic(std::uint32_t topic_id) noexcept = 0;
    virtual void DismissActiveTopic() noexcept = 0;
};

} // namespace cs2::helpsystem
