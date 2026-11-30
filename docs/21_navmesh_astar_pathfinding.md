# 21. Navigation Mesh & Weighted A* Pathfinding (`navsystem.dll`)

> **Binary Target:** `navsystem.dll` (Build `26879581`)  
> **Primary Entry Points:** `NavAreaBuildPath` (`0x18003bdf0`), `NavOpenList::PushOrUpdate` (`0x18003bc90`), `CNavArea::CollectAdjacentAreas` (`0x18003ed50`), `CNavArea::GetClosestPointOnArea` (`0x1800332e0`), `CNavArea::GetZ` (`0x180033990`)  
> **C++20 Simulator:** [cs2_navmesh_astar_sim.cpp](simulators/cs2_navmesh_astar_sim.cpp)

---

## 1. Architectural Shift: Convex Polygons vs. Source 1 AABBs

Unlike Source 1 (which represented `CNavArea` as axis-aligned rectangles with 4 cardinal edge lists), Source 2's `navsystem.dll` models every navigation area as an arbitrary **convex polygon** backed by `CNavMesh::m_Vertices` (`+0x28`, stride `0x0C`) and `CNavMesh::m_Polygons` (`+0x70`, stride `0x14`, vertex count at `+0x10`).

### Reconstructed `CNavArea` Memory Layout
| Offset | Type | Field | Description |
| :--- | :--- | :--- | :--- |
| `+0x08` | `int32_t` | `m_nPolygonIndex` | Index into `m_pNavMesh->m_Polygons` (`-1` if invalid) |
| `+0x0C` | `Vector` | `m_vCenter` | Geometric 3D center |
| `+0x24` | `Vector` | `m_vBoundsMin` | AABB minimum corner (used for fast squared-distance reject) |
| `+0x30` | `Vector` | `m_vBoundsMax` | AABB maximum corner |
| `+0x40` | `uint32_t` | `m_nAttributes` | Bit `17` (`0x20000`): area blocked / disabled |
| `+0x48` | `uint32_t` | `m_nDynamicFlags` | Bits `9` / `11` (`0x200` / `0x800`): dynamic RB-tree link flags |
| `+0x50` | `CNavMesh*` | `m_pNavMesh` | Owning navigation mesh |
| `+0x60` | `uint32_t` | `m_nID` | Persistent area identifier |
| `+0x64` | `int32_t` | `m_nNodeIndex` | Dense index into TLS/global `0x30`-byte pathfind state array |
| `+0x70` | `void*[4]` | `m_EdgeConnections` | Per-edge `0x10`-byte connection lists |
| `+0x90` | `void*[4]` | `m_OffMeshLinks` | Jump / drop / off-mesh connection lists |

---

## 2. Weighted 3D Euclidean A* & Thread-Safe TLS State

`NavAreaBuildPath` (`0x18003bdf0`) executes a weighted 3D Euclidean A* search:

1. **24-Byte Binary Min-Heap (`OpenListEntry_t`)**:
   - `+0x00`: `CNavArea* area`
   - `+0x08`: `float f_cost` (comparison key in `HeapifyDown` `0x180035150` / `HeapifyUp` `0x18003e070`)
   - `+0x0C`: `float g_cost`
   - `+0x10`: `uint64_t` auxiliary flags
2. **48-Byte Thread-Local Node State (`0x30` stride)**:
   - When `nav_pathfind_multithread` is enabled, each worker thread indexes its own `TLS + 0x48` array by `area->m_nNodeIndex` (`+0x64`), storing `m_vPathPos` (`+0x00`), `m_nOpenListIndex` (`+0x0C`), and `m_parent` (`+0x10`).
3. **Generation-Stamped Closed Set**:
   - Uses a `uint16_t` generation counter (`closedGen[idx] == currentGen`) to avoid `O(N)` array clears between queries.
4. **Heuristic & Closest-Area Vertical Penalty**:
   - Priority: `f = g + dist3D(entryPos, goalPos) * nav_pathfind_inadmissable_heuristic_factor`.
   - Closest-area fallback penalizes vertical deltas exceeding `2 * StepHeight` (`2 * 18.0f = 36.0f`) by **3.0x**:
     $$\Delta z_{\text{weighted}} = (\Delta z - \min(\Delta z, 36.0)) \times 3.0 + \min(\Delta z, 36.0)$$

---

## 3. Polygon Closest-Point & Connection Traversal

- **`CNavArea::GetClosestPointOnArea` (`0x1800332e0`)**: Performs an AABB squared-distance reject against `m_vBoundsMin` / `m_vBoundsMax`, then triangulates the convex polygon as a fan from `v[0]` (`(v[0], v[i], v[i-1])`) and evaluates exact closest-point-on-3D-triangle (`0x1800f2af0`).
- **`CNavArea::CollectAdjacentAreas` (`0x18003ed50`)**: Gathers `0x20`-byte `NavConnection_t` entries across polygon edges, off-mesh jumps (`connType = 8`), dynamic RB-tree links, and ladders (`connType = 5`).
