#pragma once

// ============================================================================
// Source 2 Animation System Implementation Header (animationsystem.dll)
// Provenance:
//   CreateInterface:           animationsystem.dll @ 0x1805e1090
//   BinaryProperties_GetValue: animationsystem.dll @ 0x18008bca0
//   ExtractModuleMetadata:     animationsystem.dll @ 0x18008c180
//   InstallSchemaBindings:     animationsystem.dll @ 0x1805e84e0
//   GetResourceManifests:      animationsystem.dll @ 0x1805e8900
//   Two-Bone IK Solver:        animationsystem.dll @ 0x1802f9750
// ============================================================================

#include "../../sdk/include/animationsystem/ianimationsystem.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::animationsystem {

struct AnimGraphRecord {
    std::string name;
    float time_seconds{0.0f};
};

class CAnimationSystem final : public IAnimationSystem {
public:
    CAnimationSystem() noexcept = default;
    ~CAnimationSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    IAnimGraphInstance* CreateAnimGraph(const char* graph_name) override;
    float SolveTwoBoneIKAngle(float len1, float len2, float target_dist) const override;
    void UpdateGraphs(float delta_seconds) override;

    [[nodiscard]] std::uint32_t GetGraphCount() const noexcept {
        return static_cast<std::uint32_t>(graphs_.size());
    }

private:
    bool initialized_{false};
    std::vector<std::unique_ptr<AnimGraphRecord>> graphs_;
};

} // namespace cs2::animationsystem
