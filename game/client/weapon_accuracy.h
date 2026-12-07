#ifndef CS2_CLIENT_WEAPON_ACCURACY_H
#define CS2_CLIENT_WEAPON_ACCURACY_H

#include "viewmatrix.h"
#include <cstdint>
#include <cmath>

namespace cs2::schema {
class C_CSWeaponBase;
}

namespace cs2::client {

/**
 * @brief Weapon configuration parameters parsed from CCSWeaponBaseVData (client.dll & server.dll).
 */
struct CCSWeaponBaseVData_Accuracy {
    float m_flSpread = 0.002f;
    float m_flInaccuracyCrouch = 0.004f;
    float m_flInaccuracyStand = 0.006f;
    float m_flInaccuracyJump = 0.350f;
    float m_flInaccuracyLand = 0.080f;
    float m_flInaccuracyLadder = 0.110f;
    float m_flInaccuracyFire = 0.055f;
    float m_flInaccuracyMove = 0.130f;
    float m_flInaccuracyReload = 0.020f;
    float m_flInaccuracyJumpInitial = 0.450f;
    float m_flInaccuracyJumpApex = 0.280f;

    // Recovery Times (exponential penalty decay)
    float m_flRecoveryTimeCrouch = 0.340f;
    float m_flRecoveryTimeStand = 0.450f;
    float m_flRecoveryTimeCrouchFinal = 0.420f;
    float m_flRecoveryTimeStandFinal = 0.580f;
    int32_t m_nRecoveryTransitionStartBullet = 2;
    int32_t m_nRecoveryTransitionEndBullet = 5;

    // Recoil Punch Properties
    float m_flRecoilAngle = 0.0f;
    float m_flRecoilAngleVariance = 0.0f;
    float m_flRecoilMagnitude = 21.0f;
    float m_flRecoilMagnitudeVariance = 1.0f;
    int32_t m_nRecoilSeed = 0;
    bool m_bIsFullAuto = true;

    float m_flCycleTime = 0.09f;
    float m_flMaxSpeed = 250.0f;
    int32_t m_nNumBullets = 1;
};

/**
 * @brief Single entry in CS2's 64-shot deterministic recoil pattern table (client.dll @ 0x1807caab0).
 */
struct RecoilTableEntry {
    float angleDeg = 0.0f;
    float magnitude = 0.0f;
};

/**
 * @brief Dynamic runtime weapon accuracy and recoil state (C_CSWeaponBase).
 * Verified against client.dll SchemaSystem class reflection (Build 26598758).
 */
struct WeaponAccuracyState {
    int32_t m_weaponMode = 0;                     // +0x1A40
    float m_flTurningInaccuracyDelta = 0.0f;      // +0x1A44
    Vector3 m_vecTurningInaccuracyEyeDirLast{};   // +0x1A48
    float m_flTurningInaccuracy = 0.0f;           // +0x1A54
    float m_fAccuracyPenalty = 0.0f;              // +0x1A58
    float m_flLastAccuracyUpdateTime = 0.0f;      // +0x1A5C
    float m_fAccuracySmoothedForZoom = 0.0f;      // +0x1A60
    int32_t m_iRecoilIndex = 0;                   // +0x1A64
    float m_flRecoilIndex = 0.0f;                 // +0x1A68
    bool m_bInReload = false;                     // +0x1A7C
    float m_fLastShotTime = 0.0f;                 // +0x1BA8
};

/**
 * @brief Player Pawn physical state context required for accuracy evaluation.
 */
struct PlayerPawnAccuracyContext {
    Vector3 velocity{};
    QAngle eyeAngles{};
    bool onGround = true;
    bool ducking = false;
    bool onLadder = false;
    int32_t boostStackCount = 0; // Stacked atop other players
};

/**
 * @brief Recoil aim punch spring-damper state (CCSPlayer_AimPunchServices).
 */
struct AimPunchState {
    int32_t m_predictableBaseTick = 0;            // +0x0048
    float m_predictableBaseTickInterpAmount = 0.0f; // +0x004c
    QAngle m_aimPunchAngle{};                     // +0x0050 (m_predictableBaseAngle)
    QAngle m_aimPunchAngleVel{};                  // +0x005c (m_predictableBaseAngleVel)
};

/**
 * @brief Evaluates effective bullet-firing punch angle (weapon_recoil_scale = 2.0f, client.dll @ 0x18084daf0)
 * and camera view tracking angle (view_recoil_tracking = 0.45f).
 */
constexpr float AIM_PUNCH_VIEW_FACTOR = 2.0f;
constexpr float VIEW_RECOIL_TRACKING = 0.45f;

inline QAngle GetEffectiveViewPunchAngle(const AimPunchState& punchState) noexcept {
    return {
        punchState.m_aimPunchAngle.pitch * AIM_PUNCH_VIEW_FACTOR,
        punchState.m_aimPunchAngle.yaw   * AIM_PUNCH_VIEW_FACTOR,
        punchState.m_aimPunchAngle.roll  * AIM_PUNCH_VIEW_FACTOR
    };
}

inline QAngle GetCameraViewPunchAngle(const AimPunchState& punchState) noexcept {
    return {
        punchState.m_aimPunchAngle.pitch * VIEW_RECOIL_TRACKING,
        punchState.m_aimPunchAngle.yaw   * VIEW_RECOIL_TRACKING,
        punchState.m_aimPunchAngle.roll  * VIEW_RECOIL_TRACKING
    };
}

/**
 * @brief 2D spread deflection vector on the view plane.
 */
struct SpreadVector2D {
    float x = 0.0f;
    float y = 0.0f;
};

/**
 * @brief Global engine ConVars controlling accuracy and recoil physics.
 */
struct AccuracyConVars {
    bool sv_turning_inaccuracy_enabled = true;
    float sv_turning_inaccuracy_angle_min = 1.0f;     // deg
    float sv_turning_inaccuracy_decay = 0.90f;        // rate per evaluation
    bool sv_strafing_inaccuracy_enabled = true;
    float sv_strafing_inaccuracy_bias = 0.45f;
    float sv_strafing_inaccuracy_scale = 0.65f;
    float weapon_accuracy_forcespread = 0.0f;
    bool weapon_accuracy_nospread = false;
    int32_t weapon_accuracy_stack_boost_limit = 1;
    float weapon_recoil_decay = 4.5f;                 // Second-order spring damping
};

/**
 * @brief Clean-room implementation of Valve's CUniformRandomStream (tier0.dll).
 * Based on Park-Miller minimal standard LCG with Bays-Durham shuffle table (ran1).
 */
class CUniformRandomStream {
private:
    int32_t m_idum = 0;
    int32_t m_iy = 0;
    int32_t m_iv[32]{};

public:
    CUniformRandomStream() = default;
    explicit CUniformRandomStream(int32_t seed) { SetSeed(seed); }

