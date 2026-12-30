#pragma once

// ============================================================================
// Source 2 AnimGraph2 (CNm*) Clean-Room Evaluation Header
// Target Build: CS2 Build 27459479 (2026-12-16)
//
// Provenance (Zero-Hallucination / Verified Sources):
//   Schema metadata:  docs/api/v1/schemas/animationsystem.json (build_id: 27459479)
//                     sdk/generated/animationsystem.hpp
//   Track decoder:    animationsystem.dll @ 0x180398ca0 (CNmClip::DecodeTrackPose)
//   Decoder consts:   animationsystem.dll @ 0x180695fe4 (65535.0f)
//                     animationsystem.dll @ 0x180695ff0 (0x00007fff mask)
//                     animationsystem.dll @ 0x180696000 (4.3159689084859565e-05f = sqrt(2)/32767)
//                     animationsystem.dll @ 0x180696010 (-0.7071067690849304f = -1/sqrt(2))
//                     animationsystem.dll @ 0x180817060 (1.0f)
//
// Note on schema enum names in Build 27459479:
//   `NmPoseSpace_t` and `NmBlendSpace_t` are not defined as schema enums in
//   docs/api/v1/schemas/animationsystem.json; the verified schema enums are
//   `BoneTransformSpace_t`, `BoneMaskBlendSpace`, `NmPoseBlendMode_t`,
//   `NmRootMotionBlendMode_t`, `NmIKBlendMode_t`, and `NmEventConditionRules_t`.
// ============================================================================

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cs2::animationsystem::animgraph2 {

// ----------------------------------------------------------------------------
// Verified Build 27459479 Schema Enums (animationsystem.json)
// ----------------------------------------------------------------------------

enum class NmEventConditionRules_t : std::uint8_t {
    LimitSearchToSourceState = 0U,
    IgnoreInactiveEvents = 1U,
    PreferHighestWeight = 2U,
    PreferHighestProgress = 3U,
    OperatorOr = 4U,
    OperatorAnd = 5U,
    SearchOnlyGraphEvents = 6U,
    SearchOnlyAnimEvents = 7U,
    SearchBothGraphAndAnimEvents = 8U,
};
static_assert(sizeof(NmEventConditionRules_t) == 1U);

enum class NmPoseBlendMode_t : std::uint8_t {
    Overlay = 0U,
    Additive = 1U,
    ModelSpace = 2U,
};
static_assert(sizeof(NmPoseBlendMode_t) == 1U);

enum class NmRootMotionBlendMode_t : std::uint8_t {
    Blend = 0U,
    Additive = 1U,
    IgnoreSource = 2U,
    IgnoreTarget = 3U,
};
static_assert(sizeof(NmRootMotionBlendMode_t) == 1U);

enum class NmIKBlendMode_t : std::uint8_t {
    Effector = 0U,
    Pose = 1U,
};
static_assert(sizeof(NmIKBlendMode_t) == 1U);

enum class NmRootMotionSamplingMode_t : std::uint8_t {
    Delta = 0U,
    WorldSpace = 1U,
};
static_assert(sizeof(NmRootMotionSamplingMode_t) == 1U);

enum class BoneMaskBlendSpace : std::int32_t {
    BlendSpace_Parent = 0,
    BlendSpace_Model = 1,
    BlendSpace_Model_RotationOnly = 2,
    BlendSpace_Model_TranslationOnly = 3,
};
static_assert(sizeof(BoneMaskBlendSpace) == 4U);

enum class BoneTransformSpace_t : std::int32_t {
    BoneTransformSpace_Invalid = -1,
    BoneTransformSpace_Parent = 0,
    BoneTransformSpace_Model = 1,
    BoneTransformSpace_World = 2,
};
static_assert(sizeof(BoneTransformSpace_t) == 4U);

// ----------------------------------------------------------------------------
// Verified Build 27459479 Schema Layout Constants (animationsystem.json)
// ----------------------------------------------------------------------------

struct CNmSkeletonLayout {
    static constexpr std::size_t kSize = 256U;
    static constexpr std::size_t kAlign = 8U;
    static constexpr std::ptrdiff_t kOffset_m_ID = 0x00;
    static constexpr std::ptrdiff_t kOffset_m_boneIDs = 0x08;
    static constexpr std::ptrdiff_t kOffset_m_parentIndices = 0x18;
    static constexpr std::ptrdiff_t kOffset_m_parentSpaceReferencePose = 0x30;
    static constexpr std::ptrdiff_t kOffset_m_modelSpaceReferencePose = 0x48;
    static constexpr std::ptrdiff_t kOffset_m_numBonesToSampleAtLowLOD = 0x60;
    static constexpr std::ptrdiff_t kOffset_m_bIsPropSkeleton = 0x64;
    static constexpr std::ptrdiff_t kOffset_m_maskDefinitions = 0x88;
    static constexpr std::ptrdiff_t kOffset_m_secondarySkeletons = 0xA8;
    static constexpr std::ptrdiff_t kOffset_m_floatChannelSets = 0xB8;
    static constexpr std::ptrdiff_t kOffset_m_contactConfigs = 0xC8;
    static constexpr std::ptrdiff_t kOffset_m_gameplayRelevantBoneIndices = 0xE0;
    static constexpr std::ptrdiff_t kOffset_m_nSpecialDependencyHash = 0xF8;
};
static_assert(CNmSkeletonLayout::kSize == 0x100U);

struct CNmClipLayout {
    static constexpr std::size_t kSize = 512U;
    static constexpr std::size_t kAlign = 16U;
    static constexpr std::ptrdiff_t kOffset_m_skeleton = 0x00;
    static constexpr std::ptrdiff_t kOffset_m_nNumFrames = 0x08;
    static constexpr std::ptrdiff_t kOffset_m_flDuration = 0x0C;
    static constexpr std::ptrdiff_t kOffset_m_compressedPoseData = 0x10;
    static constexpr std::ptrdiff_t kOffset_m_trackCompressionSettings = 0x20;
    static constexpr std::ptrdiff_t kOffset_m_compressedPoseOffsets = 0x38;
    static constexpr std::ptrdiff_t kOffset_m_secondaryAnimations = 0x78;
    static constexpr std::ptrdiff_t kOffset_m_floatChannelData = 0x98;
    static constexpr std::ptrdiff_t kOffset_m_syncTrack = 0xC0;
    static constexpr std::ptrdiff_t kOffset_m_rootMotion = 0x170;
    static constexpr std::ptrdiff_t kOffset_m_bIsAdditive = 0x1C0;
    static constexpr std::ptrdiff_t kOffset_m_modelSpaceSamplingChain = 0x1C8;
    static constexpr std::ptrdiff_t kOffset_m_modelSpaceBoneSamplingIndices = 0x1E0;
};
static_assert(CNmClipLayout::kSize == 0x200U);

struct CNmRootMotionDataLayout {
    static constexpr std::size_t kSize = 80U;
    static constexpr std::size_t kAlign = 16U;
    static constexpr std::ptrdiff_t kOffset_m_transforms = 0x00;
    static constexpr std::ptrdiff_t kOffset_m_nNumFrames = 0x18;
    static constexpr std::ptrdiff_t kOffset_m_flAverageLinearVelocity = 0x1C;
    static constexpr std::ptrdiff_t kOffset_m_flAverageAngularVelocityRadians = 0x20;
    static constexpr std::ptrdiff_t kOffset_m_totalDelta = 0x30;
};
static_assert(CNmRootMotionDataLayout::kSize == 0x50U);

struct CNmPoseTaskLayout {
    static constexpr std::size_t kSize = 112U;
};
static_assert(CNmPoseTaskLayout::kSize == 0x70U);

struct CNmGraphInstanceLayout {
    static constexpr std::size_t kSize = 944U;
};
static_assert(CNmGraphInstanceLayout::kSize == 0x3B0U);

// ----------------------------------------------------------------------------
// Core Verified Binary Layouts
// ----------------------------------------------------------------------------

struct NmVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    constexpr NmVec3() noexcept = default;
    constexpr NmVec3(float x_, float y_, float z_) noexcept : x(x_), y(y_), z(z_) {}

    [[nodiscard]] constexpr NmVec3 operator+(const NmVec3& o) const noexcept {
        return {x + o.x, y + o.y, z + o.z};
    }
    [[nodiscard]] constexpr NmVec3 operator-(const NmVec3& o) const noexcept {
        return {x - o.x, y - o.y, z - o.z};
    }
    [[nodiscard]] constexpr NmVec3 operator*(float s) const noexcept {
        return {x * s, y * s, z * s};
    }
    [[nodiscard]] constexpr NmVec3 Cross(const NmVec3& o) const noexcept {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }
    [[nodiscard]] constexpr float Dot(const NmVec3& o) const noexcept {
        return x * o.x + y * o.y + z * o.z;
    }
    [[nodiscard]] static constexpr NmVec3 Lerp(const NmVec3& a, const NmVec3& b, float t) noexcept {
        return {
            a.x + (b.x - a.x) * t,
            a.y + (b.y - a.y) * t,
            a.z + (b.z - a.z) * t
        };
    }
};
static_assert(sizeof(NmVec3) == 12U);

