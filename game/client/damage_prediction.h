//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Client-Side Damage Prediction Scope Guard
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstddef>
#include <cstdint>

namespace cs2::client {

enum DamagePredictionFlags_t : uint32_t {
    DMG_PREDICT_NONE          = 0x00,
    DMG_PREDICT_BODY_SHOT_FX  = 0x04,
    DMG_PREDICT_HEAD_SHOT_FX  = 0x08,
    DMG_PREDICT_KILL_RAGDOLLS = 0x10,
};

struct DamagePredictionConVars_t {
    bool sv_damage_prediction_allowed = false;
    bool cl_predict_body_shot_fx      = false;
    bool cl_predict_head_shot_fx      = false;
    bool cl_predict_kill_ragdolls     = false;
};

struct PredictedShotRecord_t {
    uint8_t  m_Pad00[0x20];
    uint32_t m_nPredictionFlags = 0; // +0x20 (0x04 / 0x08 / 0x10)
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
    bool pawnAllowsPrediction,
    const DamagePredictionConVars_t& cvars) noexcept;

void FX_EvaluateDamagePredictionFlags(
    bool pawnAllowsPrediction,
    const DamagePredictionConVars_t& cvars,
    PredictedShotRecord_t& outShot) noexcept;

} // namespace cs2::client
