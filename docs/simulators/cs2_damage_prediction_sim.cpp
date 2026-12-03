/**
 * cs2_damage_prediction_sim.cpp
 * Clean-Room C++20 Reconstruction of CS2 Client Damage Prediction & CTakeDamageSummaryScopeGuard
 *
 * Reversed from client.dll (Build 26879581):
 *   - C_CSPlayerPawn::IsDamagePredictionAllowed (0x180882fa0)
 *   - FX_EvaluateDamagePredictionFlags         (0x180d00020)
 *   - SchemaSystem: CTakeDamageInfo (280B), CTakeDamageResult (96B),
 *                   SummaryTakeDamageInfo_t (392B), CTakeDamageSummaryScopeGuard (32B)
 *
 * Implements:
 *   - Exact SchemaSystem memory layouts & offsets for CTakeDamageInfo, CTakeDamageResult,
 *     SummaryTakeDamageInfo_t, and CTakeDamageSummaryScopeGuard
 *   - FX_EvaluateDamagePredictionFlags bitmask packing (0x04 body, 0x08 head, 0x10 ragdoll)
 *   - RAII CTakeDamageSummaryScopeGuard batching rapid automatic-fire hits per target
 *     to prevent mid-spray view-angle prediction desyncs
 *
 * Compile: cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /WX cs2_damage_prediction_sim.cpp
 */

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <vector>

