//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Player Camera Services (FOV, Fog Blending, Post-Processing)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cs2::client {

inline constexpr uint32_t kInvalidEntityHandle     = 0xFFFFFFFFu;
inline constexpr uint32_t kEntityHandleIndexMask   = 0x7FFFu;
inline constexpr uint32_t kEntityHandleSerialShift = 15u;
inline constexpr float    kSqrt3                   = 1.7320508f;
inline constexpr float    kDefaultFovDegrees       = 90.0f;

// Source 2 CEntityHandle 32-bit bitfield (Index: handle & 0x7FFF, Serial: handle >> 15)
struct CameraEntityHandle_t {
    uint32_t m_Value = kInvalidEntityHandle;

    constexpr bool IsValid() const noexcept {
        return m_Value != kInvalidEntityHandle && m_Value != 0xFFFFFFFEu;
    }

    constexpr uint32_t Index() const noexcept {
        return m_Value & kEntityHandleIndexMask;
    }

    constexpr uint32_t Serial() const noexcept {
        return m_Value >> kEntityHandleSerialShift;
    }
};
static_assert(sizeof(CameraEntityHandle_t) == 4);

struct FogColor32_t {
    uint8_t r = 0;
    uint8_t g = 0;
    uint8_t b = 0;
    uint8_t a = 0;

    constexpr bool operator==(const FogColor32_t&) const noexcept = default;
};
static_assert(sizeof(FogColor32_t) == 4);

// Fog transition endpoint snapshot (+0x70 m_Old, +0x88 m_New in CCSPlayer_CameraServices)
struct FogSnapshot_t {
    FogColor32_t colorPrimary{};   // +0x00
    float        start       = 0.0f; // +0x04
    float        end         = 0.0f; // +0x08
    float        maxdensity  = 0.0f; // +0x0c
    float        endLerpTo   = 0.0f; // +0x10
    float        farz        = -1.0f; // +0x14
};
static_assert(sizeof(FogSnapshot_t) == 0x18);

// Active player fog state (m_PlayerFog @ +0x148 in client.dll CCSPlayer_CameraServices)
struct FogParams_t {
    float        dirPrimary[3]       = {0.0f, 0.0f, 0.0f}; // +0x08 (from +0x148)
    FogColor32_t colorPrimary{};                           // +0x14 (+0x15c)
    FogColor32_t colorSecondary{};                         // +0x18 (+0x160)
    FogColor32_t colorPrimaryLerpTo{};                     // +0x1c (+0x164)
    FogColor32_t colorSecondaryLerpTo{};                   // +0x20 (+0x168)
    float        start               = 0.0f;               // +0x24 (+0x16c)
    float        end                 = 0.0f;               // +0x28 (+0x170)
    float        farz                = -1.0f;              // +0x2c (+0x174)
    float        maxdensity          = 0.0f;               // +0x30 (+0x178)
    float        startLerpTo         = 0.0f;               // +0x34 (+0x17c)
    float        endLerpTo           = 0.0f;               // +0x38 (+0x180)
    float        maxdensityLerpTo    = 0.0f;               // +0x3c (+0x184)
    float        lerptime            = 0.0f;               // +0x40 (+0x188)
    float        duration            = 0.0f;               // +0x44 (+0x18c)
    float        blendDuration       = 0.0f;               // +0x54 (+0x19c)
    bool         enable              = false;              // +0x64 (+0x1ac)
    bool         blend               = false;              // +0x65 (+0x1ad)
};

// Post-processing volume entry for clean-room GetActivePostProcessingVolume simulation
struct PostProcessingVolumeEntry_t {
    CameraEntityHandle_t handle{};
    const void*          volumePtr = nullptr;
};

// Observer/Pawn context for clean-room GetFOV simulation
struct CameraObserverContext_t {
    int32_t                     observerMode    = 0; // 2 = OBS_MODE_IN_EYE
    bool                        targetIsPlayer  = false;
    bool                        targetIsAlive   = false;
    const class CCSPlayer_CameraServices* targetCamera = nullptr;
    bool                        hasLocalPawn    = false;
    bool                        isScoped        = false;
    float                       pawnFov         = kDefaultFovDegrees;
    float                       defaultFov      = kDefaultFovDegrees;
};

// Reconstructed from client.dll VTable @ 0x181c0def8 (47 virtual slots)
class CCSPlayer_CameraServices {
public:
    // VTable[36] @ 0x180a67e20 (RVA 0xa67e20)
    float GetFOV(const CameraObserverContext_t& ctx) const noexcept;

    // VTable[32] @ 0x180a68180 (RVA 0xa68180)
    const void* GetActivePostProcessingVolume() const noexcept;

    // Helper @ 0x180a76a10 (RVA 0xa76a10), called by UpdateFogController
    void LerpFogParams(float curTime, float fallbackFarZ) noexcept;

    // Helper @ 0x180a76d30 (RVA 0xa76d30), called by VTable[23] & VTable[25]
    void UpdateFogController(float curTime, float fallbackFarZ, bool hasActiveController) noexcept;

    // Verified client.dll field offsets:
    CameraEntityHandle_t m_hFogCtrl{};                     // +0x68
    float                m_flFogTransitionTime = -1.0f;    // +0x6c (-1.0f when idle)
    FogSnapshot_t        m_OldFog{};                       // +0x70 .. +0x88
    FogSnapshot_t        m_NewFog{};                       // +0x88 .. +0xa0
    CameraEntityHandle_t m_hColorCorrectionCtrl{};         // +0xa8
    uint32_t             m_nAudioSoundscapeIndex = 0;      // +0x140
    FogParams_t          m_PlayerFog{};                    // +0x148 .. +0x1ae
    CameraEntityHandle_t m_hLastFogTrigger{};              // +0x1b0
    bool                 m_bOverrideFogColor = false;      // +0x1b4
    FogColor32_t         m_OverrideFogColor{};             // +0x1bc
    bool                 m_bOverrideFogStartEnd = false;   // +0x1d0
    float                m_fOverrideFogStart = 0.0f;       // +0x1d8
    float                m_fOverrideFogEnd   = 0.0f;       // +0x1ec
    CameraEntityHandle_t m_hTonemapController{};           // +0x200
    float                m_flViewTiltDot     = 0.0f;       // +0x25c

    std::vector<PostProcessingVolumeEntry_t> m_PostProcessingVolumes{}; // +0x128 (count), +0x130 (data)
};

} // namespace cs2::client
