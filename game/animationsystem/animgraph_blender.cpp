#include "animgraph_blender.h"
#include <cmath>
#include <algorithm>
#include <cassert>
#include <cstring>

namespace cs2::animationsystem {

Quaternion Quaternion::FromAngleAxis(const Vector3& axis, float angleRad) noexcept {
    // Reconstructed from animationsystem.dll @ FUN_18038dcc0
    float lenSqr = axis.LengthSqr();
    if (lenSqr < 1e-6f || std::abs(angleRad) < 1e-6f) {
        return {0.0f, 0.0f, 0.0f, 1.0f}; // Identity
    }

    float halfAngle = angleRad * 0.5f;
    float sinHalf = std::sin(halfAngle);
    float cosHalf = std::cos(halfAngle);

    Vector3 normAxis = axis.Normalized();
    return {
        normAxis.x * sinHalf,
        normAxis.y * sinHalf,
        normAxis.z * sinHalf,
        cosHalf
    };
}

Quaternion Quaternion::Nlerp(
    const Quaternion& q1,
    const Quaternion& q2,
    float t,
    bool shortestArc) noexcept {

    float dot = q1.Dot(q2);
    Quaternion targetQ = q2;

    // Shortest-arc check: if dot < 0, invert target to prevent 360-degree spins
    if (shortestArc && dot < 0.0f) {
        targetQ = -q2;
    }

    float invT = 1.0f - t;
    Quaternion result{
        q1.x * invT + targetQ.x * t,
        q1.y * invT + targetQ.y * t,
        q1.z * invT + targetQ.z * t,
        q1.w * invT + targetQ.w * t
    };

    return result.Normalized();
}

Quaternion Quaternion::Slerp(
    const Quaternion& q1,
    const Quaternion& q2,
    float t,
    bool shortestArc) noexcept {

    // Reconstructed from animationsystem.dll @ 0x1804721a0 / 0x180472ba1
    float dot = q1.Dot(q2);
    Quaternion targetQ = q2;

    // Shortest-arc check
    if (shortestArc && dot < 0.0f) {
        targetQ = -q2;
        dot = -dot;
    }

    // If quaternions are extremely close, fall back to Nlerp to prevent division by zero in sin(theta)
    if (dot > 0.9995f) {
        return Nlerp(q1, targetQ, t, false);
    }

    dot = std::clamp(dot, -1.0f, 1.0f);
    float theta = std::acos(dot);
    float sinTheta = std::sin(theta);

    if (sinTheta < 1e-6f) {
        return Nlerp(q1, targetQ, t, false);
    }

    float w1 = std::sin((1.0f - t) * theta) / sinTheta;
    float w2 = std::sin(t * theta) / sinTheta;

    return {
        q1.x * w1 + targetQ.x * w2,
        q1.y * w1 + targetQ.y * w2,
        q1.z * w1 + targetQ.z * w2,
        q1.w * w1 + targetQ.w * w2
    };
}

BoneTransform BoneTransform::Lerp(
    const BoneTransform& a,
    const BoneTransform& b,
    float t,
    bool useSlerp) noexcept {

    BoneTransform res;
    float invT = 1.0f - t;

    // Translation LERP
    res.translation = a.translation * invT + b.translation * t;

    // Rotation shortest-arc SLERP or NLERP
    if (useSlerp) {
        res.rotation = Quaternion::Slerp(a.rotation, b.rotation, t, true);
    } else {
        res.rotation = Quaternion::Nlerp(a.rotation, b.rotation, t, true);
    }

    // Scale LERP
    res.scale = a.scale * invT + b.scale * t;
    return res;
}

void CStateMachineUpdateNode::StartTransition(
    int targetStateID,
    float startTime,
    float duration,
    TransitionBlendType blendType) noexcept {

    m_nTargetStateID = targetStateID;
    m_flTransitionStartTime = startTime;
    m_flTransitionDuration = std::max(duration, 1e-4f);
    m_bIsTransitioning = true;
    m_eBlendType = blendType;
}

float CStateMachineUpdateNode::EvaluateTransitionProgress(float currentTime) const noexcept {
    // Reconstructed from animationsystem.dll @ FUN_180361670
    if (!m_bIsTransitioning || m_flTransitionDuration <= 0.0f) {
        return 1.0f;
    }

    float elapsed = currentTime - m_flTransitionStartTime;
    if (elapsed <= 0.0f) {
        return 0.0f;
    }

    float progress = elapsed / m_flTransitionDuration;
    return std::clamp(progress, 0.0f, 1.0f);
}

float CStateMachineUpdateNode::EvaluateCrossfadeWeight(float currentTime) const noexcept {
    float t = EvaluateTransitionProgress(currentTime);

    switch (m_eBlendType) {
        case TransitionBlendType::Linear:
            return TransitionBlendMath::Linear(t);
        case TransitionBlendType::HermiteSmoothStep:
        default:
            return TransitionBlendMath::HermiteSmoothStep(t);
    }
}

void CStateMachineUpdateNode::Update(const CAnimUpdateContext& context) noexcept {
    // Reconstructed from animationsystem.dll @ FUN_1802c82c0
    if (!m_bIsTransitioning) {
        return;
    }

    float progress = EvaluateTransitionProgress(context.m_flCurrentTime);
    if (progress >= 1.0f) {
        // Transition complete: commit target state
        m_nCurrentStateID = m_nTargetStateID;
        m_nTargetStateID = -1;
        m_bIsTransitioning = false;
        m_flTransitionStartTime = 0.0f;
        m_flTransitionDuration = 0.0f;
    }
}

std::pair<CBlendUpdateNode::ChildWeight, CBlendUpdateNode::ChildWeight>
CBlendUpdateNode::ComputeBlendWeights(float blendValue, int numChildren) noexcept {
    // Reconstructed from animationsystem.dll @ FUN_1802d7a80
    ChildWeight first{-1, 0.0f};
    ChildWeight second{-1, 0.0f};

    if (numChildren <= 0) {
        return {first, second};
    }
    if (numChildren == 1) {
        first = {0, 1.0f};
        return {first, second};
    }

    float clampedVal = std::clamp(blendValue, 0.0f, static_cast<float>(numChildren - 1));
    float baseIndexF = std::floor(clampedVal);
    int baseIndex = static_cast<int>(baseIndexF);

    if (baseIndex >= numChildren - 1) {
        first = {numChildren - 1, 1.0f};
        return {first, second};
    }

    float frac = clampedVal - baseIndexF; // In [0, 1]
    float weightA = 1.0f - frac;
    float weightB = frac;

    first = {baseIndex, weightA};
    second = {baseIndex + 1, weightB};

    return {first, second};
}

void CBlendUpdateNode::BlendPose(
    const std::vector<BoneTransform>& poseA,
    const std::vector<BoneTransform>& poseB,
    float weight,
    std::vector<BoneTransform>& outPose,
    bool useSlerp) noexcept {

    size_t count = std::min(poseA.size(), poseB.size());
    outPose.resize(count);

    float clampedWeight = std::clamp(weight, 0.0f, 1.0f);

    for (size_t i = 0; i < count; ++i) {
        outPose[i] = BoneTransform::Lerp(poseA[i], poseB[i], clampedWeight, useSlerp);
    }
}

Quaternion DecodeQuaternion48(const uint16_t w[3]) noexcept {
    // Reconstructed from animationsystem.dll @ Quaternion48_DecodeBatch (0x180496140)
    // and CCompressedAnimQuaternion::Encode (0x18047ce90):
    // 15-bit magnitude centered at 16384 (0x4000), scale = 1.0f / 23168.0f.
    constexpr float kScale = 1.0f / 23168.0f;
    constexpr int kBias = 16384;

    const float a = static_cast<float>(static_cast<int>(w[0] & 0x7FFFu) - kBias) * kScale;
    const float b = static_cast<float>(static_cast<int>(w[1] & 0x7FFFu) - kBias) * kScale;
    const float c = static_cast<float>(static_cast<int>(w[2] & 0x7FFFu) - kBias) * kScale;

    float dSq = 1.0f - (a * a + b * b + c * c);
    float d = (dSq > 0.0f) ? std::sqrt(dSq) : 0.0f;
    if ((w[2] & 0x8000u) != 0) {
        d = -d;
    }

    Quaternion q{a, b, c, d};
    if ((w[0] & 0x8000u) != 0) {
        // Permute (2, 3, 0, 1)
        q = {q.z, q.w, q.x, q.y};
    }
    if ((w[1] & 0x8000u) != 0) {
        // Permute (3, 0, 1, 2)
        q = {q.w, q.x, q.y, q.z};
    }
    return q.Normalized();
}

float DecodeFloat16(uint16_t h) noexcept {
    // Reconstructed from animationsystem.dll @ Float16_DecodeVector3Batch (0x180495e80)
    const uint32_t sign = static_cast<uint32_t>(h & 0x8000u) << 16;
    const uint32_t exp = (h >> 10) & 0x1Fu;
    const uint32_t mant = h & 0x03FFu;

    uint32_t bits = 0;
    if (exp == 0) {
        if (mant == 0) {
            bits = sign;
        } else {
            // Subnormal half-float
            float f = static_cast<float>(mant) / 1024.0f * (1.0f / 16384.0f);
            return sign ? -f : f;
        }
    } else if (exp == 0x1Fu) {
        bits = sign | 0x7F800000u | (mant << 13);
    } else {
        bits = sign | ((exp + 112u) << 23) | (mant << 13);
    }

    float out = 0.0f;
    std::memcpy(&out, &bits, sizeof(out));
    return out;
}

Vector3 DecodeFloat16Vector3(const uint16_t w[3]) noexcept {
    return {DecodeFloat16(w[0]), DecodeFloat16(w[1]), DecodeFloat16(w[2])};
}

int CCompressedAnimQuaternion::Decode(
    const uint8_t* buf,
    size_t bufSize,
    int frame,
    std::vector<uint16_t>& outBoneIds,
    std::vector<Quaternion>& outQuats) noexcept {

    // Reconstructed from animationsystem.dll @ CCompressedAnimQuaternion::Decode (0x18047d160)
    if (!buf || bufSize < 8 || frame < 0) return 0;
    uint16_t numElements = 0;
    std::memcpy(&numElements, buf + 4, 2);
    if (numElements == 0) return 0;

    const size_t boneTableBytes = static_cast<size_t>(numElements) * 2;
    const size_t frameStride = static_cast<size_t>(numElements) * 6;
    const size_t frameOffset = 8 + boneTableBytes + static_cast<size_t>(frame) * frameStride;
    if (frameOffset + frameStride > bufSize) return 0;

    outBoneIds.resize(numElements);
    outQuats.resize(numElements);
    std::memcpy(outBoneIds.data(), buf + 8, boneTableBytes);

    for (uint16_t i = 0; i < numElements; ++i) {
        uint16_t w[3]{};
        std::memcpy(w, buf + frameOffset + static_cast<size_t>(i) * 6, 6);
        outQuats[i] = DecodeQuaternion48(w);
    }
    return static_cast<int>(numElements);
}

int CCompressedAnimVector3::Decode(
    const uint8_t* buf,
    size_t bufSize,
    int frame,
    std::vector<uint16_t>& outBoneIds,
    std::vector<Vector3>& outVecs) noexcept {

    // Reconstructed from animationsystem.dll @ CCompressedAnimVector3::Decode (0x18047ba10)
    if (!buf || bufSize < 8 || frame < 0) return 0;
    uint16_t numElements = 0;
    std::memcpy(&numElements, buf + 4, 2);
    if (numElements == 0) return 0;

    const size_t boneTableBytes = static_cast<size_t>(numElements) * 2;
    const size_t frameStride = static_cast<size_t>(numElements) * 6;
    const size_t frameOffset = 8 + boneTableBytes + static_cast<size_t>(frame) * frameStride;
    if (frameOffset + frameStride > bufSize) return 0;

    outBoneIds.resize(numElements);
    outVecs.resize(numElements);
    std::memcpy(outBoneIds.data(), buf + 8, boneTableBytes);

    for (uint16_t i = 0; i < numElements; ++i) {
        uint16_t w[3]{};
        std::memcpy(w, buf + frameOffset + static_cast<size_t>(i) * 6, 6);
        outVecs[i] = DecodeFloat16Vector3(w);
    }
    return static_cast<int>(numElements);
}

BoneTransform CNmClipData::DecodeTrackPose(size_t trackIdx, uint32_t frame) const noexcept {
    // Reconstructed from animationsystem.dll @ CNmClip::DecodeTrackPose (0x180398ca0)
    BoneTransform out{};
    if (m_nNumFrames == 0 || trackIdx >= m_trackCompressionSettings.size()) {
        return out;
    }
    const uint32_t clampedFrame = std::min(frame, m_nNumFrames - 1);
    const auto& s = m_trackCompressionSettings[trackIdx];
    const uint32_t frameOff = (clampedFrame < m_compressedPoseOffsets.size())
        ? static_cast<uint32_t>(m_compressedPoseOffsets[clampedFrame])
        : 0u;
    size_t idx = static_cast<size_t>(frameOff) + static_cast<size_t>(s.m_nTrackReadOffset);

    if (s.m_bIsRotationStatic) {
        out.rotation = s.m_constantRotation.Normalized();
    } else if (idx + 3 <= m_compressedPoseData.size()) {
        constexpr float kScale = 4.315969e-05f; // sqrt(2) / 32767
        constexpr float kBias  = -0.70710677f;  // -sqrt(2) / 2
        const uint16_t w0 = m_compressedPoseData[idx++];
        const uint16_t w1 = m_compressedPoseData[idx++];
        const uint16_t w2 = m_compressedPoseData[idx++];

        const float a = static_cast<float>(w0 & 0x7FFFu) * kScale + kBias;
        const float b = static_cast<float>(w1 & 0x7FFFu) * kScale + kBias;
        const float c = static_cast<float>(w2 & 0x7FFFu) * kScale + kBias;
        const float dSq = 1.0f - (a * a + b * b + c * c);
        const float d = (dSq > 0.0f) ? std::sqrt(dSq) : 0.0f;

        if (static_cast<int16_t>(w0) < 0) {
            if (static_cast<int16_t>(w1) >= 0) {
                out.rotation = {a, b, d, c};
            } else {
                out.rotation = {a, b, c, d};
            }
        } else if (static_cast<int16_t>(w1) < 0) {
            out.rotation = {a, d, b, c};
        } else {
            out.rotation = {d, a, b, c};
        }
        out.rotation = out.rotation.Normalized();
    }

    if (s.m_bIsTranslationStatic) {
        out.translation = {
            s.m_translationRangeX.m_flRangeStart,
            s.m_translationRangeY.m_flRangeStart,
            s.m_translationRangeZ.m_flRangeStart
        };
    } else if (idx + 3 <= m_compressedPoseData.size()) {
        const float tx = static_cast<float>(m_compressedPoseData[idx++]) / 65535.0f;
        const float ty = static_cast<float>(m_compressedPoseData[idx++]) / 65535.0f;
        const float tz = static_cast<float>(m_compressedPoseData[idx++]) / 65535.0f;
        out.translation = {
            tx * s.m_translationRangeX.m_flRangeLength + s.m_translationRangeX.m_flRangeStart,
            ty * s.m_translationRangeY.m_flRangeLength + s.m_translationRangeY.m_flRangeStart,
            tz * s.m_translationRangeZ.m_flRangeLength + s.m_translationRangeZ.m_flRangeStart
        };
    }

    if (s.m_bIsScaleStatic) {
        out.scale = s.m_scaleRange.m_flRangeStart;
    } else if (idx + 1 <= m_compressedPoseData.size()) {
        const float ts = static_cast<float>(m_compressedPoseData[idx++]) / 65535.0f;
        out.scale = ts * s.m_scaleRange.m_flRangeLength + s.m_scaleRange.m_flRangeStart;
    }

    return out;
}

void CNmClipData::SamplePose(float timeSec, bool loop, std::vector<BoneTransform>& outLocalPose) const noexcept {
    const size_t nTracks = m_trackCompressionSettings.size();
    outLocalPose.resize(nTracks);
    if (m_nNumFrames == 0 || nTracks == 0) return;

    if (m_nNumFrames == 1 || m_flDuration <= 1e-6f) {
        for (size_t i = 0; i < nTracks; ++i) {
            outLocalPose[i] = DecodeTrackPose(i, 0);
        }
        return;
    }

    float t = timeSec / m_flDuration;
    if (loop) {
        t = t - std::floor(t);
    } else {
        t = std::clamp(t, 0.0f, 1.0f);
    }
    const float frameF = t * static_cast<float>(m_nNumFrames - 1);
    const uint32_t f0 = static_cast<uint32_t>(frameF);
    const uint32_t f1 = std::min(f0 + 1, m_nNumFrames - 1);
    const float frac = frameF - static_cast<float>(f0);

    for (size_t i = 0; i < nTracks; ++i) {
        const BoneTransform a = DecodeTrackPose(i, f0);
        if (f0 == f1 || frac < 1e-5f) {
            outLocalPose[i] = a;
        } else {
            const BoneTransform b = DecodeTrackPose(i, f1);
            outLocalPose[i] = BoneTransform::Lerp(a, b, frac, false);
        }
    }
}

void CNmClipData::EvaluateModelSpacePose(
    float timeSec,
    bool loop,
    const std::vector<int32_t>& parentIndices,
    std::vector<BoneTransform>& outModelPose) const noexcept {

    std::vector<BoneTransform> localPose;
    SamplePose(timeSec, loop, localPose);
    const size_t n = std::min(localPose.size(), parentIndices.size());
    outModelPose.resize(n);
    if (n == 0) return;

    std::vector<uint8_t> done(n, 0);
    auto concatBone = [](const BoneTransform& parent, const BoneTransform& child) -> BoneTransform {
        BoneTransform res;
        res.rotation = (parent.rotation * child.rotation).Normalized();
        const Vector3 rotated = parent.rotation.RotateVector(child.translation);
        res.translation = {
            parent.translation.x + parent.scale * rotated.x,
            parent.translation.y + parent.scale * rotated.y,
            parent.translation.z + parent.scale * rotated.z
        };
        res.scale = parent.scale * child.scale;
        return res;
    };

    for (size_t pass = 0; pass < n; ++pass) {
        bool anyProgress = false;
        for (size_t i = 0; i < n; ++i) {
            if (done[i]) continue;
            const int32_t p = parentIndices[i];
            if (p < 0 || static_cast<size_t>(p) >= n) {
                outModelPose[i] = localPose[i];
                done[i] = 1;
                anyProgress = true;
            } else if (done[static_cast<size_t>(p)]) {
                outModelPose[i] = concatBone(outModelPose[static_cast<size_t>(p)], localPose[i]);
                done[i] = 1;
                anyProgress = true;
            }
        }
        if (!anyProgress) break;
    }
}

} // namespace cs2::animationsystem
