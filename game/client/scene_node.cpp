//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Scene Graph & Transform Hierarchy (CGameSceneNode)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "scene_node.h"

#include <algorithm>
#include <cmath>

namespace cs2::client {

namespace {

inline constexpr float kDegToRad = 0.01745329251994329577f;
inline constexpr float kRadToDeg = 57.2957795130823208768f;

inline SceneQuaternion_t AngleToQuaternion(const SceneQAngle_t& angles) noexcept {
    const float halfPitch = angles.pitch * 0.5f * kDegToRad;
    const float halfYaw   = angles.yaw   * 0.5f * kDegToRad;
    const float halfRoll  = angles.roll  * 0.5f * kDegToRad;

    const float sp = std::sin(halfPitch), cp = std::cos(halfPitch);
    const float sy = std::sin(halfYaw),   cy = std::cos(halfYaw);
    const float sr = std::sin(halfRoll),  cr = std::cos(halfRoll);

    SceneQuaternion_t q{};
    q.x = sr * cp * cy - cr * sp * sy;
    q.y = cr * sp * cy + sr * cp * sy;
    q.z = cr * cp * sy - sr * sp * cy;
    q.w = cr * cp * cy + sr * sp * sy;
    return q;
}

inline SceneQAngle_t QuaternionToAngles(const SceneQuaternion_t& q) noexcept {
    SceneQAngle_t angles{};
    const float sinp = 2.0f * (q.w * q.y - q.z * q.x);
    if (std::abs(sinp) >= 1.0f) {
        angles.pitch = std::copysign(90.0f, sinp);
    } else {
        angles.pitch = std::asin(sinp) * kRadToDeg;
    }

    const float sinyCosp = 2.0f * (q.w * q.z + q.x * q.y);
    const float cosyCosp = 1.0f - 2.0f * (q.y * q.y + q.z * q.z);
    angles.yaw = std::atan2(sinyCosp, cosyCosp) * kRadToDeg;

    const float sinrCosp = 2.0f * (q.w * q.x + q.y * q.z);
    const float cosrCosp = 1.0f - 2.0f * (q.x * q.x + q.y * q.y);
    angles.roll = std::atan2(sinrCosp, cosrCosp) * kRadToDeg;
    return angles;
}

inline SceneVector_t RotateVectorByQuaternion(
    const SceneQuaternion_t& q,
    const SceneVector_t& v) noexcept {
    const float tx = 2.0f * (q.y * v.z - q.z * v.y);
    const float ty = 2.0f * (q.z * v.x - q.x * v.z);
    const float tz = 2.0f * (q.x * v.y - q.y * v.x);
    return {
        v.x + q.w * tx + (q.y * tz - q.z * ty),
        v.y + q.w * ty + (q.z * tx - q.x * tz),
        v.z + q.w * tz + (q.x * ty - q.y * tx),
    };
}

inline SceneQuaternion_t MultiplyQuaternions(
    const SceneQuaternion_t& a,
    const SceneQuaternion_t& b) noexcept {
    return {
        a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
        a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x,
        a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
        a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z,
    };
}

inline CTransform ConcatenateTransforms(
    const CTransform& parent,
    const CTransform& local) noexcept {
    const SceneVector_t scaledLocal{
        local.m_vPosition.x * parent.m_flScale,
        local.m_vPosition.y * parent.m_flScale,
        local.m_vPosition.z * parent.m_flScale,
    };
    const SceneVector_t rotated = RotateVectorByQuaternion(parent.m_qOrientation, scaledLocal);
    CTransform out{};
    out.m_vPosition = {
        parent.m_vPosition.x + rotated.x,
        parent.m_vPosition.y + rotated.y,
        parent.m_vPosition.z + rotated.z,
    };
    out.m_flScale      = parent.m_flScale * local.m_flScale;
    out.m_qOrientation = MultiplyQuaternions(parent.m_qOrientation, local.m_qOrientation);
    return out;
}

} // namespace

// Reconstructed from client.dll @ 0x1809d0310 (CGameSceneNode::CalcWorldTransform)
void CGameSceneNode::CalcWorldTransform() noexcept {
    if (!m_bDirty) {
        return;
    }

    if (m_pParent == nullptr) {
        const float absScale = m_flParentScale * m_flScale;
        m_vecAbsOrigin   = m_vecOrigin;
        m_angAbsRotation = m_angRotation;
        m_flAbsScale     = absScale;

        m_nodeToWorld.m_qOrientation = AngleToQuaternion(m_angAbsRotation);
        m_nodeToWorld.m_vPosition    = m_vecAbsOrigin;
        m_nodeToWorld.m_flScale      = absScale;
    } else {
        CalcWorldTransformParented();
    }

    m_bDirty = false;
}

// Reconstructed from client.dll @ 0x1809f93d0 (CGameSceneNode::CalcWorldTransformParented)
void CGameSceneNode::CalcWorldTransformParented() noexcept {
    if (m_pParent == nullptr) {
        return;
    }

    if (m_pParent->m_bDirty) {
        m_pParent->CalcWorldTransform();
    }

    if (m_eHierarchyAttachType == HierarchyAttachType_t::BoneMerge) {
        m_nodeToWorld = m_pParent->m_nodeToWorld;
    } else {
        CTransform local{};
        local.m_vPosition    = m_vecOrigin;
        local.m_flScale      = m_flLocalScale;
        local.m_qOrientation = AngleToQuaternion(m_angRotation);
        m_nodeToWorld        = ConcatenateTransforms(m_pParent->m_nodeToWorld, local);
    }

    m_nodeToWorld.m_flScale = m_flParentScale * m_nodeToWorld.m_flScale;
    m_flAbsScale            = m_nodeToWorld.m_flScale;
    if (std::abs(m_flAbsScale - 1.0f) < kScaleSnapEpsilon) {
        m_flAbsScale = 1.0f;
    }

    m_angAbsRotation = QuaternionToAngles(m_nodeToWorld.m_qOrientation);
    m_vecAbsOrigin   = m_nodeToWorld.m_vPosition;
}

// Reconstructed from client.dll @ 0x1809f0990 (CGameSceneNode::Invalidate, VTable slot 15)
void CGameSceneNode::Invalidate(uint32_t flags) noexcept {
    if ((flags & (SceneInvalidateFlags::kParentChanged | SceneInvalidateFlags::kDormant)) != 0 &&
        m_bDormant != 0) {
        flags |= SceneInvalidateFlags::kSkipDormant;
    }

    const uint32_t prevFlags = m_nDirtyFlags.fetch_or(flags, std::memory_order_acq_rel);
    const uint32_t newlySet  = (~prevFlags) & flags;
    if (newlySet == 0) {
        return;
    }

    if ((newlySet & (SceneInvalidateFlags::kTransform |
                     SceneInvalidateFlags::kAngles |
                     SceneInvalidateFlags::kScale)) != 0) {
        m_bDirty = true;
    }

    if ((newlySet & (SceneInvalidateFlags::kParentChanged |
                     SceneInvalidateFlags::kDormant)) != 0 &&
        m_eHierarchyAttachType == HierarchyAttachType_t::BoneMerge) {
        m_bDirty = true;
    }

    uint32_t childFlags = flags & ~(SceneInvalidateFlags::kParentChanged |
                                    SceneInvalidateFlags::kDormant |
                                    SceneInvalidateFlags::kDetached |
                                    SceneInvalidateFlags::kSkipDormant);
    if ((flags & (SceneInvalidateFlags::kTransform |
                  SceneInvalidateFlags::kAngles |
                  SceneInvalidateFlags::kScale)) != 0) {
        childFlags |= SceneInvalidateFlags::kTransform;
        if (m_name == 0) {
            childFlags |= SceneInvalidateFlags::kBounds;
        }
    }

    for (CGameSceneNode* child = m_pChild; child != nullptr; child = child->m_pNextSibling) {
        uint32_t effectiveFlags = childFlags;
        if ((flags & 0x4d0u) != 0 &&
            child->m_eHierarchyAttachType != HierarchyAttachType_t::None &&
            child->m_eHierarchyAttachType != HierarchyAttachType_t::Parent) {
            effectiveFlags |= (SceneInvalidateFlags::kTransform | SceneInvalidateFlags::kAngles);
            if (child->m_eHierarchyAttachType == HierarchyAttachType_t::BoneMerge) {
                effectiveFlags |= SceneInvalidateFlags::kDetached;
            }
        }
        if (effectiveFlags != 0) {
            child->Invalidate(effectiveFlags);
        }
    }
}

void CGameSceneNode::PropagateHierarchyDepth(uint8_t depth) noexcept {
    m_nHierarchyDepth = depth;
    for (CGameSceneNode* child = m_pChild; child != nullptr; child = child->m_pNextSibling) {
        child->PropagateHierarchyDepth(static_cast<uint8_t>(depth + 1u));
    }
}

// Reconstructed from client.dll @ 0x180a16c80 (CGameSceneNode::AttachToParent)
bool CGameSceneNode::AttachToParent(
    CGameSceneNode* parent,
    HierarchyAttachType_t attachType,
    uint16_t attachmentIndex) noexcept {
    if (parent == nullptr || attachType == HierarchyAttachType_t::None) {
        return false;
    }

    m_nFlags &= static_cast<uint8_t>(~0x02u);
    if (attachType == HierarchyAttachType_t::BoneMerge) {
        m_nFlags |= 0x02u;
    }

    m_pParent                      = parent;
    m_eHierarchyAttachType         = attachType;
    m_nParentAttachmentOrBoneIndex = attachmentIndex;
    m_pNextSibling                 = parent->m_pChild;
    parent->m_pChild               = this;

    PropagateHierarchyDepth(static_cast<uint8_t>(parent->m_nHierarchyDepth + 1u));

    const uint32_t invalidateMask =
        (attachType == HierarchyAttachType_t::BoneMerge)
            ? (SceneInvalidateFlags::kTransform |
               SceneInvalidateFlags::kAngles |
               SceneInvalidateFlags::kScale |
               SceneInvalidateFlags::kDetached)
            : (SceneInvalidateFlags::kTransform |
               SceneInvalidateFlags::kAngles |
               SceneInvalidateFlags::kScale);
    Invalidate(invalidateMask);
    return true;
}

// Reconstructed from client.dll @ 0x1809d8650 (CGameSceneNode::DetachFromParent)
void CGameSceneNode::DetachFromParent() noexcept {
    if (m_eHierarchyAttachType == HierarchyAttachType_t::BoneMerge) {
        Invalidate(SceneInvalidateFlags::kDetached);
    }

    m_nFlags &= static_cast<uint8_t>(~0x02u);
    m_nHierarchyDepth              = 0;
    m_eHierarchyAttachType         = HierarchyAttachType_t::None;
    m_nParentAttachmentOrBoneIndex = kInvalidAttachmentIndex;

    CGameSceneNode* const parent = m_pParent;
    if (parent != nullptr) {
        CGameSceneNode* prev = nullptr;
        CGameSceneNode* cur  = parent->m_pChild;
        while (cur != nullptr && cur != this) {
            prev = cur;
            cur  = cur->m_pNextSibling;
        }
        if (cur == this) {
            if (prev != nullptr) {
                prev->m_pNextSibling = m_pNextSibling;
            } else {
                parent->m_pChild = m_pNextSibling;
            }
        }
    }

    m_pParent      = nullptr;
    m_pNextSibling = nullptr;
}

} // namespace cs2::client
