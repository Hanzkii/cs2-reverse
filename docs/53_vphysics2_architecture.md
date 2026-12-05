# VPhysics2 & Rubikon Collision Engine (`vphysics2.dll`)

> **Binary Target**: `vphysics2.dll` (CS2 Build `27045800`, 14,814 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/vphysics2/ivphysics2.hpp`](../sdk/include/vphysics2/ivphysics2.hpp), [`game/vphysics2/vphysics2.hpp`](../game/vphysics2/vphysics2.hpp), [`game/vphysics2/vphysics2.cpp`](../game/vphysics2/vphysics2.cpp)

---

## 1. Overview & Exported ABI Surface

`vphysics2.dll` implements Valve's Rubikon physics engine (`VPhysics2_Interface_001`), rigid-body `CWorldStepJob` simulation, BVH/QBVH spatial acceleration (`RnCompound`, `RnHull`, `RnMesh`), and GJK/EPA + slab-clipping collision queries with `0.03125f` (`1/32"`) skin margin.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `RnStartup` | `0x001afc50` | Initializes Rubikon physics allocator & job pool |
| `RnHullCreate` / `RnHullCreateBox` | `0x001ac5c0` | Constructs convex polyhedral hull shapes |
| `RnMeshCreate` | `0x001ad8a0` | Constructs triangle mesh BVH collision shapes |
| `CreateInterface` | `0x00350120` | Factory for `VPhysics2_Interface_001` (`IVPhysics2`) |
| `GetResourceManifests` | `0x003523a0` | Enumerates `.vphys_c` physics resource manifests |
| `InstallSchemaBindings` | `0x003526d0` | Registers Rubikon SchemaSystem types |

---

## 2. Rubikon Raycast & Collision Pipeline

```mermaid
flowchart TD
    A["TraceRay / Sweep Query"] --> B["Broadphase 48-Byte SIMD BVH Traversal"]
    B --> C{"Shape Type?"}
    C -->|"Convex Hull"| D["ConvexPolyhedronRaycast (0x1802544a0)"]
    C -->|"Capsule"| E["CapsuleRaycastSweep (0x18016caf0)"]
    C -->|"GJK / EPA"| F["GetSupportPoint Argmax (0x1802ea210)"]
    D --> G["Apply 0.03125f Skin Margin & Emit RayTraceResult"]
    E --> G
    F --> G
```

---

## 3. `.pdata` Function Coverage

All **14,814** `.pdata` entries in `vphysics2.dll` are registered in `data/signatures/vphysics2.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
