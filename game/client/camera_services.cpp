//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Player Camera Services (FOV, Fog Blending, Post-Processing)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "camera_services.h"

namespace cs2::client {

namespace {

inline uint8_t LerpByteChannel(uint8_t a, uint8_t b, float t, float invT) noexcept {
    return static_cast<uint8_t>(static_cast<int>(static_cast<float>(a) * invT + static_cast<float>(b) * t));
}

} // namespace

// Reconstructed from client.dll @ 0x180a67e20 (CCSPlayer_CameraServices::GetFOV, VTable[36])
float CCSPlayer_CameraServices::GetFOV(const CameraObserverContext_t& ctx) const noexcept {
    constexpr int32_t kObsModeInEye = 2;
    if (ctx.observerMode == kObsModeInEye && ctx.targetIsPlayer && !ctx.targetIsAlive &&
        ctx.targetCamera != nullptr && ctx.targetCamera != this) {
        return ctx.targetCamera->GetFOV(ctx);
    }

    if (ctx.hasLocalPawn) {
        return ctx.pawnFov;
    }

    if (ctx.isScoped) {
        return ctx.defaultFov;
    }
    return ctx.defaultFov;
}

// Reconstructed from client.dll @ 0x180a68180 (CCSPlayer_CameraServices::GetActivePostProcessingVolume, VTable[32])
const void* CCSPlayer_CameraServices::GetActivePostProcessingVolume() const noexcept {
    for (auto it = m_PostProcessingVolumes.rbegin(); it != m_PostProcessingVolumes.rend(); ++it) {
        if (it->handle.IsValid() && it->volumePtr != nullptr) {
            return it->volumePtr;
        }
    }
    return nullptr;
}

// Reconstructed from client.dll @ 0x180a76a10 (CCSPlayer_CameraServices::LerpFogParams)
void CCSPlayer_CameraServices::LerpFogParams(float curTime, float fallbackFarZ) noexcept {
    if (m_flFogTransitionTime == -1.0f) {
        return;
    }

    const float elapsed  = curTime - m_flFogTransitionTime;
    const float duration = m_PlayerFog.blendDuration;

    if (elapsed >= duration) {
        if (m_PlayerFog.colorPrimary.r != m_NewFog.colorPrimary.r ||
            m_PlayerFog.colorPrimary.g != m_NewFog.colorPrimary.g ||
            m_PlayerFog.colorPrimary.b != m_NewFog.colorPrimary.b ||
            m_PlayerFog.colorPrimary.a != m_NewFog.colorPrimary.a) {
            m_PlayerFog.colorPrimary = m_NewFog.colorPrimary;
        }
        if (m_PlayerFog.start != m_NewFog.start) {
            m_PlayerFog.start = m_NewFog.start;
        }
        if (m_PlayerFog.end != m_NewFog.end) {
            m_PlayerFog.end = m_NewFog.end;
        }
        if (m_PlayerFog.maxdensity != m_NewFog.maxdensity) {
            m_PlayerFog.maxdensity = m_NewFog.maxdensity;
        }
        if (m_PlayerFog.endLerpTo != m_NewFog.endLerpTo) {
            m_PlayerFog.endLerpTo = m_NewFog.endLerpTo;
        }
        if (m_PlayerFog.farz != m_NewFog.farz) {
            m_PlayerFog.farz = m_NewFog.farz;
        }
        m_flFogTransitionTime = -1.0f;
        return;
    }

    const float t    = elapsed / duration;
    const float invT = 1.0f - t;

    m_PlayerFog.colorPrimary.r = LerpByteChannel(m_OldFog.colorPrimary.r, m_NewFog.colorPrimary.r, t, invT);
    m_PlayerFog.colorPrimary.g = LerpByteChannel(m_OldFog.colorPrimary.g, m_NewFog.colorPrimary.g, t, invT);
    m_PlayerFog.colorPrimary.b = LerpByteChannel(m_OldFog.colorPrimary.b, m_NewFog.colorPrimary.b, t, invT);

    m_PlayerFog.start      = invT * m_OldFog.start + t * m_NewFog.start;
    m_PlayerFog.end        = invT * m_OldFog.end + t * m_NewFog.end;
    m_PlayerFog.maxdensity = invT * m_OldFog.maxdensity + t * m_NewFog.maxdensity;
    m_PlayerFog.endLerpTo  = invT * m_OldFog.endLerpTo + t * m_NewFog.endLerpTo;

    float newFarZ = m_NewFog.farz;
    if (newFarZ <= 0.0f) {
        newFarZ = fallbackFarZ * kSqrt3;
    }
    float oldFarZ = m_OldFog.farz;
    if (oldFarZ <= 0.0f) {
        oldFarZ = fallbackFarZ * kSqrt3;
    }
    m_PlayerFog.farz = invT * oldFarZ + newFarZ * t;
}

// Reconstructed from client.dll @ 0x180a76d30 (CCSPlayer_CameraServices::UpdateFogController)
void CCSPlayer_CameraServices::UpdateFogController(
    float curTime,
    float fallbackFarZ,
    bool hasActiveController) noexcept {
    if (!hasActiveController) {
        if (m_PlayerFog.farz != -1.0f) {
            m_PlayerFog.farz = -1.0f;
        }
        if (m_PlayerFog.enable) {
            m_PlayerFog.enable = false;
        }
    }

    LerpFogParams(curTime, fallbackFarZ);

    if (m_bOverrideFogColor) {
        m_PlayerFog.colorPrimary = m_OverrideFogColor;
    }

    if (m_bOverrideFogStartEnd) {
        if (m_PlayerFog.start != m_fOverrideFogStart) {
            m_PlayerFog.start = m_fOverrideFogStart;
        }
        if (m_PlayerFog.end != m_fOverrideFogEnd) {
            m_PlayerFog.end = m_fOverrideFogEnd;
        }
    }
}

} // namespace cs2::client