namespace cs2::prediction {

constexpr uint32_t kPredFlagBodyShotFx  = 0x04u; // +0x20 bit 2
constexpr uint32_t kPredFlagHeadShotFx  = 0x08u; // +0x20 bit 3
constexpr uint32_t kPredFlagKillRagdoll = 0x10u; // +0x20 bit 4

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// Reconstructed PredictedShotRecord_t (client.dll 0x180d00020, r13)
struct PredictedShotRecord_t {
    uint8_t  pad00[0x20]{};
    uint32_t m_nPredictionFlags = 0;      // +0x20 (0x04 | 0x08 | 0x10)
    uint8_t  pad24[0x25]{};
    bool     m_bPredictBodyShotFx = false; // +0x49
    bool     m_bPredictHeadShotFx = false; // +0x4a
    bool     m_bPredictKillRagdolls = false; // +0x4b
};

struct DamagePredictionConVars {
    bool  sv_damage_prediction_allowed = true;
    bool  cl_predict_body_shot_fx      = true;
    bool  cl_predict_head_shot_fx      = true;
    bool  cl_predict_kill_ragdolls     = true;
    float sv_maxunlag                  = 0.20f;
};

inline bool IsDamagePredictionAllowed(
    bool pawnPredictableFlag,
    const DamagePredictionConVars& cvars,
    float outgoingLatencySec = 0.02f,
    bool pawnPredictionEligible = true,
    bool isDemoOrReplay = false,
    bool replaySummaryEnabled = false) {
    if (!pawnPredictableFlag) {
        return false;
    }
    if (isDemoOrReplay) {
        return replaySummaryEnabled;
    }
    if (!cvars.sv_damage_prediction_allowed) {
        return false;
    }
    const float maxAllowedLatency = std::max(0.07f, cvars.sv_maxunlag * 0.95f);
    if (outgoingLatencySec > maxAllowedLatency) {
        return false;
    }
    return pawnPredictionEligible;
}

inline void FX_EvaluateDamagePredictionFlags(
    bool pawnPredictableFlag,
    const DamagePredictionConVars& cvars,
    PredictedShotRecord_t& outShot,
    float outgoingLatencySec = 0.02f) {

    if (!IsDamagePredictionAllowed(pawnPredictableFlag, cvars, outgoingLatencySec)) {
        outShot.m_nPredictionFlags &= ~(kPredFlagBodyShotFx | kPredFlagHeadShotFx | kPredFlagKillRagdoll);
        outShot.m_bPredictBodyShotFx = false;
        outShot.m_bPredictHeadShotFx = false;
        outShot.m_bPredictKillRagdolls = false;
        return;
    }

    outShot.m_nPredictionFlags |= (kPredFlagBodyShotFx | kPredFlagHeadShotFx | kPredFlagKillRagdoll);
    outShot.m_bPredictBodyShotFx   = cvars.cl_predict_body_shot_fx;
    outShot.m_bPredictHeadShotFx   = cvars.cl_predict_head_shot_fx;
    outShot.m_bPredictKillRagdolls = cvars.cl_predict_kill_ragdolls;
}

// Reconstructed CTakeDamageInfo (280 bytes = 0x118, Build 26879581)
struct CTakeDamageInfo {
    uint8_t  vtablePad[0x08]{};
    Vec3     m_vecDamageForce{};                      // +0x08
    Vec3     m_vecDamagePosition{};                   // +0x14
    Vec3     m_vecReportedPosition{};                 // +0x20
    Vec3     m_vecDamageDirection{};                  // +0x2c
    uint32_t m_hInflictor = 0xFFFFFFFFu;              // +0x38
    uint32_t m_hAttacker  = 0xFFFFFFFFu;              // +0x3c
    uint32_t m_hAbility   = 0xFFFFFFFFu;              // +0x40
    float    m_flDamage   = 0.0f;                     // +0x44
    float    m_flTotalledDamage = 0.0f;               // +0x48
    int32_t  m_bitsDamageType   = 0;                  // +0x4c
    int32_t  m_iDamageCustom    = 0;                  // +0x50
    int32_t  m_iAmmoType        = 0;                  // +0x54
    uint8_t  pad58[0x08]{};
    float    m_flOriginalDamage = 0.0f;               // +0x60
    bool     m_bShouldBleed     = false;              // +0x64
    bool     m_bShouldSpark     = false;              // +0x65
    uint8_t  pad66[0x0A]{};
    uint64_t m_nDamageFlags     = 0;                  // +0x70
    int32_t  m_iHitGroupId      = 0;                  // +0x78
    int32_t  m_nNumObjectsPenetrated = 0;             // +0x7c
    float    m_flFriendlyFireDamageReductionRatio = 1.0f; // +0x80
    bool     m_bStoppedBullet   = false;              // +0x84
    uint8_t  pad85[0x8B]{};
    bool     m_bInTakeDamageFlow = false;             // +0x110
    uint8_t  pad111[0x07]{};
};
static_assert(sizeof(CTakeDamageInfo) == 280, "CTakeDamageInfo must match 280-byte schema size");

// Reconstructed CTakeDamageResult (96 bytes = 0x60, Build 26879581)
struct CTakeDamageResult {
    const CTakeDamageInfo* m_pOriginatingInfo = nullptr; // +0x00
    uint8_t  pad08[0x10]{};                              // +0x08 m_DestructibleHitGroupRequests
    int32_t  m_nHealthLost = 0;                          // +0x18
    int32_t  m_nHealthBefore = 0;                        // +0x1c
    float    m_flDamageDealt = 0.0f;                     // +0x20
    float    m_flPreModifiedDamage = 0.0f;               // +0x24
    Vec3     m_vDamagePosition{};                        // +0x28
    int32_t  m_nTotalledHealthLost = 0;                  // +0x34
    float    m_flTotalledDamageDealt = 0.0f;             // +0x38
    float    m_flTotalledPreModifiedDamage = 0.0f;       // +0x3c
    float    m_flNewDamageAccumulatorValue = 0.0f;       // +0x40
    uint32_t pad44 = 0;
    uint64_t m_nDamageFlags = 0;                         // +0x48
    bool     m_bWasDamageSuppressed = false;             // +0x50
    bool     m_bSuppressFlinch = false;                  // +0x51
    uint16_t pad52 = 0;
    int32_t  m_nOverrideFlinchHitGroup = 0;              // +0x54
    uint8_t  pad58[0x08]{};
};
static_assert(sizeof(CTakeDamageResult) == 96, "CTakeDamageResult must match 96-byte schema size");

// Reconstructed SummaryTakeDamageInfo_t (392 bytes = 0x188, Build 26879581)
struct SummaryTakeDamageInfo_t {
    int32_t           nSummarisedCount = 0; // +0x00
    uint32_t          pad04 = 0;
    CTakeDamageInfo   info{};               // +0x08 (280B)
    CTakeDamageResult result{};             // +0x120 (96B)
    uint32_t          hTarget = 0xFFFFFFFFu;// +0x180 (4B)
    uint32_t          pad184 = 0;
};
static_assert(sizeof(SummaryTakeDamageInfo_t) == 392, "SummaryTakeDamageInfo_t must match 392-byte schema size");

// Reconstructed CTakeDamageSummaryScopeGuard (RAII batcher preventing mid-spray desync)
class CTakeDamageSummaryScopeGuard {
public:
    explicit CTakeDamageSummaryScopeGuard(std::vector<SummaryTakeDamageInfo_t>& outFlushed)
        : outFlushed_(outFlushed) {}

    ~CTakeDamageSummaryScopeGuard() {
        Flush();
    }

