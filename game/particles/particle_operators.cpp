//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Particle Collection SoA Chunks & Force Operators (VTable Slot 34)
// Target Binary: particles.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "particle_operators.h"

#include <cmath>

namespace cs2::particles {

namespace {

// Matches particles.dll SIMD rsqrt + 1 Newton-Raphson iteration: 0.5 * r * (3.0 - x * r * r)
inline float FastInvSqrtNR(float x) noexcept {
    if (x <= 1e-12f) {
        return 0.0f;
    }
    const float r = 1.0f / std::sqrt(x);
    return r * (3.0f - x * r * r) * 0.5f;
}

} // namespace

// Reconstructed from particles.dll @ 0x180110560 (C_OP_TwistAroundAxis::Operate, VTable slot 34)
void OperateTwistAroundAxis4Wide(
    const TwistAroundAxisParams_t& params,
    const ParticleSoaVec3Chunk_t* posChunks,
    ParticleSoaVec3Chunk_t* forceAccumChunks,
    uint32_t numChunks,
    float dt) noexcept {
    const float ax = params.m_vTwistAxis[0];
    const float ay = params.m_vTwistAxis[1];
    const float az = params.m_vTwistAxis[2];
    const float axisInvLen = FastInvSqrtNR(ax * ax + ay * ay + az * az);
    const float ux = ax * axisInvLen;
    const float uy = ay * axisInvLen;
    const float uz = az * axisInvLen;

    const float scale = dt * params.m_flForceScale;
    constexpr float kEpsSq = 1e-8f;

    for (uint32_t c = 0; c < numChunks; ++c) {
        const auto& pos = posChunks[c];
        auto& out = forceAccumChunks[c];

        for (int lane = 0; lane < 4; ++lane) {
            const float dx = pos.x[lane] - params.m_vOrigin[0];
            const float dy = pos.y[lane] - params.m_vOrigin[1];
            const float dz = pos.z[lane] - params.m_vOrigin[2];
            const float distSq = dx * dx + dy * dy + dz * dz;
            if (distSq <= kEpsSq) {
                continue;
            }

            const float invDist = FastInvSqrtNR(distSq);
            const float nx = dx * invDist;
            const float ny = dy * invDist;
            const float nz = dz * invDist;

            // Project out axial component: perp = d_hat - u * dot(d_hat, u)
            const float dotAxis = nx * ux + ny * uy + nz * uz;
            const float px = nx - ux * dotAxis;
            const float py = ny - uy * dotAxis;
            const float pz = nz - uz * dotAxis;
            const float perpSq = px * px + py * py + pz * pz;
            if (perpSq <= kEpsSq) {
                continue;
            }

            const float invPerp = FastInvSqrtNR(perpSq);
            const float phx = px * invPerp;
            const float phy = py * invPerp;
            const float phz = pz * invPerp;

            // Tangential twist force: cross(perp_hat, axis_hat) * (dt * m_flForceScale)
            out.x[lane] += (phy * uz - phz * uy) * scale;
            out.y[lane] += (phz * ux - phx * uz) * scale;
            out.z[lane] += (phx * uy - phy * ux) * scale;
        }
    }
}

} // namespace cs2::particles