    void SetSeed(int32_t seed);
    float RandomFloat(float minVal = 0.0f, float maxVal = 1.0f);
    int32_t RandomInt(int32_t minVal, int32_t maxVal);
};

/**
 * @brief Clean-room reconstructed CS2 Weapon Accuracy, Spread Cone, and Recoil Decay Pipeline.
 * Reverse engineered from client.dll:
 *   - FUN_18080c1a0 (C_CSWeaponBase::GetInaccuracy @ RVA 0x0080c1a0 / 0x0080cfd0)
 *   - FUN_180d23fe0 (FX_CalculateSpread @ RVA 0x00d23fe0 / 0x00d25630)
 *   - FUN_180827be0 (C_CSWeaponBase::UpdateAccuracyPenalty @ RVA 0x00827be0 / 0x00828a10)
 *   - FUN_18080cef0 (GetRecoveryTime @ RVA 0x0080cef0)
 *   - FUN_18085dc60 (CPlayer_AimPunchServices::SimulateAimPunchDecay @ RVA 0x0085dc60 / 0x0085ea90)
 */
class CWeaponAccuracyPipeline {
public:
    static constexpr float TICK_INTERVAL = 1.0f / 64.0f; // 0.015625s

    /**
     * @brief Evaluates recovery time based on stance, air status, and recoil index.
     * Reconstructed from FUN_18080cef0 @ RVA 0x0080cef0.
     */
    static float GetRecoveryTime(
        const CCSWeaponBaseVData_Accuracy& vdata,
        const PlayerPawnAccuracyContext& ctx,
        int32_t recoilIndex
    );

