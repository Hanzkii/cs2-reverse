#pragma once

// ============================================================================
// Source 2 Animation System SDK Interface (animationsystem.dll)
// Target Binary: animationsystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::animationsystem {

inline constexpr const char* ANIMATIONSYSTEM_INTERFACE_VERSION = "AnimationSystem_001";

struct AnimVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct CHitBoxDesc {
    AnimVec3 min_bounds{};     // +0x0000
    AnimVec3 max_bounds{};     // +0x000C
    float shape_radius{0.0f};  // +0x0018
    std::int32_t group_id{0};  // +0x001C
};

class IAnimGraphInstance;

/// Pure virtual interface for Source 2 `AnimationSystem_001` (`animationsystem.dll`).
class IAnimationSystem {
public:
    virtual ~IAnimationSystem() = default;

    /// Initializes AnimGraph 2 runtime, IK solvers, and hitbox registries.
    virtual bool Init() = 0;

    /// Shuts down active AnimGraph instances and pose caches.
    virtual void Shutdown() = 0;

    /// Instantiates a compiled `.vanim_c` / `.vnm_c` AnimGraph2 instance.
    virtual IAnimGraphInstance* CreateAnimGraph(const char* graph_name) = 0;

    /// Evaluates analytical Two-Bone IK (Law of Cosines) bend angle in radians.
    virtual float SolveTwoBoneIKAngle(float len1, float len2, float target_dist) const = 0;

    /// Updates active AnimGraph state machines and pose blending.
    virtual void UpdateGraphs(float delta_seconds) = 0;
};

} // namespace cs2::animationsystem
