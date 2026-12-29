#ifndef CS2_CLIENT_PAINTKIT_COMPOSITOR_HPP
#define CS2_CLIENT_PAINTKIT_COMPOSITOR_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

// ============================================================================
// Source 2 Client PaintKit Compositor Parameters & Transform Math
// Pure C++20, zero external dependencies.
//
// Provenance:
// - Schema offsets: versions/profiles/2026-12-16_27459479/schemas.json
//   - CEconItemAttribute (server.dll, size 0x48):
//       m_iAttributeDefinitionIndex (+0x0030), m_flValue (+0x0034)
//   - C_EconItemView (client.dll, size 0x5B0):
//       m_iItemDefinitionIndex (+0x01BA), m_AttributeList (+0x0208)
//   - C_AttributeContainer (client.dll, size 0x610):
//       m_Item (+0x0050)
//   - C_EconEntity (client.dll, size 0x1918):
//       m_nFallbackPaintKit (+0x18A8), m_nFallbackSeed (+0x18AC),
//       m_flFallbackWear (+0x18B0), m_nFallbackStatTrak (+0x18B4)
// - Composite material structs (client.dll):
//   - CompositeMaterial_t (size 0xA0)
//   - CompositeMaterialAssemblyProcedure_t (size 0x60)
//   - CompositeMaterialInputContainer_t (size 0x138)
//   - CompositeMaterialInputLooseVariable_t (size 0x288)
//   - CompMatPropertyMutator_t (size 0x390)
// - SDK & clean-room math:
//   - sdk/include/client/item_schema.hpp (PaintKitStyle_t 0..8, WearRating_t,
//     RemapWear, EvaluateWearCondition)
//   - game/client/inventory_schema.cpp (ProceduralTextureMapper seed mixing
//     & 2D affine UV projection; exact client.dll PRNG instructions pending
//     Ghidra decompilation and signature registration)
// ============================================================================

namespace cs2::client {

// Economy attribute definition indices (items_game.txt convention).
namespace EconAttributeDef {
inline constexpr std::uint16_t kPaintKitPrefab = 6; // set item texture prefab
inline constexpr std::uint16_t kPaintKitSeed   = 7; // set item texture seed
inline constexpr std::uint16_t kPaintKitWear   = 8; // set item texture wear
} // namespace EconAttributeDef

// PaintKit finish styles.
// Values 0..8 match sdk::PaintKitStyle_t (sdk/include/client/item_schema.hpp).
// Values 9..10 are reserved/unverified pending binary/VPK extraction.
enum class PaintKitStyle : std::int32_t {
    SolidColor         = 0,
    Hydrographic       = 1,
    SprayPaint         = 2,
    Anodized           = 3,
    AnodizedMulticolor = 4,
    AnodizedAirbrushed = 5,
    CustomPaintJob     = 6,
    Patina             = 7,
    Gunsmith           = 8,
    ReservedStyle9     = 9,
    ReservedStyle10    = 10
};

// Wear condition rating bands matching sdk::WearRating_t.
enum class PaintKitWearTier : std::int32_t {
    FactoryNew    = 0, // [0.00, 0.07)
    MinimalWear   = 1, // [0.07, 0.15)
    FieldTested   = 2, // [0.15, 0.38)
    WellWorn      = 3, // [0.38, 0.45)
    BattleScarred = 4  // [0.45, 1.00]
};

struct PaintKitParams {
    std::int32_t paint_kit_id = 0;
    PaintKitStyle style = PaintKitStyle::CustomPaintJob;
    std::int32_t seed = 0;
    float raw_wear = 0.0f;

    float wear_remap_min = 0.0f;
    float wear_remap_max = 1.0f;

    float pattern_scale = 1.0f;
    float offset_x_start = 0.0f;
    float offset_x_end = 1.0f;
    float offset_y_start = 0.0f;
    float offset_y_end = 1.0f;
    float rotate_start_deg = 0.0f;
    float rotate_end_deg = 360.0f;

