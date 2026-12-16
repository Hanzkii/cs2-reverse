#include "bone_setup.h"
#include "../animationsystem/two_bone_ik.h"
#include <algorithm>
#include <cstring>
#include <cmath>

namespace cs2::client {

// ============================================================================
// CBoneMergeCache Implementation
// ============================================================================
void CBoneMergeCache::Init(CSkeletonInstance* pOwner, CSkeletonInstance* pFollower, const int* pBoneMap, int count) noexcept {
    m_pOwner = pOwner;
    m_pFollower = pFollower;
    m_mergedBoneIndices.clear();

    if (!pOwner || !pFollower || !pBoneMap || count <= 0) {
        return;
    }

    const int ownerMax = pOwner->GetBoneCount();
    for (int i = 0; i < count; ++i) {
        const int ownerIdx = pBoneMap[i];
        if (ownerIdx >= 0 && ownerIdx < ownerMax) {
            m_mergedBoneIndices.push_back({i, ownerIdx});
        }
    }
}

int CBoneMergeCache::MergeBones(matrix3x4_t* pOutFollowerBones, const matrix3x4_t* pOwnerBones) const noexcept {
    if (!pOutFollowerBones || !pOwnerBones || m_mergedBoneIndices.empty()) {
        return 0;
    }

    int merged = 0;
    for (const auto& pair : m_mergedBoneIndices) {
        pOutFollowerBones[pair.followerBoneIndex] = pOwnerBones[pair.ownerBoneIndex];
        ++merged;
    }
    return merged;
}

// ============================================================================
// C_BaseEntityAnimGraph Implementation
// ============================================================================
C_BaseEntityAnimGraph::C_BaseEntityAnimGraph() = default;

void C_BaseEntityAnimGraph::AttachSkeleton(CSkeletonInstance* pSkeleton, const int* pBoneParents, int boneCount) noexcept {
    m_pSkeletonInstance = pSkeleton;
    m_boneParents.clear();
    m_localBoneTransforms.clear();
    m_worldBoneTransforms.clear();
    m_cachedBoneMatrices.clear();

    if (!pSkeleton || boneCount <= 0) return;

    m_boneParents.resize(static_cast<std::size_t>(boneCount), -1);
    m_localBoneTransforms.resize(static_cast<std::size_t>(boneCount));
    m_worldBoneTransforms.resize(static_cast<std::size_t>(boneCount));
    m_cachedBoneMatrices.resize(static_cast<std::size_t>(boneCount));

    if (pBoneParents) {
        for (int i = 0; i < boneCount; ++i) {
            m_boneParents[static_cast<std::size_t>(i)] = pBoneParents[i];
        }
    }

    // Set bone array pointer and count in CModelState
    pSkeleton->m_modelState.m_nBoneCount = static_cast<std::uint16_t>(boneCount);
    pSkeleton->m_modelState.m_pBoneArray = m_worldBoneTransforms.data();
    pSkeleton->ClearCalculatedBoneFlags();
}

void C_BaseEntityAnimGraph::SetLocalBoneTransform(int boneIndex, const CTransform& localTransform) noexcept {
    if (boneIndex >= 0 && static_cast<std::size_t>(boneIndex) < m_localBoneTransforms.size()) {
        m_localBoneTransforms[static_cast<std::size_t>(boneIndex)] = localTransform;
        if (m_pSkeletonInstance) {
            m_pSkeletonInstance->ClearCalculatedBoneFlags();
        }
    }
}

void C_BaseEntityAnimGraph::CalculateWorldBones(std::uint32_t boneMask) noexcept {
    if (!m_pSkeletonInstance || m_boneParents.empty()) return;

    const std::size_t count = m_boneParents.size();
    const CTransform& rootToWorld = m_pSkeletonInstance->m_nodeToWorld;

    for (std::size_t i = 0; i < count; ++i) {
        const int parentIdx = m_boneParents[i];
        if (parentIdx < 0 || static_cast<std::size_t>(parentIdx) >= count) {
            // Root bone: concatenate with model's root m_nodeToWorld
            CTransform::ConcatenateTransforms(rootToWorld, m_localBoneTransforms[i], &m_worldBoneTransforms[i]);
        } else {
            // Child bone: concatenate with parent bone's evaluated world CTransform
            CTransform::ConcatenateTransforms(m_worldBoneTransforms[static_cast<std::size_t>(parentIdx)],
                                              m_localBoneTransforms[i],
                                              &m_worldBoneTransforms[i]);
        }

        // Convert to matrix3x4_t format for skinning and ray-tracing
        m_cachedBoneMatrices[i] = m_worldBoneTransforms[i].ToMatrix3x4();
    }

    m_pSkeletonInstance->SetCalculatedBoneFlags(boneMask | shared::BONE_FLAG_CALCULATED | shared::BONE_FLAG_WORLD_SPACE);
}

bool C_BaseEntityAnimGraph::SetupBones(matrix3x4_t* pOutBones, int maxBones, std::uint32_t boneMask, float currentTime) noexcept {
    if (!m_pSkeletonInstance || !pOutBones || maxBones <= 0) return false;

    const int boneCount = m_pSkeletonInstance->GetBoneCount();
    if (boneCount <= 0 || boneCount > maxBones) return false;

    // 1. Lazy evaluation check: if bones were already calculated for this mask and timestamp, copy cached matrices
    if (m_flLastBoneSetupTime == currentTime && m_pSkeletonInstance->HasCalculatedBones(boneMask)) {
        for (int i = 0; i < boneCount; ++i) {
            pOutBones[i] = m_cachedBoneMatrices[static_cast<std::size_t>(i)];
        }
        return true;
    }

    // 2. Evaluate forward kinematics traversal
    CalculateWorldBones(boneMask);
    m_flLastBoneSetupTime = currentTime;

    // 3. Export to caller buffer
    for (int i = 0; i < boneCount; ++i) {
        pOutBones[i] = m_cachedBoneMatrices[static_cast<std::size_t>(i)];
    }

    return true;
}

bool C_BaseEntityAnimGraph::GetBonePosition(int boneIndex, Vector3D& outPos) const noexcept {
    if (!m_pSkeletonInstance || boneIndex < 0 ||
        static_cast<std::size_t>(boneIndex) >= m_worldBoneTransforms.size()) {
        return false;
    }
    outPos = m_worldBoneTransforms[static_cast<std::size_t>(boneIndex)].GetPosition();
    return true;
}

bool C_BaseEntityAnimGraph::GetBoneMatrix(int boneIndex, matrix3x4_t& outMatrix) const noexcept {
    if (!m_pSkeletonInstance || boneIndex < 0 ||
        static_cast<std::size_t>(boneIndex) >= m_cachedBoneMatrices.size()) {
        return false;
    }
    outMatrix = m_cachedBoneMatrices[static_cast<std::size_t>(boneIndex)];
    return true;
}

bool C_BaseEntityAnimGraph::GetHitboxWorldBounds(const CHitBox& hitbox, Vector3D& outWorldCenter, Vector3D& outWorldMins, Vector3D& outWorldMaxs) const noexcept {
    matrix3x4_t boneMatrix;
    if (!GetBoneMatrix(static_cast<int>(hitbox.m_nBoneId), boneMatrix)) {
        return false;
    }

    // Transform local minimum and maximum bounding coordinates
    const Vector3D p1 = boneMatrix.TransformVector(hitbox.m_vMinBounds);
    const Vector3D p2 = boneMatrix.TransformVector(hitbox.m_vMaxBounds);

    outWorldCenter = (p1 + p2) * 0.5f;
    outWorldMins = {
        std::min(p1.x, p2.x) - hitbox.m_flShapeRadius,
        std::min(p1.y, p2.y) - hitbox.m_flShapeRadius,
        std::min(p1.z, p2.z) - hitbox.m_flShapeRadius
    };
    outWorldMaxs = {
        std::max(p1.x, p2.x) + hitbox.m_flShapeRadius,
        std::max(p1.y, p2.y) + hitbox.m_flShapeRadius,
        std::max(p1.z, p2.z) + hitbox.m_flShapeRadius
    };

    return true;
}

// ============================================================================
// CViewModelArmSolver Implementation
// ============================================================================
namespace {

inline CTransform InvertRigidTransform(const CTransform& t) noexcept {
    CTransform inv;
    inv.qx = -t.qx;
    inv.qy = -t.qy;
    inv.qz = -t.qz;
    inv.qw = t.qw;
    inv.scale = (std::abs(t.scale) > 1e-6f) ? (1.0f / t.scale) : 1.0f;
    const Vector3D rp = inv.RotateVector({t.px, t.py, t.pz});
    inv.px = -rp.x * inv.scale;
    inv.py = -rp.y * inv.scale;
    inv.pz = -rp.z * inv.scale;
    return inv;
}

inline void NormalizeQuat(float& qx, float& qy, float& qz, float& qw) noexcept {
    const float lenSq = qx * qx + qy * qy + qz * qz + qw * qw;
    if (lenSq > 1e-8f) {
        const float inv = 1.0f / std::sqrt(lenSq);
        qx *= inv; qy *= inv; qz *= inv; qw *= inv;
    } else {
        qx = 0.0f; qy = 0.0f; qz = 0.0f; qw = 1.0f;
    }
}

inline CTransform QuatMulTransform(
    float ax, float ay, float az, float aw,
    const CTransform& b,
    const Vector3D& pos) noexcept {
    CTransform out;
    out.qx = aw * b.qx + ax * b.qw + ay * b.qz - az * b.qy;
    out.qy = aw * b.qy - ax * b.qz + ay * b.qw + az * b.qx;
    out.qz = aw * b.qz + ax * b.qy - ay * b.qx + az * b.qw;
    out.qw = aw * b.qw - ax * b.qx - ay * b.qy - az * b.qz;
    NormalizeQuat(out.qx, out.qy, out.qz, out.qw);
    out.px = pos.x;
    out.py = pos.y;
    out.pz = pos.z;
    out.scale = b.scale;
    return out;
}

inline void QuatFromTwoVectors(
    const Vector3D& fromVec,
    const Vector3D& toVec,
    float& outX, float& outY, float& outZ, float& outW) noexcept {
    const float fLen = std::sqrt(fromVec.x * fromVec.x + fromVec.y * fromVec.y + fromVec.z * fromVec.z);
    const float tLen = std::sqrt(toVec.x * toVec.x + toVec.y * toVec.y + toVec.z * toVec.z);
    if (fLen < 1e-6f || tLen < 1e-6f) {
        outX = 0.0f; outY = 0.0f; outZ = 0.0f; outW = 1.0f;
        return;
    }
    const Vector3D u{fromVec.x / fLen, fromVec.y / fLen, fromVec.z / fLen};
    const Vector3D v{toVec.x / tLen, toVec.y / tLen, toVec.z / tLen};
    const float dot = std::clamp(u.x * v.x + u.y * v.y + u.z * v.z, -1.0f, 1.0f);
    if (dot > 0.9999f) {
        outX = 0.0f; outY = 0.0f; outZ = 0.0f; outW = 1.0f;
        return;
    }
    if (dot < -0.9999f) {
        // 180-degree rotation around any orthogonal axis
        Vector3D axis{1.0f, 0.0f, 0.0f};
        if (std::abs(u.x) > 0.9f) axis = {0.0f, 1.0f, 0.0f};
        const Vector3D ortho{
            u.y * axis.z - u.z * axis.y,
            u.z * axis.x - u.x * axis.z,
            u.x * axis.y - u.y * axis.x
        };
        outX = ortho.x; outY = ortho.y; outZ = ortho.z; outW = 0.0f;
        NormalizeQuat(outX, outY, outZ, outW);
        return;
    }
    outX = u.y * v.z - u.z * v.y;
    outY = u.z * v.x - u.x * v.z;
    outZ = u.x * v.y - u.y * v.x;
    outW = 1.0f + dot;
    NormalizeQuat(outX, outY, outZ, outW);
}

inline float VecDist(const Vector3D& a, const Vector3D& b) noexcept {
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    const float dz = b.z - a.z;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline Vector3D VecNorm(const Vector3D& v) noexcept {
    const float len = std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z);
    return (len > 1e-6f) ? Vector3D{v.x / len, v.y / len, v.z / len} : Vector3D{1.0f, 0.0f, 0.0f};
}

inline Vector3D VecCross(const Vector3D& a, const Vector3D& b) noexcept {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

inline void Mat3ToQuat(const float m[3][3], float& qx, float& qy, float& qz, float& qw) noexcept {
    const float tr = m[0][0] + m[1][1] + m[2][2];
    if (tr > 0.0f) {
        const float s = std::sqrt(tr + 1.0f) * 2.0f;
        qw = 0.25f * s;
        qx = (m[2][1] - m[1][2]) / s;
        qy = (m[0][2] - m[2][0]) / s;
        qz = (m[1][0] - m[0][1]) / s;
    } else if (m[0][0] > m[1][1] && m[0][0] > m[2][2]) {
        const float s = std::sqrt(1.0f + m[0][0] - m[1][1] - m[2][2]) * 2.0f;
        qw = (m[2][1] - m[1][2]) / s;
        qx = 0.25f * s;
        qy = (m[0][1] + m[1][0]) / s;
        qz = (m[0][2] + m[2][0]) / s;
    } else if (m[1][1] > m[2][2]) {
        const float s = std::sqrt(1.0f + m[1][1] - m[0][0] - m[2][2]) * 2.0f;
        qw = (m[0][2] - m[2][0]) / s;
        qx = (m[0][1] + m[1][0]) / s;
        qy = 0.25f * s;
        qz = (m[1][2] + m[2][1]) / s;
    } else {
        const float s = std::sqrt(1.0f + m[2][2] - m[0][0] - m[1][1]) * 2.0f;
        qw = (m[1][0] - m[0][1]) / s;
        qx = (m[0][2] + m[2][0]) / s;
        qy = (m[1][2] + m[2][1]) / s;
        qz = 0.25f * s;
    }
    NormalizeQuat(qx, qy, qz, qw);
}

} // namespace

void CViewModelArmSolver::InitSkeleton(
    const std::vector<std::string>& boneNames,
    const std::vector<int>& parents,
    const std::vector<CTransform>& localBindPose,
    bool bindPoseIsWorldSpace) noexcept {

    m_boneNames = boneNames;
    m_parents = parents;
    m_localBind = localBindPose;

    const size_t n = std::min({m_boneNames.size(), m_parents.size(), m_localBind.size()});
    m_bindWorld.resize(n);
    m_invBindWorld.resize(n);
    m_invBindMatrices.resize(n);
    m_left = {};
    m_right = {};

    auto findBone = [&](const char* target) -> int {
        for (size_t i = 0; i < n; ++i) {
            if (m_boneNames[i] == target) return static_cast<int>(i);
        }
        return -1;
    };

    // Resolve bone indices matching client.dll @ AnimGraph_BindHandBones (0x180709000)
    m_left.clavicle     = findBone("clavicle_L");
    m_left.upper        = findBone("arm_upper_L");
    m_left.lower        = findBone("arm_lower_L");
    m_left.hand         = findBone("hand_L");
    m_left.middleFinger = findBone("finger_middle_2_L");
    m_left.thumb        = findBone("finger_thumb_2_L");

    m_right.clavicle     = findBone("clavicle_R");
    m_right.upper        = findBone("arm_upper_R");
    m_right.lower        = findBone("arm_lower_R");
    m_right.hand         = findBone("hand_R");
    m_right.middleFinger = findBone("finger_middle_2_R");
    m_right.thumb        = findBone("finger_thumb_2_R");

    if (bindPoseIsWorldSpace) {
        // Input poses are already in model/world space (e.g. from VMDL MDAT/bbox extraction).
        // Fill any missing intermediate joint (such as arm_lower_L/R at origin) by midpointing
        // between its parent and child, then derive m_localBind = inv(world[parent]) * world[i].
        m_bindWorld = m_localBind;
        auto fixZeroMid = [&](int upperIdx, int lowerIdx, int handIdx) {
            if (upperIdx >= 0 && lowerIdx >= 0 && handIdx >= 0) {
                const auto& lPos = m_bindWorld[lowerIdx];
                if (std::abs(lPos.px) < 1e-4f && std::abs(lPos.py) < 1e-4f && std::abs(lPos.pz) < 1e-4f) {
                    const auto& u = m_bindWorld[upperIdx];
                    const auto& h = m_bindWorld[handIdx];
                    m_bindWorld[lowerIdx].px = 0.5f * (u.px + h.px);
                    m_bindWorld[lowerIdx].py = 0.5f * (u.py + h.py);
                    m_bindWorld[lowerIdx].pz = 0.5f * (u.pz + h.pz);
                }
            }
        };
        fixZeroMid(m_left.upper, m_left.lower, m_left.hand);
        fixZeroMid(m_right.upper, m_right.lower, m_right.hand);

        for (size_t i = 0; i < n; ++i) {
            const int p = m_parents[i];
            if (p >= 0 && static_cast<size_t>(p) < n) {
                const CTransform invP = InvertRigidTransform(m_bindWorld[p]);
                CTransform::ConcatenateTransforms(invP, m_bindWorld[i], &m_localBind[i]);
            } else {
                m_localBind[i] = m_bindWorld[i];
            }
            m_invBindWorld[i] = InvertRigidTransform(m_bindWorld[i]);
            m_invBindMatrices[i] = m_invBindWorld[i].ToMatrix3x4();
        }
    } else {
        // Compute world-space bind pose and exact m_invBindPose per bone from parent-space transforms
        for (size_t i = 0; i < n; ++i) {
            const int p = m_parents[i];
            if (p >= 0 && static_cast<size_t>(p) < i) {
                CTransform::ConcatenateTransforms(m_bindWorld[p], m_localBind[i], &m_bindWorld[i]);
            } else {
                m_bindWorld[i] = m_localBind[i];
            }
            m_invBindWorld[i] = InvertRigidTransform(m_bindWorld[i]);
            m_invBindMatrices[i] = m_invBindWorld[i].ToMatrix3x4();
        }
    }

    auto measureArm = [&](ArmIndices& arm) {
        if (arm.upper >= 0 && arm.lower >= 0 && arm.hand >= 0) {
            const Vector3D pU = m_bindWorld[arm.upper].GetPosition();
            const Vector3D pL = m_bindWorld[arm.lower].GetPosition();
            const Vector3D pH = m_bindWorld[arm.hand].GetPosition();
            arm.lenUpper = std::max(1.0f, VecDist(pU, pL));
            arm.lenLower = std::max(1.0f, VecDist(pL, pH));
        }
    };
    measureArm(m_left);
    measureArm(m_right);
}

void CViewModelArmSolver::InitSkeletonWithInvBindPose(
    const std::vector<std::string>& boneNames,
    const std::vector<int>& parents,
    const std::vector<matrix3x4_t>& invBindPoses) noexcept {

    m_boneNames = boneNames;
    m_parents = parents;
    const size_t n = std::min({m_boneNames.size(), m_parents.size(), invBindPoses.size()});
    m_invBindMatrices.assign(invBindPoses.begin(), invBindPoses.begin() + static_cast<std::ptrdiff_t>(n));
    m_bindWorld.resize(n);
    m_invBindWorld.resize(n);
    m_localBind.resize(n);
    m_left = {};
    m_right = {};

    auto findBone = [&](const char* target) -> int {
        for (size_t i = 0; i < n; ++i) {
            if (m_boneNames[i] == target) return static_cast<int>(i);
        }
        return -1;
    };

    m_left.clavicle     = findBone("clavicle_L");
    m_left.upper        = findBone("arm_upper_L");
    m_left.lower        = findBone("arm_lower_L");
    m_left.hand         = findBone("hand_L");
    m_left.middleFinger = findBone("finger_middle_2_L");
    m_left.thumb        = findBone("finger_thumb_2_L");

    m_right.clavicle     = findBone("clavicle_R");
    m_right.upper        = findBone("arm_upper_R");
    m_right.lower        = findBone("arm_lower_R");
    m_right.hand         = findBone("hand_R");
    m_right.middleFinger = findBone("finger_middle_2_R");
    m_right.thumb        = findBone("finger_thumb_2_R");

    for (size_t i = 0; i < n; ++i) {
        const auto& m = m_invBindMatrices[i];
        float r[3][3]{
            {m.m[0][0], m.m[1][0], m.m[2][0]},
            {m.m[0][1], m.m[1][1], m.m[2][1]},
            {m.m[0][2], m.m[1][2], m.m[2][2]}
        };
        float qx = 0.0f, qy = 0.0f, qz = 0.0f, qw = 1.0f;
        Mat3ToQuat(r, qx, qy, qz, qw);
        const float px = -(m.m[0][0] * m.m[0][3] + m.m[1][0] * m.m[1][3] + m.m[2][0] * m.m[2][3]);
        const float py = -(m.m[0][1] * m.m[0][3] + m.m[1][1] * m.m[1][3] + m.m[2][1] * m.m[2][3]);
        const float pz = -(m.m[0][2] * m.m[0][3] + m.m[1][2] * m.m[1][3] + m.m[2][2] * m.m[2][3]);
        m_bindWorld[i] = CTransform(qx, qy, qz, qw, px, py, pz, 1.0f);
        m_invBindWorld[i] = InvertRigidTransform(m_bindWorld[i]);
    }

    for (size_t i = 0; i < n; ++i) {
        const int p = m_parents[i];
        if (p >= 0 && static_cast<size_t>(p) < n) {
            const CTransform invP = InvertRigidTransform(m_bindWorld[p]);
            CTransform::ConcatenateTransforms(invP, m_bindWorld[i], &m_localBind[i]);
        } else {
            m_localBind[i] = m_bindWorld[i];
        }
    }

    auto measureArm = [&](ArmIndices& arm) {
        if (arm.upper >= 0 && arm.lower >= 0 && arm.hand >= 0) {
            const Vector3D pU = m_bindWorld[arm.upper].GetPosition();
            const Vector3D pL = m_bindWorld[arm.lower].GetPosition();
            const Vector3D pH = m_bindWorld[arm.hand].GetPosition();
            arm.lenUpper = std::max(1.0f, VecDist(pU, pL));
            arm.lenLower = std::max(1.0f, VecDist(pL, pH));
        }
    };
    measureArm(m_left);
    measureArm(m_right);
}

void CViewModelArmSolver::SolveFromClip(
    const std::vector<std::string>& clipBoneNames,
    const std::vector<CTransform>& clipModelPose,
    int wpnBoneIdx,
    const Vector3D& weaponOffset,
    std::vector<matrix3x4_t>& outSkinMatrices) const noexcept {

    const size_t n = m_bindWorld.size();
    outSkinMatrices.resize(n);
    if (n == 0) return;

    CTransform invWpn(0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f);
    if (wpnBoneIdx >= 0 && static_cast<size_t>(wpnBoneIdx) < clipModelPose.size()) {
        invWpn = InvertRigidTransform(clipModelPose[static_cast<size_t>(wpnBoneIdx)]);
    }
    const CTransform wpnOffsetXform(0.0f, 0.0f, 0.0f, 1.0f, weaponOffset.x, weaponOffset.y, weaponOffset.z, 1.0f);

    std::vector<CTransform> curWorld = m_bindWorld;
    std::vector<uint8_t> solved(n, 0);

    const size_t nClip = std::min(clipBoneNames.size(), clipModelPose.size());
    for (size_t i = 0; i < n; ++i) {
        if (m_boneNames[i] == "root_motion" || m_boneNames[i] == "wpn") continue;
        for (size_t ci = 0; ci < nClip; ++ci) {
            if (m_boneNames[i] == clipBoneNames[ci]) {
                CTransform rel{};
                CTransform::ConcatenateTransforms(invWpn, clipModelPose[ci], &rel);
                CTransform::ConcatenateTransforms(wpnOffsetXform, rel, &curWorld[i]);
                solved[i] = 1;
                break;
            }
        }
    }

    // Propagate unmapped child/twist bones (e.g. arm_lower_L_TWIST, arm_upper_L_TWIST) from their solved parents
    for (size_t pass = 0; pass < n; ++pass) {
        bool anyProgress = false;
        for (size_t i = 0; i < n; ++i) {
            if (solved[i]) continue;
            const int p = m_parents[i];
            if (p >= 0 && static_cast<size_t>(p) < n && solved[static_cast<size_t>(p)]) {
                CTransform::ConcatenateTransforms(curWorld[static_cast<size_t>(p)], m_localBind[i], &curWorld[i]);
                solved[i] = 1;
                anyProgress = true;
            }
        }
        if (!anyProgress) break;
    }

    auto mulMat3x4 = [](const matrix3x4_t& a, const matrix3x4_t& b) -> matrix3x4_t {
        matrix3x4_t r{};
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col) {
                r.m[row][col] = a.m[row][0] * b.m[0][col] + a.m[row][1] * b.m[1][col] + a.m[row][2] * b.m[2][col];
            }
            r.m[row][3] = a.m[row][0] * b.m[0][3] + a.m[row][1] * b.m[1][3] + a.m[row][2] * b.m[2][3] + a.m[row][3];
        }
        return r;
    };

