/**
 * cs2_objective_radial_sim.cpp
 * Clean-Room C++20 Reconstruction of Source 2 Timed Objective & Volumetric Shockwave Attenuation
 *
 * Reversed from server.dll (Build 26879581):
 *   - CPlantedC4::ActivateSetTimerLength (0x1809f4100)
 *   - CPlantedC4::C4Think                (0x1809f4e40)
 *   - CPlantedC4::ShockwaveUpdate        (0x1809fbf50)
 *   - CMapBombBlastData::SampleKDTree    (0x180a3de10)
 *
 * Implements:
 *   - CPlantedC4 schema state machine (0xf58 timer, 0xa9c blow time, 0xf6c/0xf70 defuse, 0.05s hold timeout)
 *   - 3,000 u/s expanding shockwave shell over 10.0s with +0.2s acoustic preview shell
 *   - Pre-baked CVertexKDTree volumetric blast field lookup (uint16 damage [0, 1800], 8-bit packed pitch/yaw)
 *   - Directional facing multiplier: 0.53f - clamp((dot(dir, viewDir) + 1.0f) * 0.5f, 0, 1) * 0.06f
 *   - Aim punch pitch kick (-10.0f - clamp(dmg / 100.0f, 0, 1) * 10.0f) & 50.0f impulse scaling
 *
 * Compile: cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /WX cs2_objective_radial_sim.cpp
 */

#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <numbers>
#include <vector>

namespace cs2::objective {

constexpr float kShockwaveSpeed     = 3000.0f; // FUN_1809f8760: t * 3000.0f
constexpr float kShockwaveDuration  = 10.0f;   // 10.0s expansion window
constexpr float kShockwaveLeadTime  = 0.2f;    // +0.2s acoustic preview shell
constexpr float kDefuseHoldTimeout  = 0.05f;   // 0x3d4ccccd: m_fLastDefuseTime + 0.05f
constexpr float kBeepInterval       = 0.5f;    // 0x3f000000: bomb_beep cadence
constexpr float kThinkInterval      = 0.25f;   // 0x3e800000: idle C4Think interval
constexpr float kWarningThreshold   = 3.0f;    // 0x40400000: final 3.0s warning
constexpr float kProtectedMult      = 0.45f;   // 0x3ee66666: pawn+0x408 protection flag

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float DistSq(const Vec3& a, const Vec3& b) {
    const Vec3 d = a - b;
    return Dot(d, d);
}

inline Vec3 AngleVectorsForward(float pitchDeg, float yawDeg) {
    const float degToRad = std::numbers::pi_v<float> / 180.0f;
    const float sp = std::sin(pitchDeg * degToRad);
    const float cp = std::cos(pitchDeg * degToRad);
    const float sy = std::sin(yawDeg * degToRad);
    const float cy = std::cos(yawDeg * degToRad);
    return {cp * cy, cp * sy, -sp};
}

// Reconstructed 4-byte packed CVertexKDTree blast sample
struct PackedBlastSample_t {
    Vec3     vertexPos{};
    uint16_t rawDamage = 0;   // Clamped to [0, 1800] (0x44e10000)
    uint8_t  packedPitch = 0; // (byte / 255.0f) * 360.0f
    uint8_t  packedYaw = 0;   // (byte / 255.0f) * 360.0f
};

// Reconstructed CMapBombBlastData::SampleKDTree (0x180a3de10)
struct BlastSampleResult_t {
    uint8_t clampedDamage = 0; // [0, 255]
    Vec3    shockwaveDir{};
};

inline BlastSampleResult_t SampleKDTreeBlastField(
    const std::vector<PackedBlastSample_t>& kdVertices,
    const Vec3& targetOrigin) {

    const PackedBlastSample_t* nearest = nullptr;
    float bestDistSq = std::numeric_limits<float>::max();
    for (const auto& v : kdVertices) {
        const float d2 = DistSq(v.vertexPos, targetOrigin);
        if (d2 < bestDistSq) {
            bestDistSq = d2;
            nearest = &v;
        }
    }
    if (!nearest) return {};

    const uint16_t dmg1800 = std::min<uint16_t>(nearest->rawDamage, 1800);
    const uint8_t dmgByte = static_cast<uint8_t>(std::min<uint16_t>(dmg1800, 255));
    const float pitch = (static_cast<float>(nearest->packedPitch) / 255.0f) * 360.0f;
    const float yaw   = (static_cast<float>(nearest->packedYaw) / 255.0f) * 360.0f;

    return {dmgByte, AngleVectorsForward(pitch, yaw)};
}

// Reconstructed FUN_1809f9ee0 + FUN_1809ef670 directional facing attenuation & punch
struct ShockwaveImpact_t {
    uint8_t finalDamage = 0;
    float   aimPunchPitch = 0.0f;
    Vec3    impulse{};
};

inline ShockwaveImpact_t EvaluateShockwaveImpact(
    uint8_t baseDamage,
    const Vec3& shockwaveDir,
    const Vec3& targetViewDir,
    bool hasProtectionFlag) {

    uint8_t dmg = baseDamage;
    if (dmg < 100) {
        if (hasProtectionFlag) {
            dmg = static_cast<uint8_t>(std::round(static_cast<float>(dmg) * kProtectedMult));
        }
        const float dotVal = Dot(shockwaveDir, targetViewDir);
        const float t = std::clamp((dotVal + 1.0f) * 0.5f, 0.0f, 1.0f);
        const float facingMult = 0.53f - t * 0.06f; // 0.47 facing toward, 0.53 facing away
        dmg = static_cast<uint8_t>(std::round(static_cast<float>(dmg) * facingMult));
    }

    const float dmgF = static_cast<float>(dmg);
    const float punchNorm = std::clamp(dmgF / 100.0f, 0.0f, 1.0f);
    const float aimPunchPitch = -10.0f - punchNorm * 10.0f;
    const Vec3 impulse = shockwaveDir * (dmgF * 50.0f);

    return {dmg, aimPunchPitch, impulse};
}

// Reconstructed CPlantedC4 schema state (Build 26879581)
struct CPlantedC4State {
    bool     m_bBombTicking      = false; // +0xa98
    float    m_flC4Blow          = 0.0f;  // +0xa9c
    int32_t  m_nBombSite         = 0;     // +0xaa0
    bool     m_bHasExploded      = false; // +0xf54
    bool     m_bBombDefused      = false; // +0xf55
    float    m_flTimerLength     = 40.0f; // +0xf58
    bool     m_bBeingDefused     = false; // +0xf5c
    float    m_fLastDefuseTime   = 0.0f;  // +0xf64
    float    m_flDefuseLength    = 10.0f; // +0xf6c
    float    m_flDefuseCountDown = 0.0f;  // +0xf70
    uint32_t m_hBombDefuser      = 0xFFFFFFFFu; // +0xf74
    float    m_flNextBeep        = 0.0f;  // +0xf84
    bool     m_bWarningTriggered = false; // +0xf7c

