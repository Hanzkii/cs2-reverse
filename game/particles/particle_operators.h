//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Particle Collection SoA Chunks & Force Operators (VTable Slot 34)
// Target Binary: particles.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace cs2::particles {

// 4-wide SoA position chunk matching particles.dll m_vXYZ (+0x2d8, 48 bytes/chunk)
struct alignas(16) ParticleSoaVec3Chunk_t {
    float x[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float y[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float z[4] = {0.0f, 0.0f, 0.0f, 0.0f};
};
static_assert(sizeof(ParticleSoaVec3Chunk_t) == 0x30);

// C_OP_TwistAroundAxis (VTable 0x1804e9c60, Operate @ slot 34 = 0x180110560)
struct TwistAroundAxisParams_t {
    float m_vTwistAxis[3] = {0.0f, 0.0f, 1.0f};
    float m_vOrigin[3]    = {0.0f, 0.0f, 0.0f};
    float m_flForceScale  = 120.0f; // +0x1f0
    bool  m_bLocalSpace   = false;  // +0x200
};

// Reconstructed from particles.dll @ 0x180110560
void OperateTwistAroundAxis4Wide(
    const TwistAroundAxisParams_t& params,
    const ParticleSoaVec3Chunk_t* posChunks,
    ParticleSoaVec3Chunk_t* forceAccumChunks,
    uint32_t numChunks,
    float dt) noexcept;

} // namespace cs2::particles
