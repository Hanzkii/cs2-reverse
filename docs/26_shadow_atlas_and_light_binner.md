# 26. Shadow Atlas & GPU Light Binner (`scenesystem.dll`)

> **Binary Target:** `scenesystem.dll` (Build `26879581` / `27045800`)  
> **Primary Entry Points:** `CGpuLightBinner::CGpuLightBinner` (`0x1801c2030`), `CSceneSystem::InitGpuLightBinner` (`0x1800e5a00`), `CShadowAtlas::AllocateTile` (`0x180153e90`), `CShadowAtlas::PackOrEvictTile` (`0x180154170`)  
> **C++20 SDK:** [game/scenesystem/shadow_atlas.h](../game/scenesystem/shadow_atlas.h) | **Simulator:** [cs2_shadow_atlas_sim.cpp](simulators/cs2_shadow_atlas_sim.cpp)

---

## 1. `CGpuLightBinner` & `gameinfo.gi` Budgets (`0x1801c2030`, `0x1800e5a00`)

During scene initialization, `CSceneSystem::InitGpuLightBinner` allocates `64 KB` + `192 KB` `CUtlScratchMemoryPool` backing buffers, while `CGpuLightBinner::CGpuLightBinner` parses `gameinfo.gi` keys and precomputes a 6-point hexagonal sampling ring ($\cos(i\pi/6), \sin(i\pi/6)$ for $i \in [0, 5]$):

- `FogCachedShadowAtlasWidth` / `Height`: default `2048` (`0x800`)
- `FogCachedShadowTileSize`: default `32` (`0x20`)
- `FogCachedShadowTileMaxFilterRadius`: default `3`

---

## 2. `CShadowAtlas` Tile Cache & LRU Eviction (`0x180153e90`, `0x180154170`)

```mermaid
flowchart TD
    A["CShadowAtlas::AllocateTile(key, w, h)"] --> B["Acquire CAtomicMutex (+0xc8)"]
    B --> C{"25B ShadowTileKey_t match?"}
    C -- Hit --> D["Stamp m_nLastUsedFrame (+0x2c), ++hitCount"]
    C -- Miss --> E["Clamp [w, h] to [32, maxTile]"]
    E --> F["PackOrEvictTile: align to tileAlignment"]
    F --> G{"Buddy Quadtree / 2D Rect fits?"}
    G -- Yes --> H["Insert 0x68-byte entry & return ShadowAtlasRect_t"]
    G -- No --> I["Evict oldest m_nLastUsedFrame < curFrame - 1 (swap-last)"]
    I -- Evicted --> G
    I -- None eligible --> J["++m_nFailedThisFrame (+0xf8) & return false"]
```

- **Minimum Tile Size**: `32 x 32` px (`0x20`), clamped up to `atlas + 0x98` / `+0x9c`.
- **Cache Entry Stride**: `0x68` (`104`) bytes per cached tile, keyed by light pointer, bounds hash, and cascade index (`CSM0..CSM3`).
- **LRU Eviction**: Scans entries for the oldest `m_nLastUsedFrame < currentFrame - 1`, performs swap-with-last removal, increments `m_nFreedLruThisFrame` (`+0xfc`), and retries packing.
