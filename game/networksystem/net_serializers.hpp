#ifndef CS2_NET_SERIALIZERS_HPP
#define CS2_NET_SERIALIZERS_HPP

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace cs2::networksystem::serializers {

// ============================================================================
// Provenance: CS2 Build 27459479
//   client.dll @ 0x180305d40 (SetQuantize)
//   server.dll @ 0x1802190b0 (SetQuantize)
// ============================================================================
struct NetworkFieldQuantizeParams {
    int32_t  bitCount{0};      // +0x0f0
    uint32_t encodeFlags{0};   // +0x0f4
    float    lowValue{0.0f};   // +0x0fc
    float    highValue{0.0f};  // +0x100
    bool     bQuantized{false}; // +0x108
};

// ============================================================================
// Tick-to-time conversion used by animTimeSerializer and simulationTimeSerializer
//   client.dll @ 0x180230150 (animTimeSerializer Decode)
//   client.dll @ 0x180230210 (simulationTimeSerializer Decode)
//   server.dll @ 0x1803ed170 (animTimeSerializer Decode)
//   server.dll @ 0x1803ed230 (simulationTimeSerializer Decode)
// Exact constant from binary: 0.015625f (1.0f / 64.0f)
// ============================================================================
inline constexpr float kTickIntervalSeconds = 0.015625f;

[[nodiscard]] constexpr float DecodeTickTime(uint64_t rawTick) noexcept {
    return static_cast<float>(rawTick) * kTickIntervalSeconds;
}

// ============================================================================
// minusone field serializer decode
//   client.dll @ 0x1802301e0
//   server.dll @ 0x1803ed200
// Maps unsigned wire integer 0..N to signed -1..N-1 (m_hSequence, m_iClip1/2)
// ============================================================================
[[nodiscard]] constexpr int32_t DecodeMinusOne(uint32_t wireValue) noexcept {
    return static_cast<int32_t>(wireValue) - 1;
}

// ============================================================================
// Angle wrapping & normalization
//   networksystem.dll @ 0x1800d7500 (NormalizeAnglePositive)
//   networksystem.dll @ 0x1800dbd10 (qangle_precise Encode inner wrap)
// Literal constants verified in .rdata:
//   0x18023a058: 0.0027777778450399637f (1.0f / 360.0f)
//   0x18023a070: 0.5f
//   0x18023a114: 180.0f
//   0x18023a11c: 360.0f
// ============================================================================
inline constexpr float kInv360 = 0.0027777778450399637f;

[[nodiscard]] inline float WrapAngleSigned180(float angle) noexcept {
    if (angle < -180.0f || angle > 180.0f) {
        angle -= std::floor(angle * kInv360 + 0.5f) * 360.0f;
        angle = std::clamp(angle, -180.0f, 180.0f);
    }
    return angle;
}

[[nodiscard]] inline float NormalizeAnglePositive360(float angle) noexcept {
    angle = WrapAngleSigned180(angle);
    if (angle < 0.0f) {
        angle += 360.0f;
    }
    return angle;
}

// ============================================================================
// qangle_precise component presence & quantization
//   networksystem.dll @ 0x1800dbd10 (Encode)
//   networksystem.dll @ 0x1800dc1d0 (Decode)
// Runtime struct offsets read by Encode:
//   +0x2c: int32_t m_nBits
//   +0x34: float   m_flZeroThreshold
//   +0x38: double  m_flEncodeScale
// ============================================================================
[[nodiscard]] constexpr bool IsQAnglePreciseComponentPresent(
    float angle,
    float zeroThreshold) noexcept {
    return angle >= zeroThreshold || angle <= -zeroThreshold;
}

[[nodiscard]] inline uint64_t QuantizeQAnglePreciseComponent(
    float angle,
    double encodeScale) noexcept {
    const float wrapped = WrapAngleSigned180(angle);
    const double shifted = static_cast<double>(wrapped + 180.0f);
    return static_cast<uint64_t>(shifted * encodeScale + 0.5);
}

// ============================================================================
// normal decoder Z reconstruction
//   networksystem.dll @ 0x1800d9fd0 (Decode)
// Reconstructs unit-sphere Z component from decoded X, Y and signZ bit.
// ============================================================================
[[nodiscard]] inline float ReconstructNormalZ(float x, float y, bool signZ) noexcept {
    const float xyLenSq = x * x + y * y;
    float z = (xyLenSq < 1.0f) ? std::sqrt(1.0f - xyLenSq) : 0.0f;
    return signZ ? -z : z;
}

// ============================================================================
// Static descriptor VA references in networksystem.dll (Build 27459479)
// ============================================================================
namespace va {
inline constexpr uint64_t kFixed8NameSlot         = 0x18026ef00ULL;
inline constexpr uint64_t kFixed32NameSlot        = 0x18026ef80ULL;
inline constexpr uint64_t kFixed64NameSlot        = 0x18026f000ULL;
inline constexpr uint64_t kNormalNameSlot         = 0x18026f300ULL;
inline constexpr uint64_t kCoordNameSlot          = 0x18026f380ULL;
inline constexpr uint64_t kCoordIntegralNameSlot  = 0x18026f400ULL;
inline constexpr uint64_t kQAnglePitchYawNameSlot = 0x18026f480ULL;
inline constexpr uint64_t kQAnglePreciseNameSlot  = 0x18026f500ULL;
}  // namespace va

}  // namespace cs2::networksystem::serializers

#endif  // CS2_NET_SERIALIZERS_HPP