struct alignas(16) NmQuat {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
    float w{1.0f};

    constexpr NmQuat() noexcept = default;
    constexpr NmQuat(float x_, float y_, float z_, float w_) noexcept : x(x_), y(y_), z(z_), w(w_) {}

    [[nodiscard]] static constexpr NmQuat Identity() noexcept { return {0.0f, 0.0f, 0.0f, 1.0f}; }

    [[nodiscard]] constexpr float Dot(const NmQuat& o) const noexcept {
        return x * o.x + y * o.y + z * o.z + w * o.w;
    }
    [[nodiscard]] constexpr float LengthSqr() const noexcept { return Dot(*this); }

    [[nodiscard]] float Length() const noexcept { return std::sqrt(LengthSqr()); }

    [[nodiscard]] constexpr NmQuat Conjugate() const noexcept { return {-x, -y, -z, w}; }

    [[nodiscard]] constexpr NmQuat operator-() const noexcept { return {-x, -y, -z, -w}; }

    [[nodiscard]] NmQuat Normalized() const noexcept {
        const float lenSq = LengthSqr();
        if (lenSq > 1e-12f) {
            const float inv = 1.0f / std::sqrt(lenSq);
            return {x * inv, y * inv, z * inv, w * inv};
        }
        return Identity();
    }