    void AccumulateHit(uint32_t targetHandle, const CTakeDamageInfo& info, const CTakeDamageResult& res) {
        for (auto& entry : m_vecSummaries) {
            if (entry.hTarget == targetHandle) {
                entry.nSummarisedCount += 1;
                entry.info.m_flTotalledDamage += info.m_flDamage;
                entry.result.m_nTotalledHealthLost += res.m_nHealthLost;
                entry.result.m_flTotalledDamageDealt += res.m_flDamageDealt;
                entry.result.m_flTotalledPreModifiedDamage += res.m_flPreModifiedDamage;
                return;
            }
        }
        SummaryTakeDamageInfo_t s{};
        s.nSummarisedCount = 1;
        s.hTarget = targetHandle;
        s.info = info;
        s.info.m_flTotalledDamage = info.m_flDamage;
        s.result = res;
        s.result.m_nTotalledHealthLost = res.m_nHealthLost;
        s.result.m_flTotalledDamageDealt = res.m_flDamageDealt;
        s.result.m_flTotalledPreModifiedDamage = res.m_flPreModifiedDamage;
        m_vecSummaries.push_back(s);
    }

    void Flush() {
        for (const auto& entry : m_vecSummaries) {
            outFlushed_.push_back(entry);
        }
        m_vecSummaries.clear();
    }

private:
    std::vector<SummaryTakeDamageInfo_t> m_vecSummaries; // +0x08
    std::vector<SummaryTakeDamageInfo_t>& outFlushed_;
};

} // namespace cs2::prediction

int main() {
    using namespace cs2::prediction;

    std::cout << "=================================================================\n";
    std::cout << " CS2 Client Damage Prediction & Scope Guard Simulator (26879581)\n";
    std::cout << "=================================================================\n";

    // 1. Test FX_EvaluateDamagePredictionFlags (0x180d00020)
    DamagePredictionConVars cvars{};
    PredictedShotRecord_t shotAllowed{};
    FX_EvaluateDamagePredictionFlags(true, cvars, shotAllowed);
    assert(shotAllowed.m_nPredictionFlags == (kPredFlagBodyShotFx | kPredFlagHeadShotFx | kPredFlagKillRagdoll));
    assert(shotAllowed.m_bPredictBodyShotFx && shotAllowed.m_bPredictHeadShotFx && shotAllowed.m_bPredictKillRagdolls);
    std::cout << "[Test 1] FX_EvaluateDamagePredictionFlags (Allowed): flags=0x"
              << std::hex << shotAllowed.m_nPredictionFlags << std::dec << " [PASS]\n";

    // Disabled by server ConVar sv_damage_prediction_allowed = 0
    cvars.sv_damage_prediction_allowed = false;
    PredictedShotRecord_t shotBlocked{};
    FX_EvaluateDamagePredictionFlags(true, cvars, shotBlocked);
    assert(shotBlocked.m_nPredictionFlags == 0 && !shotBlocked.m_bPredictBodyShotFx);
    std::cout << "[Test 2] Server sv_damage_prediction_allowed=0 Gate: [PASS]\n";

    // Disabled when outgoing latency exceeds max(0.07f, sv_maxunlag * 0.95f)
    cvars.sv_damage_prediction_allowed = true;
    PredictedShotRecord_t shotHighPing{};
    FX_EvaluateDamagePredictionFlags(true, cvars, shotHighPing, 0.25f);
    assert(shotHighPing.m_nPredictionFlags == 0 && !shotHighPing.m_bPredictBodyShotFx);
    std::cout << "[Test 3] High-Latency Gate (> max(70ms, 0.95*sv_maxunlag)): [PASS]\n";

    // 2. Test CTakeDamageSummaryScopeGuard RAII multi-pellet / mid-spray batching
    std::vector<SummaryTakeDamageInfo_t> flushed;
    {
        CTakeDamageSummaryScopeGuard guard(flushed);
        CTakeDamageInfo d1{}; d1.m_flDamage = 27.0f; d1.m_iHitGroupId = 2; // chest
        CTakeDamageResult r1{}; r1.m_nHealthLost = 27; r1.m_flDamageDealt = 27.0f;
        guard.AccumulateHit(0x00010005u, d1, r1);

        CTakeDamageInfo d2{}; d2.m_flDamage = 108.0f; d2.m_iHitGroupId = 1; // head
        CTakeDamageResult r2{}; r2.m_nHealthLost = 73; r2.m_flDamageDealt = 108.0f;
        guard.AccumulateHit(0x00010005u, d2, r2);
    } // ~CTakeDamageSummaryScopeGuard flushes automatically

    assert(flushed.size() == 1);
    assert(flushed[0].nSummarisedCount == 2);
    assert(flushed[0].result.m_nTotalledHealthLost == 100);
    assert(std::abs(flushed[0].info.m_flTotalledDamage - 135.0f) < 1e-4f);
    std::cout << "[Test 3] CTakeDamageSummaryScopeGuard RAII Batching (count="
              << flushed[0].nSummarisedCount << ", totalledHealthLost="
              << flushed[0].result.m_nTotalledHealthLost << "): [PASS]\n";

    std::cout << "\n[PASS] All Client Damage Prediction & Scope Guard invariants verified.\n";
    return 0;
}