    void ActivateSetTimerLength(float curtime, float timerLength) {
        assert(timerLength >= 0.0f);
        m_flTimerLength = timerLength;
        m_flC4Blow = curtime + timerLength;
        m_bBombTicking = true;
        m_flNextBeep = curtime + 0.1f;
    }

    void BeginResolution(float curtime, uint32_t defuserHandle, bool hasKit) {
        m_bBeingDefused = true;
        m_hBombDefuser = defuserHandle;
        m_fLastDefuseTime = curtime;
        m_flDefuseLength = hasKit ? 5.0f : 10.0f;
        m_flDefuseCountDown = curtime + m_flDefuseLength;
    }

    void HoldResolution(float curtime) {
        if (m_bBeingDefused) {
            m_fLastDefuseTime = curtime;
        }
    }

    // Returns true if a bomb_beep event fired this tick
    bool C4Think(float curtime) {
        if (m_bHasExploded || !m_bBombTicking || m_bBombDefused) return false;

        // 50ms defuse hold timeout (0x3d4ccccd)
        if (m_bBeingDefused && curtime > m_fLastDefuseTime + kDefuseHoldTimeout) {
            m_bBeingDefused = false;
            m_hBombDefuser = 0xFFFFFFFFu;
        }

        // Defuse completion check
        if (m_bBeingDefused && curtime >= m_flDefuseCountDown) {
            m_bBombDefused = true;
            m_bBombTicking = false;
            return false;
        }

        // Expiration check
        if (curtime >= m_flC4Blow) {
            m_bHasExploded = true;
            m_bBombTicking = false;
            return false;
        }

        // 3.0s final warning check
        if (!m_bWarningTriggered && (m_flC4Blow - curtime) <= kWarningThreshold) {
            m_bWarningTriggered = true;
        }

        // 0.5s bomb_beep cadence
        if (curtime >= m_flNextBeep) {
            m_flNextBeep = curtime + kBeepInterval;
            return true;
        }
        return false;
    }
};

} // namespace cs2::objective

