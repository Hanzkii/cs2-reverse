//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Client-Side Damage Prediction Scope Guard
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "damage_prediction.h"

#include <algorithm>

namespace cs2::client {

// Reconstructed from client.dll @ 0x180882fa0 (C_CSPlayerPawn::IsDamagePredictionAllowed)
bool IsDamagePredictionAllowed(
    const DamagePredictionPawnState_t& pawn,
    const DamagePredictionConVars_t& cvars) noexcept {
    if (!pawn.m_bPredictable) {
        return false;
    }

    if (pawn.m_bIsDemoOrReplay) {
        return pawn.m_bReplaySummaryEnabled;
    }

    if (!cvars.sv_damage_prediction_allowed) {
        return false;
    }

    const float maxAllowedLatency = std::max(
        kDamagePredictionMinLatencyFloor,
        cvars.sv_maxunlag * kDamagePredictionMaxUnlagScale);
    if (pawn.m_flOutgoingLatencySec > maxAllowedLatency) {
        return false;
    }

    return pawn.m_bPredictionEligible;
}

// Reconstructed from client.dll @ 0x180d00020 (FX_EvaluateDamagePredictionFlags)
void FX_EvaluateDamagePredictionFlags(
    const DamagePredictionPawnState_t& pawn,
    const DamagePredictionConVars_t& cvars,
    PredictedShotRecord_t& outShot) noexcept {
    if (!IsDamagePredictionAllowed(pawn, cvars)) {
        return;
    }

    outShot.m_nPredictionFlags |= DMG_PREDICT_ALL;
    outShot.m_bBodyShotFx  = cvars.cl_predict_body_shot_fx;
    outShot.m_bHeadShotFx  = cvars.cl_predict_head_shot_fx;
    outShot.m_bKillRagdoll = cvars.cl_predict_kill_ragdolls;
}

} // namespace cs2::client