    // Hamilton product
    [[nodiscard]] constexpr NmQuat operator*(const NmQuat& o) const noexcept {
        return {
            w * o.x + x * o.w + y * o.z - z * o.y,
            w * o.y - x * o.z + y * o.w + z * o.x,
            w * o.z + x * o.y - y * o.x + z * o.w,
            w * o.w - x * o.x - y * o.y - z * o.z
        };
    }

    [[nodiscard]] constexpr NmVec3 RotateVector(const NmVec3& v) const noexcept {
        const NmVec3 qv{x, y, z};
        const NmVec3 t = qv.Cross(v) * 2.0f;
        return v + (t * w) + qv.Cross(t);
    }

    [[nodiscard]] static NmQuat FromAxisAngle(const NmVec3& axis, float angleRad) noexcept {
        const float half = angleRad * 0.5f;
        const float s = std::sin(half);
        const float c = std::cos(half);
        return NmQuat{axis.x * s, axis.y * s, axis.z * s, c}.Normalized();
    }

    [[nodiscard]] static NmQuat NLerp(const NmQuat& a, const NmQuat& b, float t, bool shortestArc = true) noexcept {
        NmQuat target = b;
        if (shortestArc && a.Dot(b) < 0.0f) {
            target = -b;
        }
        const NmQuat blended{
            a.x + (target.x - a.x) * t,
            a.y + (target.y - a.y) * t,
            a.z + (target.z - a.z) * t,
            a.w + (target.w - a.w) * t
        };
        return blended.Normalized();
    }

