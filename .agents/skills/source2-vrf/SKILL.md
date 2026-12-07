---
name: source2-vrf
description: Reference for ValveResourceFormat (VRF) and Source 2 Viewer (s2v.app) compiled resource formats (.vpk, .vwrld_c, .vwnod_c, .vmdl_c, .vmesh_c, .vphys_c, .vents_c, .vmat_c, .vtex_c, KV3/NTRO). Use when parsing CS2 map/world/physics assets or cross-checking clean-room C++20 loaders against VRF.
---

# ValveResourceFormat (VRF) & Source 2 Viewer (`s2v.app`) Reference

- **Upstream Repository**: https://github.com/ValveResourceFormat/ValveResourceFormat
- **Web Viewer / Docs**: https://s2v.app/

## 1. Source 2 Compiled Resource Container (`*_c`)
Every compiled Source 2 asset (`.vwrld_c`, `.vmdl_c`, `.vmesh_c`, `.vphys_c`, `.vents_c`, `.vmat_c`, `.vtex_c`) shares the `Resource` header:
1. `uint32_t file_size` (`+0x00`), `uint16_t header_version` (`12` / `0x0C`), `uint16_t resource_version`
2. `uint32_t block_offset` (`+0x08`, relative), `uint32_t block_count` (`+0x0C`)
3. **Block Table Entries** (`12` bytes each: `char type[4]`, `int32_t offset` relative to entry, `int32_t size`):
   - `RERL` — External resource reference table (64-bit resource IDs + path strings).
   - `REDI` / `RED2` — Resource edit info / KV3 metadata.
   - `NTRO` — Legacy introspection schema table.
   - `DATA` — Primary payload (KV3 binary `VKV3` / `KV3\x01..\x05`, LZ4/ZSTD compressed, or structured binary).
   - `VBIB` / `MBUF` — Vertex & index buffer descriptors (`CRenderMesh` / `.vmesh_c` / `world_physics.vmdl_c`).

## 2. Map & Physics Asset Pipeline (for Sandbox & VPK Loading)
When loading a CS2 map from `csgo/maps/<map>.vpk`:
- **`maps/<map>/world.vwrld_c`**: Root world manifest referencing world node groups (`*.vwnod_c`), entity lumps (`*.vents_c`), and lighting/cubemaps.
- **`maps/<map>/world_physics.vmdl_c`** (or `*.vphys_c`): `VPhysXAggregateData_t` containing Rubikon collision hulls (`m_hulls`), triangle meshes (`m_meshes` with quantized vertices & triangles), spheres, capsules, and surface material indices.
- **`maps/<map>/entities/default_ents.vents_c`**: Compiled entity lump (`info_player_counterterrorist`, `info_player_terrorist`, `prop_static`, `trigger_*`) in KV3 format.
- **`maps/<map>.nav`**: Navigation mesh polygons (`CNavArea` corners, ladders, connections).

## 3. Usage in `cs2-reverse`
- Use VRF (`ValveResourceFormat/Resource/ResourceTypes/`) as the authoritative format reference when implementing or verifying clean-room C++20 parsers in `game/resourcesystem/`, `game/vphysics2/`, `game/worldrenderer/`, and `sandbox/`.
- Keep all `cs2-reverse` runtime code zero-dependency pure C++20; use VRF strictly as a format specification / offline cross-check.
