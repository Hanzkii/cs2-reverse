# Navigation System Architecture (`navsystem.dll`)

> **Binary Target**: `navsystem.dll` (CS2 Build `27045800`, 3,594 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/navsystem/inavsystem.hpp`](../sdk/include/navsystem/inavsystem.hpp), [`game/navsystem/navsystem.hpp`](../game/navsystem/navsystem.hpp), [`game/navsystem/navsystem.cpp`](../game/navsystem/navsystem.cpp)

---

## 1. Overview & Exported ABI Surface

`navsystem.dll` is Source 2's dedicated navigation mesh generation, spatial query, and A* corridor pathfinding module. It exposes the standard Source 2 module factory and resource manifest hooks:

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00009920` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00009d70` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x000c0b10` | Factory for `NavSystem_001` (`INavSystem`) |
| `GetResourceManifestCount` | `0x000d5550` | Returns registered `.nav` resource manifest count |
| `GetResourceManifests` | `0x000d5560` | Enumerates `.nav` resource manifests |
| `InstallSchemaBindings` | `0x000d57b0` | Registers `navsystem.dll` reflected SchemaSystem types |

---

## 2. Core Navigation & Pathfinding Pipeline

```mermaid
flowchart TD
    A["World / Map Load (.nav Resource)"] --> B["NavSystem_001::LoadNavMesh"]
    B --> C["CNavMesh Area & Connection Graph"]
    D["Path Query (Start, Goal, Filter)"] --> E["CNavArea::GetClosestPointOnArea (0x1800332e0)"]
    E --> F["CNavArea::GetZ (0x180033990)"]
    F --> G["NavAreaBuildPath A* Loop (0x18003bdf0)"]
    G -->|"Expand Neighbors"| H["CNavArea::CollectAdjacentAreas (0x18003ed50)"]
    H -->|"Update Priority Queue"| I["NavOpenList::PushOrUpdate (0x18003bc90)"]
    I -->|"Goal Reached"| J["Corridor Area Sequence & Funnel String-Pulling"]
```

### Key Reversed Routines

- **`NavAreaBuildPath` (`0x18003bdf0`)**: Core A* graph traversal over `CNavArea` nodes with a `3.0x` vertical climb heuristic multiplier and `NavOpenList` min-heap management.
- **`CNavArea::CollectAdjacentAreas` (`0x18003ed50`)**: Gathers directional (`NORTH`, `EAST`, `SOUTH`, `WEST`) and ladder/jump connections from the active area.
- **`CNavArea::GetClosestPointOnArea` (`0x1800332e0`)**: Clamps a 3D world query point onto the convex area polygon bounds and evaluates exact surface elevation.
- **`CNavArea::GetZ` (`0x180033990`)**: Bilinear height interpolation across the area's corner Z coordinates.
- **`NavOpenList::PushOrUpdate` (`0x18003bc90`)**: Binary heap insertion and key-decrease operation for open-set A* nodes.

---

## 3. Navigation Mesh Generation & ConVar Controls

`navsystem.dll` embeds an extensive suite of `nav_gen_*` ConVars controlling voxelized navmesh generation, island removal, clearance clipping, markup splitting, and edge overlap thresholds (`nav_gen_add_jumps`, `nav_gen_clip_polys_to_clearance`, `nav_gen_connect_angle`, `nav_gen_island_removal`, `nav_max_vis_delta_list_length`).

---

## 4. `.pdata` Function Coverage

All **3,594** `.pdata` entries (1,815 root functions and 1,779 chained `UNW_FLAG_CHAININFO` blocks) in `navsystem.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