    [[nodiscard]] static NmQuat SLerp(const NmQuat& a, const NmQuat& b, float t, bool shortestArc = true) noexcept {
        NmQuat target = b;
        float cosTheta = a.Dot(b);
        if (shortestArc && cosTheta < 0.0f) {
            target = -b;
            cosTheta = -cosTheta;
        }
        cosTheta = std::clamp(cosTheta, -1.0f, 1.0f);
        if (cosTheta > 0.9995f) {
            return NLerp(a, target, t, false);
        }
        const float theta = std::acos(cosTheta);
        const float sinTheta = std::sin(theta);
        if (sinTheta <= 1e-6f) {
            return NLerp(a, target, t, false);
        }
        const float wA = std::sin((1.0f - t) * theta) / sinTheta;
        const float wB = std::sin(t * theta) / sinTheta;
        return NmQuat{
            a.x * wA + target.x * wB,
            a.y * wA + target.y * wB,
            a.z * wA + target.z * wB,
            a.w * wA + target.w * wB
        }.Normalized();
    }
};
static_assert(sizeof(NmQuat) == 16U);
static_assert(alignof(NmQuat) == 16U);

// Matches Source 2 CTransform layout directly verified in CNmClip::DecodeTrackPose
// (animationsystem.dll @ 0x180398e77..0x180398e7c):
//   +0x00: position (Vector, 12 bytes)
//   +0x0C: scale    (float,   4 bytes)
//   +0x10: rotation (Quat,   16 bytes)
struct alignas(16) NmTransform {
    NmVec3 position{0.0f, 0.0f, 0.0f}; // +0x00
    float scale{1.0f};                 // +0x0C
    NmQuat rotation{0.0f, 0.0f, 0.0f, 1.0f}; // +0x10

    [[nodiscard]] static constexpr NmTransform Identity() noexcept {
        return {};
    }

    // Concatenates childLocal into parentModel's coordinate space:
    //   out = parentModel * childLocal
    [[nodiscard]] static constexpr NmTransform Concatenate(
        const NmTransform& parentModel,
        const NmTransform& childLocal) noexcept
    {
        NmTransform out;
        out.position = parentModel.position + parentModel.rotation.RotateVector(childLocal.position * parentModel.scale);
        out.scale = parentModel.scale * childLocal.scale;
        out.rotation = parentModel.rotation * childLocal.rotation;
        return out;
    }

    [[nodiscard]] NmTransform Inverse() const noexcept {
        NmTransform inv;
        const float invScale = (std::fabs(scale) > 1e-6f) ? (1.0f / scale) : 1.0f;
        const NmQuat invRot = rotation.Conjugate().Normalized();
        inv.rotation = invRot;
        inv.scale = invScale;
        inv.position = invRot.RotateVector(position * (-invScale));
        return inv;
    }

    [[nodiscard]] static NmTransform Blend(
        const NmTransform& a,
        const NmTransform& b,
        float t,
        bool useSlerp = false) noexcept
    {
        NmTransform out;
        out.position = NmVec3::Lerp(a.position, b.position, t);
        out.scale = a.scale + (b.scale - a.scale) * t;
        out.rotation = useSlerp ? NmQuat::SLerp(a.rotation, b.rotation, t, true)
                                : NmQuat::NLerp(a.rotation, b.rotation, t, true);
        return out;
    }
};
static_assert(sizeof(NmTransform) == 32U);
static_assert(alignof(NmTransform) == 16U);
static_assert(offsetof(NmTransform, position) == 0x00U);
static_assert(offsetof(NmTransform, scale) == 0x0CU);
static_assert(offsetof(NmTransform, rotation) == 0x10U);

// Matches animationsystem.dll :: CNmBitFlags (size=4, align=4)
struct CNmBitFlags {
    std::uint32_t m_flags{0U};

    constexpr CNmBitFlags() noexcept = default;
    explicit constexpr CNmBitFlags(std::uint32_t flags) noexcept : m_flags(flags) {}

    [[nodiscard]] constexpr bool IsSet(std::uint8_t bit) const noexcept {
        return (bit < 32U) && ((m_flags & (1U << bit)) != 0U);
    }
    constexpr void Set(std::uint8_t bit) noexcept {
        if (bit < 32U) {
            m_flags |= (1U << bit);
        }
    }
    constexpr void Clear(std::uint8_t bit) noexcept {
        if (bit < 32U) {
            m_flags &= ~(1U << bit);
        }
    }
    constexpr void Toggle(std::uint8_t bit) noexcept {
        if (bit < 32U) {
            m_flags ^= (1U << bit);
        }
    }
    constexpr void ClearAll() noexcept { m_flags = 0U; }
    [[nodiscard]] constexpr bool IsAnySet(std::uint32_t mask) const noexcept {
        return (m_flags & mask) != 0U;
    }
    [[nodiscard]] constexpr bool AreAllSet(std::uint32_t mask) const noexcept {
        return (m_flags & mask) == mask;
    }
};
static_assert(sizeof(CNmBitFlags) == 4U);
static_assert(alignof(CNmBitFlags) == 4U);
static_assert(offsetof(CNmBitFlags, m_flags) == 0x00U);

