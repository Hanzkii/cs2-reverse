//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: SceneSystem Shadow Atlas & GPU Light Binner
// Target Binary: scenesystem.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "shadow_atlas.h"

#include <algorithm>

namespace cs2::scenesystem {

namespace {

inline int32_t AlignUp(int32_t val, int32_t align) noexcept {
    if (val <= 0 || align <= 1) {
        return align;
    }
    if ((align & (align - 1)) == 0) {
        return (val + align - 1) & ~(align - 1);
    }
    const int32_t rem = (val + align - 1) % align;
    return (val + align - 1) - rem;
}

inline bool RectsOverlap(const ShadowAtlasRect_t& a, uint16_t bx, uint16_t by, uint16_t bw, uint16_t bh) noexcept {
    return !(bx + bw <= a.m_nX || a.m_nX + a.m_nWidth <= bx ||
             by + bh <= a.m_nY || a.m_nY + a.m_nHeight <= by);
}

} // namespace

CShadowAtlas::CShadowAtlas(int32_t atlasWidth, int32_t atlasHeight,
                           int32_t maxTileSize, int32_t alignment)
    : m_nAtlasWidth(atlasWidth)
    , m_nAtlasHeight(atlasHeight)
    , m_nMaxTileWidth(maxTileSize)
    , m_nMaxTileHeight(maxTileSize)
    , m_nAlignment(alignment) {}

bool CShadowAtlas::TryPackRect(int32_t w, int32_t h, ShadowAtlasRect_t& outRect) noexcept {
    if (w > m_nAtlasWidth || h > m_nAtlasHeight) {
        return false;
    }
    const uint16_t uw = static_cast<uint16_t>(w);
    const uint16_t uh = static_cast<uint16_t>(h);
    const int32_t step = std::max<int32_t>(m_nAlignment, 32);

    for (int32_t y = 0; y + h <= m_nAtlasHeight; y += step) {
        for (int32_t x = 0; x + w <= m_nAtlasWidth; x += step) {
            const uint16_t ux = static_cast<uint16_t>(x);
            const uint16_t uy = static_cast<uint16_t>(y);
            bool collides = false;
            for (const auto& e : m_Entries) {
                if (RectsOverlap(e.m_Rect, ux, uy, uw, uh)) {
                    collides = true;
                    break;
                }
            }
            if (!collides) {
                outRect = {m_nNextHandle++, ux, uy, uw, uh};
                return true;
            }
        }
    }
    return false;
}

bool CShadowAtlas::EvictOldestLru() noexcept {
    int32_t bestIdx = -1;
    int32_t oldestFrame = m_nCurrentFrame - 1;
    for (int32_t i = 0; i < static_cast<int32_t>(m_Entries.size()); ++i) {
        if (m_Entries[static_cast<std::size_t>(i)].m_nLastUsedFrame < oldestFrame) {
            oldestFrame = m_Entries[static_cast<std::size_t>(i)].m_nLastUsedFrame;
            bestIdx = i;
        }
    }
    if (bestIdx < 0) {
        return false;
    }
    // Swap-with-last eviction matching scenesystem.dll @ 0x1801544a0
    if (bestIdx != static_cast<int32_t>(m_Entries.size()) - 1) {
        m_Entries[static_cast<std::size_t>(bestIdx)] = m_Entries.back();
    }
    m_Entries.pop_back();
    ++m_nFreedLruThisFrame;
    return true;
}

ShadowAtlasRect_t CShadowAtlas::PackOrEvictTile(int32_t width, int32_t height) noexcept {
    const int32_t alignedW = AlignUp(width, m_nAlignment);
    const int32_t alignedH = AlignUp(height, m_nAlignment);

    const std::size_t maxAttempts = m_Entries.size() + 1;
    for (std::size_t attempt = 0; attempt < maxAttempts; ++attempt) {
        ShadowAtlasRect_t rect{};
        if (TryPackRect(alignedW, alignedH, rect)) {
            return rect;
        }
        if (!EvictOldestLru()) {
            break;
        }
    }
    return ShadowAtlasRect_t{};
}

bool CShadowAtlas::AllocateTile(
    const ShadowTileKey_t& key,
    int32_t reqWidth,
    int32_t reqHeight,
    ShadowAtlasRect_t& outRect,
    bool& outReusedSameFrame) noexcept {
    outReusedSameFrame = false;
    bool staleSameLight = false;

    if (key.m_nLightId != 0) {
        for (auto& entry : m_Entries) {
            if (entry.m_Key.m_nLightId == key.m_nLightId &&
                entry.m_Key.m_nBoundsHashLo == key.m_nBoundsHashLo &&
                entry.m_Key.m_nBoundsHashHi == key.m_nBoundsHashHi &&
                entry.m_Key.m_nCascadeIndex == key.m_nCascadeIndex) {
                outRect = entry.m_Rect;
                outReusedSameFrame = (entry.m_nLastUsedFrame == m_nCurrentFrame);
                entry.m_nLastUsedFrame = m_nCurrentFrame;
                ++entry.m_nHitCount;
                return true;
            }
            if (entry.m_Key.m_nLightId == key.m_nLightId &&
                entry.m_Key.m_nCascadeIndex == key.m_nCascadeIndex) {
                staleSameLight = true;
            }
        }
    }

    const int32_t w = std::clamp(reqWidth, kMinShadowTileSize, m_nMaxTileWidth);
    const int32_t h = std::clamp(reqHeight, kMinShadowTileSize, m_nMaxTileHeight);

    ShadowAtlasRect_t packed = PackOrEvictTile(w, h);
    if (packed.m_nHandle == 0) {
        ++m_nFailedThisFrame;
        return false;
    }

    ShadowAtlasCacheEntry_t entry{};
    entry.m_Key = key;
    entry.m_Rect = packed;
    entry.m_nLastUsedFrame = m_nCurrentFrame;
    entry.m_nHitCount = 1;
    entry.m_bStaleReplaced = staleSameLight;
    m_Entries.push_back(entry);

    outRect = packed;
    return true;
}

} // namespace cs2::scenesystem