    for (size_t i = 0; i < n; ++i) {
        const matrix3x4_t worldM = curWorld[i].ToMatrix3x4();
        outSkinMatrices[i] = (i < m_invBindMatrices.size())
            ? mulMat3x4(worldM, m_invBindMatrices[i])
            : matrix3x4_t::Identity();
    }
}

void CViewModelArmSolver::SolveHandsAndArms(
    const HandTarget& leftHand,
    const HandTarget& rightHand,
    const Vector3D& shoulderL,
    const Vector3D& shoulderR,
    const Vector3D& elbowPoleL,
    const Vector3D& elbowPoleR,
    std::vector<matrix3x4_t>& outSkinMatrices) const noexcept {

    const size_t n = m_bindWorld.size();
    outSkinMatrices.resize(n);
    if (n == 0) return;

    std::vector<CTransform> curWorld = m_bindWorld;
    std::vector<bool> boneOverridden(n, false);

    auto solveSide = [&](const ArmIndices& arm, const HandTarget& target, const Vector3D& shoulderPos, const Vector3D& pole) {
        if (arm.upper < 0 || arm.lower < 0 || arm.hand < 0) return;

        using IK = cs2::animationsystem::CTwoBoneIKSolver;
        const auto ik = IK::Solve(
            {shoulderPos.x, shoulderPos.y, shoulderPos.z},
            {target.position.x, target.position.y, target.position.z},
            {pole.x, pole.y, pole.z},
            arm.lenUpper,
            arm.lenLower);

        const Vector3D pRoot{ik.rootPos.x, ik.rootPos.y, ik.rootPos.z};
        const Vector3D pMid{ik.midPos.x, ik.midPos.y, ik.midPos.z};
        const Vector3D pEff{ik.effectorPos.x, ik.effectorPos.y, ik.effectorPos.z};

        const Vector3D bindU = m_bindWorld[arm.upper].GetPosition();
        const Vector3D bindL = m_bindWorld[arm.lower].GetPosition();
        const Vector3D bindH = m_bindWorld[arm.hand].GetPosition();

        const Vector3D bindDirU{bindL.x - bindU.x, bindL.y - bindU.y, bindL.z - bindU.z};
        const Vector3D curDirU{pMid.x - pRoot.x, pMid.y - pRoot.y, pMid.z - pRoot.z};
        float dqUx = 0, dqUy = 0, dqUz = 0, dqUw = 1;
        QuatFromTwoVectors(bindDirU, curDirU, dqUx, dqUy, dqUz, dqUw);
        curWorld[arm.upper] = QuatMulTransform(dqUx, dqUy, dqUz, dqUw, m_bindWorld[arm.upper], pRoot);
        boneOverridden[arm.upper] = true;

        const Vector3D bindDirL{bindH.x - bindL.x, bindH.y - bindL.y, bindH.z - bindL.z};
        const Vector3D curDirL{pEff.x - pMid.x, pEff.y - pMid.y, pEff.z - pMid.z};
        float dqLx = 0, dqLy = 0, dqLz = 0, dqLw = 1;
        QuatFromTwoVectors(bindDirL, curDirL, dqLx, dqLy, dqLz, dqLw);
        curWorld[arm.lower] = QuatMulTransform(dqLx, dqLy, dqLz, dqLw, m_bindWorld[arm.lower], pMid);
        boneOverridden[arm.lower] = true;

        if (target.useBasis && arm.middleFinger >= 0 && arm.thumb >= 0) {
            const Vector3D bH = m_bindWorld[arm.hand].GetPosition();
            const Vector3D bF = m_bindWorld[arm.middleFinger].GetPosition();
            const Vector3D bT = m_bindWorld[arm.thumb].GetPosition();
            const Vector3D Fb = VecNorm({bF.x - bH.x, bF.y - bH.y, bF.z - bH.z});
            const Vector3D rawTb{bT.x - bH.x, bT.y - bH.y, bT.z - bH.z};
            const float dotFTb = Fb.x * rawTb.x + Fb.y * rawTb.y + Fb.z * rawTb.z;
            const Vector3D Ub = VecNorm({rawTb.x - Fb.x * dotFTb, rawTb.y - Fb.y * dotFTb, rawTb.z - Fb.z * dotFTb});
            const Vector3D Pb = VecCross(Fb, Ub);

            const Vector3D Ft = VecNorm(target.fingerDir);
            const float dotFTt = Ft.x * target.thumbUp.x + Ft.y * target.thumbUp.y + Ft.z * target.thumbUp.z;
            const Vector3D Ut = VecNorm({target.thumbUp.x - Ft.x * dotFTt, target.thumbUp.y - Ft.y * dotFTt, target.thumbUp.z - Ft.z * dotFTt});
            const Vector3D Pt = VecCross(Ft, Ut);

            // R = [Ft Ut Pt] * [Fb Ub Pb]^T
            float rot[3][3]{};
            const Vector3D tgtCols[3]{Ft, Ut, Pt};
            const Vector3D bindCols[3]{Fb, Ub, Pb};
            for (int r = 0; r < 3; ++r) {
                const float tx = (r == 0) ? tgtCols[0].x : (r == 1 ? tgtCols[0].y : tgtCols[0].z);
                const float ty = (r == 0) ? tgtCols[1].x : (r == 1 ? tgtCols[1].y : tgtCols[1].z);
                const float tz = (r == 0) ? tgtCols[2].x : (r == 1 ? tgtCols[2].y : tgtCols[2].z);
                for (int c = 0; c < 3; ++c) {
                    const float bx = (c == 0) ? bindCols[0].x : (c == 1 ? bindCols[0].y : bindCols[0].z);
                    const float by = (c == 0) ? bindCols[1].x : (c == 1 ? bindCols[1].y : bindCols[1].z);
                    const float bz = (c == 0) ? bindCols[2].x : (c == 1 ? bindCols[2].y : bindCols[2].z);
                    rot[r][c] = tx * bx + ty * by + tz * bz;
                }
            }
            float dqx = 0, dqy = 0, dqz = 0, dqw = 1;
            Mat3ToQuat(rot, dqx, dqy, dqz, dqw);
            curWorld[arm.hand] = QuatMulTransform(dqx, dqy, dqz, dqw, m_bindWorld[arm.hand], pEff);
        } else if (target.alignWithForearm) {
            // Align wrist smoothly with forearm direction + axial roll around forearm
            const float fLen = std::sqrt(curDirL.x * curDirL.x + curDirL.y * curDirL.y + curDirL.z * curDirL.z);
            Vector3D axis = (fLen > 1e-6f)
                ? Vector3D{curDirL.x / fLen, curDirL.y / fLen, curDirL.z / fLen}
                : Vector3D{1.0f, 0.0f, 0.0f};
            const float half = target.wristRollRad * 0.5f;
            const float s = std::sin(half);
            const float c = std::cos(half);
            curWorld[arm.hand] = QuatMulTransform(
                axis.x * s, axis.y * s, axis.z * s, c,
                curWorld[arm.lower],
                pEff);
        } else {
            curWorld[arm.hand] = CTransform(
                target.qx, target.qy, target.qz, target.qw,
                pEff.x, pEff.y, pEff.z, 1.0f);
        }
        boneOverridden[arm.hand] = true;

        if (arm.clavicle >= 0) {
            // Pull clavicle slightly toward solved shoulder root without collapsing it
            curWorld[arm.clavicle] = QuatMulTransform(
                dqUx, dqUy, dqUz, dqUw,
                m_bindWorld[arm.clavicle],
                {pRoot.x - (bindU.x - m_bindWorld[arm.clavicle].px),
                 pRoot.y - (bindU.y - m_bindWorld[arm.clavicle].py),
                 pRoot.z - (bindU.z - m_bindWorld[arm.clavicle].pz)});
            boneOverridden[arm.clavicle] = true;
        }
    };

    solveSide(m_left, leftHand, shoulderL, elbowPoleL);
    solveSide(m_right, rightHand, shoulderR, elbowPoleR);

    // Propagate all child bones (twist bones, wrists, fingers) cleanly in topological order
    for (size_t i = 0; i < n; ++i) {
        if (boneOverridden[i]) continue;
        const int p = m_parents[i];
        if (p >= 0 && static_cast<size_t>(p) < i) {
            CTransform local = m_localBind[i];
            const std::string& bname = m_boneNames[i];
            if (bname.rfind("finger_", 0) == 0 && bname.find("_meta_") == std::string::npos) {
                const bool isLeft = (bname.size() >= 2 && bname[bname.size() - 1] == 'L');
                const float curl = isLeft ? leftHand.fingerCurl : rightHand.fingerCurl;
                if (curl > 1e-4f) {
                    const float halfAng = (isLeft ? 1.0f : -1.0f) * curl * 0.58f;
                    const float sz = std::sin(halfAng);
                    const float cz = std::cos(halfAng);
                    const float nqx = local.qx * cz + local.qy * sz;
                    const float nqy = local.qy * cz - local.qx * sz;
                    const float nqz = local.qz * cz + local.qw * sz;
                    const float nqw = local.qw * cz - local.qz * sz;
                    local.qx = nqx; local.qy = nqy; local.qz = nqz; local.qw = nqw;
                }
            }
            CTransform::ConcatenateTransforms(curWorld[p], local, &curWorld[i]);
        }
    }

    // Compute final linear blend skinning palette: CurrentWorld[i] * InvBindWorld[i]
    for (size_t i = 0; i < n; ++i) {
        CTransform skin;
        CTransform::ConcatenateTransforms(curWorld[i], m_invBindWorld[i], &skin);
        outSkinMatrices[i] = skin.ToMatrix3x4();
    }
}

} // namespace cs2::client
