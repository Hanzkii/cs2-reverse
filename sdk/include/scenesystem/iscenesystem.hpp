#pragma once

// ============================================================================
// Source 2 Scene System SDK Interface (scenesystem.dll)
// Target Binary: scenesystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::scenesystem {

inline constexpr const char* SCENESYSTEM_INTERFACE_VERSION = "SceneSystem_002";

struct SceneBounds {
    float mins[3]{0.0f, 0.0f, 0.0f};
    float maxs[3]{0.0f, 0.0f, 0.0f};
};

struct SceneViewDesc {
    float origin[3]{0.0f, 0.0f, 0.0f};
    float fov_degrees{90.0f};
    std::uint32_t viewport_width{1920};
    std::uint32_t viewport_height{1080};
    bool enable_shadows{true};
};

class ISceneWorld;

/// Pure virtual interface for Source 2 `SceneSystem_002` (`scenesystem.dll`).
class ISceneSystem {
public:
    virtual ~ISceneSystem() = default;

    /// Initializes scene graph orchestration, light binners, and shadow atlas allocators.
    virtual bool Init() = 0;

    /// Shuts down scene worlds and render pass orchestrators.
    virtual void Shutdown() = 0;

    /// Creates a new scene world instance.
    virtual ISceneWorld* CreateSceneWorld(const char* name) = 0;

    /// Destroys a scene world instance.
    virtual void DestroySceneWorld(ISceneWorld* world) = 0;

    /// Executes render pass scheduling, GPU culling, and shadow atlas packing for a view.
    virtual void RenderView(ISceneWorld* world, const SceneViewDesc& view) = 0;
};

} // namespace cs2::scenesystem