// Matches animationsystem.dll :: NmCompressionSettings_t::QuantizationRange_t (size=8, align=4)
struct NmQuantizationRange {
    float m_flRangeStart{0.0f};  // +0x00
    float m_flRangeLength{0.0f}; // +0x04

    [[nodiscard]] constexpr float GetRangeEnd() const noexcept {
        return m_flRangeStart + m_flRangeLength;
    }
};
static_assert(sizeof(NmQuantizationRange) == 8U);
static_assert(alignof(NmQuantizationRange) == 4U);
static_assert(offsetof(NmQuantizationRange, m_flRangeStart) == 0x00U);
static_assert(offsetof(NmQuantizationRange, m_flRangeLength) == 0x04U);

// Matches animationsystem.dll :: NmCompressionSettings_t (size=80, align=16)
struct alignas(16) NmCompressionSettings {
    NmQuantizationRange m_translationRangeX{}; // +0x00
    NmQuantizationRange m_translationRangeY{}; // +0x08
    NmQuantizationRange m_translationRangeZ{}; // +0x10
    NmQuantizationRange m_scaleRange{};        // +0x18
    std::int32_t m_nTrackReadOffset{0};        // +0x20 (in uint16_t units)
    std::uint8_t m_pad24[0x0C]{};              // +0x24..+0x2F
    NmQuat m_constantRotation{};               // +0x30
    bool m_bIsRotationStatic{false};           // +0x40
    bool m_bIsTranslationStatic{false};        // +0x41
    bool m_bIsScaleStatic{false};              // +0x42
    std::uint8_t m_pad43[0x0D]{};              // +0x43..+0x4F
};
static_assert(sizeof(NmCompressionSettings) == 80U);
static_assert(alignof(NmCompressionSettings) == 16U);
static_assert(offsetof(NmCompressionSettings, m_translationRangeX) == 0x00U);
static_assert(offsetof(NmCompressionSettings, m_translationRangeY) == 0x08U);
static_assert(offsetof(NmCompressionSettings, m_translationRangeZ) == 0x10U);
static_assert(offsetof(NmCompressionSettings, m_scaleRange) == 0x18U);
static_assert(offsetof(NmCompressionSettings, m_nTrackReadOffset) == 0x20U);
static_assert(offsetof(NmCompressionSettings, m_constantRotation) == 0x30U);
static_assert(offsetof(NmCompressionSettings, m_bIsRotationStatic) == 0x40U);
static_assert(offsetof(NmCompressionSettings, m_bIsTranslationStatic) == 0x41U);
static_assert(offsetof(NmCompressionSettings, m_bIsScaleStatic) == 0x42U);

// Matches animationsystem.dll :: CNmClip::ModelSpaceSamplingChainLink_t (size=12, align=4)
struct NmModelSpaceSamplingChainLink {
    std::int32_t m_nBoneIdx{-1};            // +0x00
    std::int32_t m_nParentBoneIdx{-1};      // +0x04
    std::int32_t m_nParentChainLinkIdx{-1}; // +0x08
};
static_assert(sizeof(NmModelSpaceSamplingChainLink) == 12U);
static_assert(alignof(NmModelSpaceSamplingChainLink) == 4U);
static_assert(offsetof(NmModelSpaceSamplingChainLink, m_nBoneIdx) == 0x00U);
static_assert(offsetof(NmModelSpaceSamplingChainLink, m_nParentBoneIdx) == 0x04U);
static_assert(offsetof(NmModelSpaceSamplingChainLink, m_nParentChainLinkIdx) == 0x08U);

// ----------------------------------------------------------------------------
// Verified Track Quantization & CNmClip::DecodeTrackPose Helpers
// Provenance: animationsystem.dll @ 0x180398ca0 (Build 27459479)
// ----------------------------------------------------------------------------

