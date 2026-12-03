//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Shadow Atlas & GPU Light Binner
// Target Binary: scenesystem.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace cs2::scenesystem {

inline constexpr int32_t kMinShadowTileSize        = 32;   // 0x20 px minimum
inline constexpr int32_t kDefaultFogAtlasSize      = 2048; // 0x800 px
inline constexpr int32_t kDefaultFogTileSize       = 32;   // 0x20 px
inline constexpr int32_t kDefaultMaxFilterRadius   = 3;

struct ShadowTileKey_t {
    uint64_t m_nLightId       = 0; // +0x00 (light pointer / handle)
    uint64_t m_nBoundsHashLo  = 0; // +0x08
    uint64_t m_nBoundsHashHi  = 0; // +0x10
    uint8_t  m_nCascadeIndex  = 0; // +0x18 (0..3 for CSM)
};

struct ShadowAtlasRect_t {
    uint32_t m_nHandle = 0; // 0 = invalid, 1-based rect handle
    uint16_t m_nX      = 0;
    uint16_t m_nY      = 0;
    uint16_t m_nWidth  = 0;
    uint16_t m_nHeight = 0;
};

struct ShadowAtlasCacheEntry_t {
    ShadowTileKey_t   m_Key{};
    ShadowAtlasRect_t m_Rect{};
    int32_t           m_nLastUsedFrame = 0; // +0x2c
    uint16_t          m_nHitCount      = 0; // +0x4a
    bool              m_bStaleReplaced = false; // +0x49
};

class CShadowAtlas {
public:
    CShadowAtlas(int32_t atlasWidth = 2048, int32_t atlasHeight = 2048,
                 int32_t maxTileSize = 1024, int32_t alignment = 32);

    void BeginFrame() noexcept {
        ++m_nCurrentFrame;
        m_nFailedThisFrame = 0;
        m_nFreedLruThisFrame = 0;
    }

    // Reconstructed from scenesystem.dll @ 0x180153e90
    bool AllocateTile(
        const ShadowTileKey_t& key,
        int32_t reqWidth,
        int32_t reqHeight,
        ShadowAtlasRect_t& outRect,
        bool& outReusedSameFrame) noexcept;

    int32_t CurrentFrame() const noexcept { return m_nCurrentFrame; }
    int32_t ActiveTileCount() const noexcept { return static_cast<int32_t>(m_Entries.size()); }
    int32_t FailedThisFrame() const noexcept { return m_nFailedThisFrame; }
    int32_t FreedLruThisFrame() const noexcept { return m_nFreedLruThisFrame; }

private:
    // Reconstructed from scenesystem.dll @ 0x180154170
    ShadowAtlasRect_t PackOrEvictTile(int32_t width, int32_t height) noexcept;
    bool TryPackRect(int32_t w, int32_t h, ShadowAtlasRect_t& outRect) noexcept;
    bool EvictOldestLru() noexcept;

    int32_t m_nAtlasWidth        = 2048;
    int32_t m_nAtlasHeight       = 2048;
    int32_t m_nMaxTileWidth      = 1024;
    int32_t m_nMaxTileHeight     = 1024;
    int32_t m_nAlignment         = 32;
    int32_t m_nCurrentFrame      = 1;
    int32_t m_nFailedThisFrame   = 0;
    int32_t m_nFreedLruThisFrame = 0;
    uint32_t m_nNextHandle       = 1;

    std::vector<ShadowAtlasCacheEntry_t> m_Entries;
};

} // namespace cs2::scenesystem
