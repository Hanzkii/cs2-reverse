//===========================================================================//
// Valve Source 2 Engine - Standalone C++20 Verification Simulator
// Subsystem: CShadowAtlas Tile Cache, Quadtree/2D Packing & LRU Eviction
// Target Binary: scenesystem.dll (Build 26879581 / 27045800)
//===========================================================================//

#include "../../game/scenesystem/shadow_atlas.cpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace cs2::scenesystem;

    // Small 256x256 atlas (max 128x128 tile, 32px alignment) to exercise LRU eviction
    CShadowAtlas atlas(256, 256, 128, 32);

    ShadowTileKey_t k1{0x1001, 0xAAAA, 0xBBBB, 0};
    ShadowTileKey_t k2{0x1002, 0xCCCC, 0xDDDD, 0};
    ShadowTileKey_t k3{0x1003, 0xEEEE, 0xFFFF, 0};
    ShadowTileKey_t k4{0x1004, 0x1111, 0x2222, 0};
    ShadowTileKey_t k5{0x1005, 0x3333, 0x4444, 0};

    ShadowAtlasRect_t r{};
    bool reused = false;

    // Frame 1: Fill all four 128x128 quadrants of the 256x256 atlas
    assert(atlas.AllocateTile(k1, 128, 128, r, reused) && !reused);
    assert(atlas.AllocateTile(k2, 128, 128, r, reused) && !reused);
    assert(atlas.AllocateTile(k3, 128, 128, r, reused) && !reused);
    assert(atlas.AllocateTile(k4, 128, 128, r, reused) && !reused);
    assert(atlas.ActiveTileCount() == 4);

    // Frame 2: Touch k2, k3, k4 so k1 becomes the oldest LRU (lastUsedFrame = 1)
    atlas.BeginFrame();
    assert(atlas.AllocateTile(k2, 128, 128, r, reused) && !reused);
    assert(atlas.AllocateTile(k3, 128, 128, r, reused) && !reused);
    assert(atlas.AllocateTile(k4, 128, 128, r, reused) && !reused);

    // Frame 3: Allocate k5 (128x128) -> must evict k1 (oldest frame 1)
    atlas.BeginFrame();
    assert(atlas.AllocateTile(k5, 128, 128, r, reused));
    assert(atlas.FreedLruThisFrame() == 1);
    assert(atlas.ActiveTileCount() == 4);

    // Same-frame cache reuse check
    assert(atlas.AllocateTile(k5, 128, 128, r, reused) && reused);

    std::cout << "[PASS] cs2_shadow_atlas_sim: active=" << atlas.ActiveTileCount()
              << " freedLru=" << atlas.FreedLruThisFrame()
              << " k5=(" << r.m_nX << "," << r.m_nY << " " << r.m_nWidth << "x" << r.m_nHeight << ")\n";
    return 0;
}