    /**
     * @brief Computes strafing-induced inaccuracy from movement velocity and eye angle.
     * Reconstructed from FUN_18080d4c0 @ RVA 0x0080d4c0.
     */
    static float CalculateStrafingInaccuracy(
        const PlayerPawnAccuracyContext& ctx,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Updates turning delta and angular inaccuracy.
     * Reconstructed from FUN_180828d90 @ RVA 0x00828d90.
     */
    static void UpdateTurningInaccuracy(
        WeaponAccuracyState& state,
        const QAngle& eyeAngles,
        float dt,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Main tick update for weapon accuracy penalty and recoil index decay.
     * Reconstructed from FUN_180827be0 @ RVA 0x00827be0 / 0x00828a10.
     */
    static void UpdateAccuracyPenalty(
        WeaponAccuracyState& state,
        const CCSWeaponBaseVData_Accuracy& vdata,
        const PlayerPawnAccuracyContext& ctx,
        float curTime,
        float dt,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Evaluates total composite weapon inaccuracy and base spread.
     * Reconstructed from FUN_18080c1a0 @ RVA 0x0080c1a0 / 0x0080cfd0.
     */
    static float GetInaccuracy(
        const WeaponAccuracyState& state,
        const CCSWeaponBaseVData_Accuracy& vdata,
        const PlayerPawnAccuracyContext& ctx,
        float* outSpread,
        float* outJumpInacc,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Retrieves intrinsic weapon spread from weapon vdata.
     */
    static float GetSpread(
        const CCSWeaponBaseVData_Accuracy& vdata,
        int32_t weaponMode = 0
    );

    /**
     * @brief Generates dual uniform disk spread deflection vector for bullet/pellet.
     * Reconstructed from FX_CalculateSpread @ RVA 0x00d23fe0 / 0x00d25630 (FUN_180d23fe0).
     *
     * Evaluates independent uniform random variates for inaccuracy disk (r1, theta1)
     * and intrinsic spread disk (r2, theta2), applying weapon-specific distributions
     * (Revolver fan-the-hammer power inversion, Negev continuous spin-up convergence)
     * and summing them vectorially.
     *
     * @param itemDefIndex Weapon item definition index (64 = revolver, 28 = negev, etc.)
     * @param bulletIndex Index of pellet/bullet in current burst
     * @param numBullets Total pellets/bullets fired in this shot
     * @param weaponMode Primary (0) or Secondary (1)
     * @param randomSeed Deterministic random seed
     * @param inaccuracy Current composite inaccuracy from GetInaccuracy
     * @param spread Intrinsic weapon spread from GetSpread
     * @param recoilIndex Current continuous recoil index
     * @param cvars Accuracy ConVars
     * @return 2D spread deflection vector (dx, dy)
     */
    static SpreadVector2D CalculateSpreadVector(
        uint16_t itemDefIndex,
        int32_t bulletIndex,
        int32_t numBullets,
        int32_t weaponMode,
        int32_t randomSeed,
        float inaccuracy,
        float spread,
        float recoilIndex,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Generates CS2's 64-shot recoil table from m_nRecoilSeed and vdata variance (client.dll @ 0x1807caab0).
     */
    static void GenerateRecoilTable(
        const CCSWeaponBaseVData_Accuracy& vdata,
        RecoilTableEntry outTable[64]
    );

    /**
     * @brief Handles weapon firing impulse: applies fire inaccuracy and recoil punch.
     */
    static void OnWeaponFired(
        WeaponAccuracyState& state,
        const CCSWeaponBaseVData_Accuracy& vdata,
        AimPunchState& punchState,
        float curTime
    );

    // ===================================================================================
    // Source 2 C_CSWeaponBase Schema Class Direct Integration
    // ===================================================================================

    /**
     * @brief Extracts WeaponAccuracyState snapshot from C_CSWeaponBase schema instance.
     */
    static WeaponAccuracyState ReadStateFromSchema(const cs2::schema::C_CSWeaponBase* weapon);

    /**
     * @brief Writes WeaponAccuracyState back into C_CSWeaponBase schema instance.
     */
    static void WriteStateToSchema(cs2::schema::C_CSWeaponBase* weapon, const WeaponAccuracyState& state);

    /**
     * @brief Schema-integrated tick update for weapon accuracy penalty and recoil index decay.
     * Reconstructed from FUN_1808230d0 @ RVA 0x008230d0 (C_CSWeaponBase::UpdateAccuracyPenalty).
     */
    static void UpdateAccuracyPenalty(
        cs2::schema::C_CSWeaponBase* weapon,
        const CCSWeaponBaseVData_Accuracy& vdata,
        const PlayerPawnAccuracyContext& ctx,
        float curTime,
        float dt,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Schema-integrated composite weapon inaccuracy evaluation.
     * Reconstructed from FUN_1808074a0 @ RVA 0x008074a0 (C_CSWeaponBase::GetInaccuracy).
     */
    static float GetInaccuracy(
        const cs2::schema::C_CSWeaponBase* weapon,
        const CCSWeaponBaseVData_Accuracy& vdata,
        const PlayerPawnAccuracyContext& ctx,
        float* outSpread,
        float* outJumpInacc,
        const AccuracyConVars& cvars
    );

    /**
     * @brief Schema-integrated weapon firing impulse handler.
     */
    static void OnWeaponFired(
        cs2::schema::C_CSWeaponBase* weapon,
        const CCSWeaponBaseVData_Accuracy& vdata,
        AimPunchState& punchState,
        float curTime
    );

    /**
     * @brief Simulates second-order recoil aim punch ODE spring damping per tick.
     * Reconstructed from FUN_18085dc60 @ RVA 0x0085dc60 and FUN_18084d8b0 @ RVA 0x0084d8b0.
     */
    static void SimulateAimPunchDecay(
        AimPunchState& punchState,
        float dt,
        float dampingRate = 4.5f
    );

    /**
     * @brief Generates 3D perturbed firing ray direction vector from spread deflection.
     */
    static Vector3 CalculateSpreadConeRay(
        const SpreadVector2D& spreadVec,
        const Vector3& forward,
        const Vector3& right,
        const Vector3& up
    );

    /**
     * @brief Generates 3D perturbed firing ray direction vector from spread cone (polar overload).
     */
    static Vector3 CalculateSpreadConeRay(
        float inaccuracy,
        float spread,
        float randU1,
        float randU2,
        const Vector3& forward,
        const Vector3& right,
        const Vector3& up
    );
};

} // namespace cs2::client

#endif // CS2_CLIENT_WEAPON_ACCURACY_H
