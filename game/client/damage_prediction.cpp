//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Client-Side Damage Prediction Scope Guard
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "damage_prediction.h"

namespace cs2::client {

// Reconstructed from client.dll @ 0x180882fa0 (C_CSPlayerPawn::IsDamagePredictionAllowed)
bool IsDamagePredictionAllowed(
    bool pawnAllowsPrediction,
    const DamagePredictionConVars_t& cvars) noexcept {
    return pawnAllowsPrediction && cvars.sv_damage_prediction_allowed;
}

// Reconstructed from client.dll @ 0x180d00020 (FX_EvaluateDamagePredictionFlags)
void FX_EvaluateDamagePredictionFlags(
    bool pawnAllowsPrediction,
    const DamagePredictionConVars_t& cvars,
    PredictedShotRecord_t& outShot) noexcept {
    if (!IsDamagePredictionAllowed(pawnAllowsPrediction, cvars)) {
        return;
    }

    if (cvars.cl_predict_body_shot_fx) {
        outShot.m_nPredictionFlags |= DMG_PREDICT_BODY_SHOT_FX;
        outShot.m_bBodyShotFx = true;
    }
    if (cvars.cl_predict_head_shot_fx) {
        outShot.m_nPredictionFlags |= DMG_PREDICT_HEAD_SHOT_FX;
        outShot.m_bHeadShotFx = true;
    }
    if (cvars.cl_predict_kill_ragdolls) {
        outShot.m_nPredictionFlags |= DMG_PREDICT_KILL_RAGDOLLS;
        outShot.m_bKillRagdoll = true;
    }
}

} // namespace cs2::client
