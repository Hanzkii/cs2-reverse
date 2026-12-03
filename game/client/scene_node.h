//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Scene Graph & Transform Hierarchy (CGameSceneNode)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace cs2::client {

inline constexpr uint32_t kInvalidEntityHandle     = 0xffffffffu;
inline constexpr uint16_t kInvalidAttachmentIndex  = 0xffffu;
inline constexpr uint32_t kSceneNameHashSeed       = 0x31415926u;
inline constexpr float    kScaleSnapEpsilon        = 0.001f;

struct SceneVector_t {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};
static_assert(sizeof(SceneVector_t) == 0x0c);

struct SceneQAngle_t {
    float pitch = 0.0f;
    float yaw   = 0.0f;
    float roll  = 0.0f;
};
static_assert(sizeof(SceneQAngle_t) == 0x0c);

struct alignas(16) SceneQuaternion_t {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float w = 1.0f;
};
static_assert(sizeof(SceneQuaternion_t) == 0x10);

struct alignas(16) CTransform {
    SceneVector_t     m_vPosition{};     // +0x00 .. +0x0c
    float             m_flScale = 1.0f;  // +0x0c .. +0x10
    SceneQuaternion_t m_qOrientation{};  // +0x10 .. +0x20
};
static_assert(sizeof(CTransform) == 0x20);
static_assert(offsetof(CTransform, m_flScale) == 0x0c);
static_assert(offsetof(CTransform, m_qOrientation) == 0x10);

// Recursive atomic mutex embedded in CGameSceneNode (+0x114 .. +0x120)
struct SceneAtomicMutex_t {
    std::atomic<int32_t> m_nState{0};        // +0x00
    int16_t              m_nRecursion = 0;   // +0x04
    uint16_t             m_nPad06 = 0;       // +0x06
    uint32_t             m_nOwnerThread = 0; // +0x08
};
static_assert(sizeof(SceneAtomicMutex_t) == 0x0c);

enum class HierarchyAttachType_t : uint8_t {
    None               = 0,
    BoneMerge          = 1,
    Attachment         = 2,
    Parent             = 3,
    SkeletonAttachment = 4,
};

namespace SceneInvalidateFlags {
inline constexpr uint32_t kTransform     = 0x001u;
inline constexpr uint32_t kAngles        = 0x002u;
inline constexpr uint32_t kScale         = 0x004u;
inline constexpr uint32_t kBounds        = 0x008u;
inline constexpr uint32_t kParentChanged = 0x010u;
inline constexpr uint32_t kDormant       = 0x040u;
inline constexpr uint32_t kDetached      = 0x080u;
inline constexpr uint32_t kSkipDormant   = 0x200u;
} // namespace SceneInvalidateFlags

// Clean-room layout of client.dll CGameSceneNode (VTable @ 0x181c2ebf8, 32 slots)
struct alignas(16) CGameSceneNode {
    void*                 m_pVftable = nullptr;                            // +0x00
    uint8_t               m_Pad08[0x08]{};                                 // +0x08
    CTransform            m_nodeToWorld{};                                 // +0x10 .. +0x30
    void*                 m_pOwner = nullptr;                              // +0x30 (CEntityInstance*)
    CGameSceneNode*       m_pParent = nullptr;                             // +0x38
    CGameSceneNode*       m_pChild = nullptr;                              // +0x40
    CGameSceneNode*       m_pNextSibling = nullptr;                        // +0x48
    void*                 m_pBoneMergeData = nullptr;                      // +0x50
    void*                 m_pAttachmentCache = nullptr;                    // +0x58
    void*                 m_pInterpRotation = nullptr;                     // +0x60
    void*                 m_pInterpOrigin = nullptr;                       // +0x68
    uint8_t               m_Pad70[0x08]{};                                 // +0x70
    uint32_t              m_hParent = kInvalidEntityHandle;                // +0x78 (CHandle<CEntityInstance>)
    uint32_t              m_nHierarchyAttachName = 0;                      // +0x7c (CUtlStringToken)
    SceneVector_t         m_vRenderOrigin{};                               // +0x80 .. +0x8c
    uint8_t               m_Pad8C[0x2c]{};                                 // +0x8c .. +0xb8
    SceneQAngle_t         m_angNetworkRotation{};                          // +0xb8 .. +0xc4
    float                 m_flScale = 1.0f;                                // +0xc4
    SceneVector_t         m_vecAbsOrigin{};                                // +0xc8 .. +0xd4
    SceneQAngle_t         m_angAbsRotation{};                              // +0xd4 .. +0xe0
    float                 m_flAbsScale = 1.0f;                             // +0xe0
    SceneVector_t         m_vecOrigin{};                                   // +0xe4 .. +0xf0
    SceneQAngle_t         m_angRotation{};                                 // +0xf0 .. +0xfc
    float                 m_flLocalScale = 1.0f;                           // +0xfc
    uint16_t              m_nParentAttachmentOrBoneIndex = kInvalidAttachmentIndex; // +0x100
    uint8_t               m_bHierarchyDirty = 0;                           // +0x102
    uint8_t               m_bNeedsNetworkSync = 0;                         // +0x103
    uint8_t               m_Pad104 = 0;                                    // +0x104
    uint8_t               m_nFlags = 0;                                    // +0x105 (bit 1 = bone merge)
    uint8_t               m_nFlags2 = 0;                                   // +0x106
    uint8_t               m_nHierarchyDepth = 0;                           // +0x107
    HierarchyAttachType_t m_eHierarchyAttachType = HierarchyAttachType_t::None; // +0x108
    uint8_t               m_bDormant = 0;                                  // +0x109
    uint8_t               m_Pad10A[0x02]{};                                // +0x10a
    uint32_t              m_name = 0;                                      // +0x10c (CUtlStringToken)
    bool                  m_bDirty = false;                                // +0x110
    bool                  m_bBoundsDirty = false;                          // +0x111
    uint8_t               m_Pad112[0x02]{};                                // +0x112
    SceneAtomicMutex_t    m_mutex{};                                       // +0x114 .. +0x120
    uint32_t              m_nParentAttachmentName = 0;                     // +0x120
    float                 m_flParentScale = 1.0f;                          // +0x124
    std::atomic<uint32_t> m_nDirtyFlags{0};                                // +0x128