int main() {
    using namespace cs2::objective;

    std::cout << "=================================================================\n";
    std::cout << " CS2 Timed Objective & Shockwave KDTree Simulator (26879581)\n";
    std::cout << "=================================================================\n";

    // 1. Test CPlantedC4 lifecycle & 50ms defuse hold timeout
    CPlantedC4State c4;
    c4.ActivateSetTimerLength(10.0f, 40.0f);
    assert(c4.m_bBombTicking && c4.m_flC4Blow == 50.0f);

    c4.BeginResolution(42.0f, 0x00010002u, true); // 5.0s kit -> completes at 47.0s
    assert(c4.m_bBeingDefused && c4.m_flDefuseCountDown == 47.0f);

    // Release hold at 42.1s -> timeout triggers at > 42.15s
    c4.HoldResolution(42.10f);
    c4.C4Think(42.16f);
    assert(!c4.m_bBeingDefused && c4.m_hBombDefuser == 0xFFFFFFFFu);
    std::cout << "[Test 1] 50ms Defuse Hold Timeout (0x3d4ccccd): [PASS]\n";

    // Re-engage at 44.0s with kit -> completes at 49.0s (< 50.0s blow)
    c4.BeginResolution(44.0f, 0x00010002u, true);
    for (float t = 44.0f; t <= 49.05f; t += 0.015625f) {
        c4.HoldResolution(t);
        c4.C4Think(t);
    }
    assert(c4.m_bBombDefused && !c4.m_bHasExploded);
    std::cout << "[Test 2] 5.0s Kit Resolution Before 50.0s Expiration: [PASS]\n";

    // 2. Test 3,000 u/s Shockwave Shell & CVertexKDTree Volumetric Sampling
    std::vector<PackedBlastSample_t> kdField = {
        {{100.0f, 0.0f, 0.0f}, 240, 0, 0},       // Close to site: 240 dmg, +X dir
        {{900.0f, 0.0f, 0.0f}, 60,  0, 0},       // Mid-range behind cover: 60 dmg
        {{1900.0f, 0.0f, 0.0f}, 0,  0, 0}        // Far edge: 0 dmg
    };

    const float tSinceBlow = 1.25f; // 0.25s into shockwave shell (R_inner = 750u, R_outer = 1350u)
    const float tShell = tSinceBlow - 1.0f;
    const float rInner = tShell * kShockwaveSpeed;
    const float rOuter = (tShell + kShockwaveLeadTime) * kShockwaveSpeed;
    assert(std::abs(rInner - 750.0f) < 1e-3f && std::abs(rOuter - 1350.0f) < 1e-3f);

    const auto sampleMid = SampleKDTreeBlastField(kdField, {895.0f, 0.0f, 0.0f});
    const auto impactFacing = EvaluateShockwaveImpact(sampleMid.clampedDamage, sampleMid.shockwaveDir, {1.0f, 0.0f, 0.0f}, false);
    const auto impactAway   = EvaluateShockwaveImpact(sampleMid.clampedDamage, sampleMid.shockwaveDir, {-1.0f, 0.0f, 0.0f}, false);

    // Facing toward (+1,0,0) -> dot=1 -> 0.47x (60 * 0.47 = 28)
    // Facing away (-1,0,0) -> dot=-1 -> 0.53x (60 * 0.53 = 32)
    assert(impactFacing.finalDamage == 28 && impactAway.finalDamage == 32);
    std::cout << "[Test 3] Shockwave Shell (R_inner=" << rInner << "u, R_outer=" << rOuter << "u): [PASS]\n";
    std::cout << "[Test 4] CVertexKDTree Facing Attenuation (Facing=28 vs Away=32): [PASS]\n";
    std::cout << "         AimPunch Pitch=" << std::fixed << std::setprecision(2) << impactFacing.aimPunchPitch
              << " deg | Impulse=(" << impactFacing.impulse.x << ", " << impactFacing.impulse.y << ", " << impactFacing.impulse.z << ")\n";

    std::cout << "\n[PASS] All Timed Objective & Shockwave Attenuation invariants verified.\n";
    return 0;
}
