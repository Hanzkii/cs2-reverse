//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Client-Side Damage Prediction Scope Guard
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstddef>
#include <cstdint>

namespace cs2::client {

inline constexpr float kDamagePredictionMinLatencyFloor = 0.07f; // 0x3d8f5c29 (70 ms)
inline constexpr float kDamagePredictionMaxUnlagScale   = 0.95f;

enum DamagePredictionFlags_t : uint32_t {
    DMG_PREDICT_NONE          = 0x00,
    DMG_PREDICT_BODY_SHOT_FX  = 0x04,
    DMG_PREDICT_HEAD_SHOT_FX  = 0x08,
    DMG_PREDICT_KILL_RAGDOLLS = 0x10,
    DMG_PREDICT_ALL           = DMG_PREDICT_BODY_SHOT_FX | DMG_PREDICT_HEAD_SHOT_FX | DMG_PREDICT_KILL_RAGDOLLS,
};

struct DamagePredictionConVars_t {
    bool  sv_damage_prediction_allowed = false;
    bool  cl_predict_body_shot_fx      = false;
    bool  cl_predict_head_shot_fx      = false;
    bool  cl_predict_kill_ragdolls     = false;
    float sv_maxunlag                  = 0.20f;
};

struct DamagePredictionPawnState_t {
    bool  m_bPredictable           = false; // +0x569
    bool  m_bPredictionEligible    = false; // +0x97c
    bool  m_bIsDemoOrReplay        = false; // Engine replay / HLTV check
    bool  m_bReplaySummaryEnabled  = false; // *(+0x780) has +0x49/+0x4a/+0x4b
    float m_flOutgoingLatencySec   = 0.0f;  // INetChannelInfo::GetLatency (+0x50)
};

struct PredictedShotRecord_t {
    uint8_t  m_Pad00[0x20];
    uint32_t m_nPredictionFlags = 0; // +0x20 (0x04 | 0x08 | 0x10)
    uint8_t  m_Pad24[0x25];
    bool     m_bBodyShotFx      = false; // +0x49
    bool     m_bHeadShotFx      = false; // +0x4a
    bool     m_bKillRagdoll     = false; // +0x4b
};
static_assert(offsetof(PredictedShotRecord_t, m_nPredictionFlags) == 0x20);
static_assert(offsetof(PredictedShotRecord_t, m_bBodyShotFx) == 0x49);
static_assert(offsetof(PredictedShotRecord_t, m_bHeadShotFx) == 0x4a);
static_assert(offsetof(PredictedShotRecord_t, m_bKillRagdoll) == 0x4b);

bool IsDamagePredictionAllowed(
    const DamagePredictionPawnState_t& pawn,
    const DamagePredictionConVars_t& cvars) noexcept;

void FX_EvaluateDamagePredictionFlags(
    const DamagePredictionPawnState_t& pawn,
    const DamagePredictionConVars_t& cvars,
    PredictedShotRecord_t& outShot) noexcept;

} // namespace cs2::client