inline constexpr float kU16Max = 65535.0f;                       // 0x180695fe4
inline constexpr std::uint16_t kQuat48MagMask = 0x7FFFU;         // 0x180695ff0
inline constexpr float kQuat48Scale = 4.3159689084859565e-05f;   // 0x180696000 (sqrt(2)/32767)
inline constexpr float kQuat48Bias = -0.7071067690849304f;       // 0x180696010 (-1/sqrt(2))

[[nodiscard]] constexpr float DecompressQuantizedChannel(
    std::uint16_t raw,
    const NmQuantizationRange& range) noexcept
{
    return (static_cast<float>(raw) / kU16Max) * range.m_flRangeLength + range.m_flRangeStart;
}

[[nodiscard]] constexpr std::uint16_t QuantizeChannel(
    float value,
    const NmQuantizationRange& range) noexcept
{
    if (range.m_flRangeLength <= 0.0f) {
        return 0U;
    }
    const float normalized = std::clamp((value - range.m_flRangeStart) / range.m_flRangeLength, 0.0f, 1.0f);
    return static_cast<std::uint16_t>(normalized * kU16Max + 0.5f);
}

// Reconstructs smallest-three 48-bit quaternion matching animationsystem.dll @ 0x180398cf8..0x180398d89.
[[nodiscard]] inline NmQuat DecodeQuaternion48(const std::uint16_t words[3]) noexcept {
    const float a = static_cast<float>(words[0] & kQuat48MagMask) * kQuat48Scale + kQuat48Bias;
    const float b = static_cast<float>(words[1] & kQuat48MagMask) * kQuat48Scale + kQuat48Bias;
    const float c = static_cast<float>(words[2] & kQuat48MagMask) * kQuat48Scale + kQuat48Bias;
    const float remSq = std::max(0.0f, 1.0f - (a * a + b * b + c * c));
    const float largest = std::sqrt(remSq);

    const bool bit0 = (words[0] & 0x8000U) != 0U; // test ax, ax / js
    const bool bit1 = (words[1] & 0x8000U) != 0U; // test cx, cx / js

    if (!bit0 && !bit1) {
        return {largest, a, b, c}; // shufps 0x93: X omitted
    }
    if (!bit0 && bit1) {
        return {a, largest, b, c}; // shufps 0x9c: Y omitted
    }
    if (bit0 && !bit1) {
        return {a, b, largest, c}; // shufps 0xb4: Z omitted
    }
    return {a, b, c, largest};     // W omitted
}

// Encodes a unit quaternion into the verified 48-bit smallest-three format.
inline void EncodeQuaternion48(const NmQuat& qIn, std::uint16_t outWords[3]) noexcept {
    const NmQuat q = qIn.Normalized();
    const std::array<float, 4> c{q.x, q.y, q.z, q.w};
    std::size_t maxIdx = 0U;
    float maxAbs = std::fabs(c[0]);
    for (std::size_t i = 1U; i < 4U; ++i) {
        const float a = std::fabs(c[i]);
        if (a > maxAbs) {
            maxAbs = a;
            maxIdx = i;
        }
    }
    const float sign = (c[maxIdx] < 0.0f) ? -1.0f : 1.0f;
    float kept[3]{};
    std::size_t k = 0U;
    for (std::size_t i = 0U; i < 4U; ++i) {
        if (i != maxIdx) {
            kept[k++] = c[i] * sign;
        }
    }
    for (std::size_t i = 0U; i < 3U; ++i) {
        const float u = std::clamp((kept[i] - kQuat48Bias) / kQuat48Scale, 0.0f, 32767.0f);
        outWords[i] = static_cast<std::uint16_t>(u + 0.5f) & kQuat48MagMask;
    }
    if ((maxIdx & 2U) != 0U) {
        outWords[0] |= 0x8000U;
    }
    if ((maxIdx & 1U) != 0U) {
        outWords[1] |= 0x8000U;
    }
}