    float pearlescent = 0.0f;
};

struct PaintKitWearResult {
    float clamped_wear = 0.0f;
    float remapped_wear = 0.0f;
    PaintKitWearTier tier = PaintKitWearTier::FactoryNew;
};

struct PaintKitUvTransform {
    float scale = 1.0f;
    float offset_x = 0.0f;
    float offset_y = 0.0f;
    float rotation_deg = 0.0f;
    // Row-major 2x2 scale+rotation matrix: [cos*s, -sin*s, sin*s, cos*s]
    std::array<float, 4> linear_matrix{1.0f, 0.0f, 0.0f, 1.0f};
    // Post-rotation translation: R(theta) * [offset_x, offset_y]^T
    std::array<float, 2> translation{0.0f, 0.0f};
};

struct PaintKitFinishResult {
    std::int32_t paint_kit_id = 0;
    PaintKitStyle style = PaintKitStyle::CustomPaintJob;
    PaintKitWearResult wear{};
    PaintKitUvTransform uv{};
    float pearlescent = 0.0f;
};

[[nodiscard]] constexpr PaintKitWearTier ClassifyPaintKitWear(float raw_wear) noexcept {
    if (raw_wear < 0.07f) return PaintKitWearTier::FactoryNew;
    if (raw_wear < 0.15f) return PaintKitWearTier::MinimalWear;
    if (raw_wear < 0.38f) return PaintKitWearTier::FieldTested;
    if (raw_wear < 0.45f) return PaintKitWearTier::WellWorn;
    return PaintKitWearTier::BattleScarred;
}

// Clamps raw_wear to [0, 1] and linearly remaps into [wear_remap_min, wear_remap_max].
// Matches sdk::RemapWear in sdk/include/client/item_schema.hpp.
[[nodiscard]] constexpr PaintKitWearResult RemapPaintKitWear(
    float raw_wear,
    float wear_remap_min,
    float wear_remap_max) noexcept
{
    const float clamped = (raw_wear < 0.0f) ? 0.0f : ((raw_wear > 1.0f) ? 1.0f : raw_wear);
    const float remapped = wear_remap_min + clamped * (wear_remap_max - wear_remap_min);
    return PaintKitWearResult{
        .clamped_wear = clamped,
        .remapped_wear = remapped,
        .tier = ClassifyPaintKitWear(clamped)
    };
}

// Clean-room deterministic UV seed transform matching
// cs2::client::ProceduralTextureMapper (game/client/inventory_schema.cpp).
// Note: exact client.dll PRNG instructions inside composite material assembly
// are not yet decompiled / signature-registered.
[[nodiscard]] inline PaintKitUvTransform ComputePatternUvTransform(
    std::int32_t seed,
    float pattern_scale,
    float offset_x_start,
    float offset_x_end,
    float offset_y_start,
    float offset_y_end,
    float rotate_start_deg,
    float rotate_end_deg) noexcept
{
    std::uint32_t s = static_cast<std::uint32_t>(seed) * 0x9E3779B9u + 0x01234567u;
    s ^= (s >> 16);
    s *= 0x85EBCA6Bu;
    s ^= (s >> 13);
    s *= 0xC2B2AE35u;
    s ^= (s >> 16);

    const float r1 = static_cast<float>(s & 0xFFFFu) / 65535.0f;
    const float r2 = static_cast<float>((s >> 16) & 0xFFFFu) / 65535.0f;

    const std::uint32_t s2 = s * 1103515245u + 12345u;
    const float r3 = static_cast<float>((s2 >> 16) & 0xFFFFu) / 65535.0f;

    const float scale = (pattern_scale > 0.0001f) ? pattern_scale : 1.0f;
    const float off_x = offset_x_start + r1 * (offset_x_end - offset_x_start);
    const float off_y = offset_y_start + r2 * (offset_y_end - offset_y_start);
    const float rot_deg = rotate_start_deg + r3 * (rotate_end_deg - rotate_start_deg);

    const float rad = rot_deg * (std::numbers::pi_v<float> / 180.0f);
    const float cos_theta = std::cos(rad);
    const float sin_theta = std::sin(rad);

    return PaintKitUvTransform{
        .scale = scale,
        .offset_x = off_x,
        .offset_y = off_y,
        .rotation_deg = rot_deg,
        .linear_matrix = {
            cos_theta * scale, -sin_theta * scale,
            sin_theta * scale,  cos_theta * scale
        },
        .translation = {
            (cos_theta * off_x) - (sin_theta * off_y),
            (sin_theta * off_x) + (cos_theta * off_y)
        }
    };
}

// Applies a computed PaintKitUvTransform to a base (u, v) coordinate and wraps to [0, 1).
[[nodiscard]] inline std::array<float, 2> ApplyPatternUvTransform(
    const PaintKitUvTransform& xform,
    float base_u,
    float base_v) noexcept
{
    const float u_rot = xform.linear_matrix[0] * base_u + xform.linear_matrix[1] * base_v + xform.translation[0];
    const float v_rot = xform.linear_matrix[2] * base_u + xform.linear_matrix[3] * base_v + xform.translation[1];
    return {
        u_rot - std::floor(u_rot),
        v_rot - std::floor(v_rot)
    };
}

// Evaluates wear remap and UV transform for a complete PaintKitParams descriptor.
[[nodiscard]] inline PaintKitFinishResult EvaluatePaintKitFinish(const PaintKitParams& params) noexcept {
    return PaintKitFinishResult{
        .paint_kit_id = params.paint_kit_id,
        .style = params.style,
        .wear = RemapPaintKitWear(params.raw_wear, params.wear_remap_min, params.wear_remap_max),
        .uv = ComputePatternUvTransform(
            params.seed,
            params.pattern_scale,
            params.offset_x_start,
            params.offset_x_end,
            params.offset_y_start,
            params.offset_y_end,
            params.rotate_start_deg,
            params.rotate_end_deg),
        .pearlescent = params.pearlescent
    };
}

} // namespace cs2::client

#endif // CS2_CLIENT_PAINTKIT_COMPOSITOR_HPP