    void CalcWorldTransform() noexcept;
    void Invalidate(uint32_t flags) noexcept;
    bool AttachToParent(
        CGameSceneNode* parent,
        HierarchyAttachType_t attachType,
        uint16_t attachmentIndex = kInvalidAttachmentIndex) noexcept;
    void DetachFromParent() noexcept;

private:
    void CalcWorldTransformParented() noexcept;
    void PropagateHierarchyDepth(uint8_t depth) noexcept;
};

static_assert(offsetof(CGameSceneNode, m_nodeToWorld) == 0x10);
static_assert(offsetof(CGameSceneNode, m_pOwner) == 0x30);
static_assert(offsetof(CGameSceneNode, m_pParent) == 0x38);
static_assert(offsetof(CGameSceneNode, m_pChild) == 0x40);
static_assert(offsetof(CGameSceneNode, m_pNextSibling) == 0x48);
static_assert(offsetof(CGameSceneNode, m_hParent) == 0x78);
static_assert(offsetof(CGameSceneNode, m_vRenderOrigin) == 0x80);
static_assert(offsetof(CGameSceneNode, m_angNetworkRotation) == 0xb8);
static_assert(offsetof(CGameSceneNode, m_flScale) == 0xc4);
static_assert(offsetof(CGameSceneNode, m_vecAbsOrigin) == 0xc8);
static_assert(offsetof(CGameSceneNode, m_angAbsRotation) == 0xd4);
static_assert(offsetof(CGameSceneNode, m_flAbsScale) == 0xe0);
static_assert(offsetof(CGameSceneNode, m_vecOrigin) == 0xe4);
static_assert(offsetof(CGameSceneNode, m_angRotation) == 0xf0);
static_assert(offsetof(CGameSceneNode, m_flLocalScale) == 0xfc);
static_assert(offsetof(CGameSceneNode, m_nParentAttachmentOrBoneIndex) == 0x100);
static_assert(offsetof(CGameSceneNode, m_nHierarchyDepth) == 0x107);
static_assert(offsetof(CGameSceneNode, m_eHierarchyAttachType) == 0x108);
static_assert(offsetof(CGameSceneNode, m_bDormant) == 0x109);
static_assert(offsetof(CGameSceneNode, m_name) == 0x10c);
static_assert(offsetof(CGameSceneNode, m_bDirty) == 0x110);
static_assert(offsetof(CGameSceneNode, m_bBoundsDirty) == 0x111);
static_assert(offsetof(CGameSceneNode, m_mutex) == 0x114);
static_assert(offsetof(CGameSceneNode, m_flParentScale) == 0x124);
static_assert(offsetof(CGameSceneNode, m_nDirtyFlags) == 0x128);

} // namespace cs2::client