// Clean-room reconstruction of CNmClip::DecodeTrackPose (animationsystem.dll @ 0x180398ca0).
// `framePoseOffsetU16` is m_compressedPoseOffsets[frame] (indexed in uint16_t elements,
// matching `lea rdx, [rdx + rcx*2]` at 0x180398ce8).
[[nodiscard]] inline NmTransform DecodeTrackPose(
    const NmCompressionSettings& settings,
    const std::uint16_t* poseWords,
    std::uint32_t framePoseOffsetU16) noexcept
{
    const std::uint16_t* ptr = poseWords + static_cast<std::size_t>(framePoseOffsetU16) +
                               static_cast<std::size_t>(settings.m_nTrackReadOffset);

    NmTransform out;
    if (settings.m_bIsRotationStatic) {
        out.rotation = settings.m_constantRotation;
    } else {
        out.rotation = DecodeQuaternion48(ptr);
        ptr += 3;
    }

    if (settings.m_bIsTranslationStatic) {
        out.position = {
            settings.m_translationRangeX.m_flRangeStart,
            settings.m_translationRangeY.m_flRangeStart,
            settings.m_translationRangeZ.m_flRangeStart
        };
    } else {
        out.position = {
            DecompressQuantizedChannel(ptr[0], settings.m_translationRangeX),
            DecompressQuantizedChannel(ptr[1], settings.m_translationRangeY),
            DecompressQuantizedChannel(ptr[2], settings.m_translationRangeZ)
        };
        ptr += 3;
    }

    if (settings.m_bIsScaleStatic) {
        out.scale = settings.m_scaleRange.m_flRangeStart;
    } else {
        out.scale = DecompressQuantizedChannel(ptr[0], settings.m_scaleRange);
    }

    return out;
}

// ----------------------------------------------------------------------------
// CNmClip Frame Sampling Helper
// ----------------------------------------------------------------------------

struct CNmClipSampleInfo {
    std::uint32_t frame0{0U};
    std::uint32_t frame1{0U};
    float alpha{0.0f};
    float clampedTime{0.0f};
    float normalizedTime{0.0f};
};

[[nodiscard]] inline CNmClipSampleInfo ComputeClipSample(
    float timeSeconds,
    float durationSeconds,
    std::uint32_t numFrames) noexcept
{
    CNmClipSampleInfo info;
    if (numFrames <= 1U || durationSeconds <= 0.0f) {
        info.clampedTime = (durationSeconds > 0.0f) ? std::clamp(timeSeconds, 0.0f, durationSeconds) : 0.0f;
        return info;
    }

    info.clampedTime = std::clamp(timeSeconds, 0.0f, durationSeconds);
    info.normalizedTime = info.clampedTime / durationSeconds;

    const float maxFrame = static_cast<float>(numFrames - 1U);
    const float framePos = info.normalizedTime * maxFrame;
    const auto f0 = static_cast<std::uint32_t>(std::floor(framePos));

    info.frame0 = std::min(f0, numFrames - 1U);
    info.frame1 = std::min(info.frame0 + 1U, numFrames - 1U);
    info.alpha = std::clamp(framePos - static_cast<float>(info.frame0), 0.0f, 1.0f);
    return info;
}

// ----------------------------------------------------------------------------
// CNmSkeleton Hierarchy Helpers
// ----------------------------------------------------------------------------

class CNmSkeletonData {
public:
    std::vector<std::int32_t> parentIndices;
    std::vector<NmTransform> parentSpaceRefPose;
    std::vector<NmTransform> modelSpaceRefPose;

    [[nodiscard]] std::size_t GetNumBones() const noexcept {
        return parentIndices.size();
    }

    [[nodiscard]] bool IsValidBoneIndex(std::int32_t boneIdx) const noexcept {
        return boneIdx >= 0 && static_cast<std::size_t>(boneIdx) < parentIndices.size();
    }

    [[nodiscard]] std::int32_t GetParentIndex(std::int32_t boneIdx) const noexcept {
        if (!IsValidBoneIndex(boneIdx)) {
            return -1;
        }
        return parentIndices[static_cast<std::size_t>(boneIdx)];
    }

    // Verifies topological ordering invariant: every parent index is -1 or strictly < boneIdx.
    [[nodiscard]] bool IsTopologicallySorted() const noexcept {
        for (std::size_t i = 0U; i < parentIndices.size(); ++i) {
            const std::int32_t p = parentIndices[i];
            if (p != -1 && (p < 0 || static_cast<std::size_t>(p) >= i)) {
                return false;
            }
        }
        return true;
    }

    // Concatenates parentSpaceRefPose -> modelSpaceRefPose in topological order.
    bool ComputeModelSpaceReferencePose() {
        const std::size_t count = parentIndices.size();
        if (parentSpaceRefPose.size() != count || !IsTopologicallySorted()) {
            return false;
        }
        modelSpaceRefPose.resize(count);
        for (std::size_t i = 0U; i < count; ++i) {
            const std::int32_t p = parentIndices[i];
            if (p < 0) {
                modelSpaceRefPose[i] = parentSpaceRefPose[i];
            } else {
                modelSpaceRefPose[i] = NmTransform::Concatenate(
                    modelSpaceRefPose[static_cast<std::size_t>(p)],
                    parentSpaceRefPose[i]);
            }
        }
        return true;
    }
};

// ----------------------------------------------------------------------------
// CNmPoseBuffer (Local-Space <-> Model-Space FK + Mask BitFlags)
// ----------------------------------------------------------------------------

class CNmPoseBuffer {
public:
    std::vector<NmTransform> transforms;
    BoneTransformSpace_t space{BoneTransformSpace_t::BoneTransformSpace_Parent};
    CNmBitFlags flags{};

    explicit CNmPoseBuffer(std::size_t boneCount = 0U,
                           BoneTransformSpace_t initialSpace = BoneTransformSpace_t::BoneTransformSpace_Parent)
        : transforms(boneCount, NmTransform::Identity()), space(initialSpace) {}

    void ResetToReferencePose(const CNmSkeletonData& skeleton, bool modelSpace = false) {
        if (modelSpace && skeleton.modelSpaceRefPose.size() == skeleton.GetNumBones()) {
            transforms = skeleton.modelSpaceRefPose;
            space = BoneTransformSpace_t::BoneTransformSpace_Model;
        } else {
            transforms = skeleton.parentSpaceRefPose;
            space = BoneTransformSpace_t::BoneTransformSpace_Parent;
        }
    }

    bool ConvertLocalToModelSpace(const CNmSkeletonData& skeleton) {
        if (space == BoneTransformSpace_t::BoneTransformSpace_Model) {
            return true;
        }
        if (space != BoneTransformSpace_t::BoneTransformSpace_Parent ||
            transforms.size() != skeleton.GetNumBones() ||
            !skeleton.IsTopologicallySorted()) {
            return false;
        }
        for (std::size_t i = 0U; i < transforms.size(); ++i) {
            const std::int32_t p = skeleton.parentIndices[i];
            if (p >= 0) {
                transforms[i] = NmTransform::Concatenate(
                    transforms[static_cast<std::size_t>(p)],
                    transforms[i]);
            }
        }
        space = BoneTransformSpace_t::BoneTransformSpace_Model;
        return true;
    }

    bool ConvertModelToLocalSpace(const CNmSkeletonData& skeleton) {
        if (space == BoneTransformSpace_t::BoneTransformSpace_Parent) {
            return true;
        }
        if (space != BoneTransformSpace_t::BoneTransformSpace_Model ||
            transforms.size() != skeleton.GetNumBones() ||
            !skeleton.IsTopologicallySorted()) {
            return false;
        }
        // Reverse topological traversal so parent transforms stay in model space while children convert.
        for (std::size_t idx = transforms.size(); idx > 0U; --idx) {
            const std::size_t i = idx - 1U;
            const std::int32_t p = skeleton.parentIndices[i];
            if (p >= 0) {
                const NmTransform invParent = transforms[static_cast<std::size_t>(p)].Inverse();
                transforms[i] = NmTransform::Concatenate(invParent, transforms[i]);
            }
        }
        space = BoneTransformSpace_t::BoneTransformSpace_Parent;
        return true;
    }

    bool BlendWith(const CNmPoseBuffer& target, float weight, bool useSlerp = false) {
        if (transforms.size() != target.transforms.size() || space != target.space) {
            return false;
        }
        const float w = std::clamp(weight, 0.0f, 1.0f);
        for (std::size_t i = 0U; i < transforms.size(); ++i) {
            transforms[i] = NmTransform::Blend(transforms[i], target.transforms[i], w, useSlerp);
        }
        return true;
    }
};

} // namespace cs2::animationsystem::animgraph2
