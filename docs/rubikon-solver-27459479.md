# Rubikon Physics Engine (`vphysics2.dll`) — Build `27459479` Technical Spec

> **Provenance**: Directly verified via static PE64/Capstone disassembly and RTTI/SchemaSystem metadata for CS2 Build `27459479` (`versions/archive/2026-12-16_27459479/vphysics2.dll`, `docs/api/v1/vtables/vphysics2.json`, `docs/api/v1/schemas/vphysics2.json`). Zero unverified or extrapolated logic.

## 1. Binary Profile

| Property | Value |
|---|---|
| Module | `vphysics2.dll` (PE32+, `magic=0x20b`) |
| Build ID | `27459479` |
| ImageBase | `0x180000000` |
| File Size | `4,829,848` bytes |
| `TimeDateStamp` | `0x6b208dbe` |
| `.text` | VA `0x00001000`, VSize `0x003cd180` |
| `.rdata` | VA `0x003cf000`, VSize `0x00079700` |
| `.data` | VA `0x00449000`, VSize `0x0011a6b4` |
| `.pdata` | VA `0x00564000`, VSize `0x0002b668` |

---

## 2. Step Loop & Architecture

The world-step orchestrator around `0x180200873..0x180200b18` drives broadphase pair querying, narrowphase collision generation, constraint solving, and continuous collision (TOI) advancement:

```mermaid
flowchart TD
    A["CVPhysics2Interface (0x1803FBF50)"] --> B["CPhysicsBody / CPhysicsJoint / CPhysicsShape"]
    B --> C["CRnWorld Step Orchestrator (0x180200873)"]
    C -->|"0x1802009b1"| D["CBroadphase::QueryOverlappingPairs (0x1801f1dc0)"]
    D -->|"0x1802009bc"| E["CRnWorld::Collide (0x1801f6980)"]
    E -->|"helper"| F["0x1801dceb0 (Contact Manifolds / CRnContact)"]
    E -->|"0x1802009d9"| G["CRnWorld::Solve (0x1801ff820..0x1801ffa28)"]
    G --> H["Parallel Job Lambdas (CRnSolverJob)"]
    H --> I["CRnJoint::LoadVelocityConstraints (slot 5)"]
    H --> J["RnInvertEffectiveMass3x3 (0x18020a4e0)"]
    G -->|"0x1802009e8"| K["CBroadphase::QueryOverlappingPairs (post-solve)"]
    K --> L["CRnWorld::SolveTOIBodies (0x1802001b0..0x1802007ca)"]
    L --> M["CBroadphase::FinalizeHierarchyUpdate (0x1802d6050)"]
    L --> N["CRnBody::SolveTOI (0x1801be330)"]
    N --> O["RnSolveConservativeAdvancement (0x1802dddd0)"]
```

### Core World, Broadphase & Solver Functions

| Symbol / Routine | VA (`vphysics2.dll`) | RVA | Provenance / Notes |
|---|---|---|---|
| `CVPhysics2Interface::Init` | `0x18006d940` | `0x0006d940` | `data/function_signatures.json` (`UNCHANGED`) |
| `CRnWorld::Step` orchestrator (slice) | `0x180200873` | `0x00200873` | Calls `0x1801f1dc0` (`0x1802009b1`), `Collide` (`0x1802009bc`), `Solve` (`0x1802009d9`), `0x1801f1dc0` (`0x1802009e8`, `0x180200b18`) |
| `CBroadphase::QueryOverlappingPairs` | `0x1801f1dc0` / `0x1801f1de9..0x1801f21fe` | `0x001f1dc0` | `.rdata` string `0x1803e0200` (`src/rubikon/broadphase.inl:226`) |
| `CBroadphase::FinalizeHierarchyUpdate` | `0x1802d6050..0x1802d628d` | `0x002d6050` | `.rdata` string `0x1803e2940` (`src/rubikon/broadphase.cpp:740`) |
| `CRnWorld::Collide` | `0x1801f6980..0x1801f6ad2` | `0x001f6980` | `.rdata` string `0x1803dfa30` (`src/rubikon/world.cpp:2251`); calls `0x1801dceb0` |
| `CRnWorld::Solve` | `0x1801ff820..0x1801ffa28` | `0x001ff820` | `.rdata` string `0x1803df970` (`src/rubikon/world.cpp:1713`); calls `0x1802facf0`, `0x1802d4ed0`, `0x180312df0`, `0x180312fc0` |
| `CRnWorld::SolveTOIBodies` | `0x1802001b0..0x1802007ca` | `0x002001b0` | `.rdata` string `0x1803df9d0` (`src/rubikon/world.cpp:1875`); calls `FinalizeHierarchyUpdate` and `QueryOverlappingPairs` |
| `CRnWorld::WakeBodiesFromAppliedForces` | `0x180203d70..0x180203e38` | `0x00203d70` | `.rdata` string `0x1803dfa88` |
| `CRnBody::SolveTOI` | `0x1801be330` | `0x001be330` | Called by `SolveTOIBodies` and lambda `0x1801fef30` |
| `RnPhysicsWorld_Step` (local predict/damp) | `0x180283b80` | `0x00283b80` | `.rdata` strings `'Predict'` (`0x1803e19f0`), `'Local Damp'` (`0x1803e19f8`); calls `0x1800899b0`, `0x180276b20` |
| `RnInvertEffectiveMass3x3` | `0x18020a4e0` | `0x0020a4e0` | 3x3 cofactor/determinant effective-mass matrix inversion; called by `CRnPrismaticJoint` & `CRnSplineJoint` slot 5 |
| `RnGJKDistanceSolver` | `0x1802d85c0` | `0x002d85c0` | Calls `CGJKProxy::GetVertex` (`0x1802dcf10`) |
| `RnSolveConservativeAdvancement` | `0x1802dddd0` | `0x002dddd0` | Called by `CRnConvexContact::FindTOI` (`0x1803074d0`) |

### Parallel Job Lambda VTables (`CRnWorld`)

| VTable RVA | Slot 1 (`Execute`) | Lambda Name |
|---|---|---|
| `0x003E0388` | `0x1801fee50` | `CRnWorld::BuildNewContactsFromOverlappingPairQuery::<lambda_1>` |
| `0x003E02A8` | `0x1801fee60` | `CRnWorld::Collide::<lambda_1>` |
| `0x003E0278` | `0x1801fee70` | `CRnWorld::Solve::<lambda_1>` (`BroadphaseOverlappingPairQuery_t&`) |
| `0x003E0290` | `0x1801fef30` | `CRnWorld::SolveTOIBodies::<lambda_2>` (calls `CRnBody::SolveTOI` @ `0x1801be330`) |
| `0x003E03D8` | `0x1801fee80` | `CRnWorld::BeginRopeAsyncJobs::<lambda_2>` |

---

## 3. Core RTTI VTables & Inheritance (`docs/api/v1/vtables/vphysics2.json`)

242 RTTI vtables are present in `vphysics2.dll`. Key engine hierarchies:

### Interfaces & High-Level Wrappers

| Class | VTable RVA | Slots | Inheritance |
|---|---|---|---|
| `CVPhysics2Interface` | `0x003FBF50` | 147 | `CTier2AppSystem<IVPhysics2,0>` → `IVPhysics2` → `IAppSystem` |
| `CVPhysics2SurfacePropertyManager` | `0x003FBE20` | 28 | `CKV3ResourceTypeManager` → `IResourceTypeManager`, `IPhysSurfacePropertyController` |
| `CPhysicsBody` | `0x003F44D0` | 151 | `IPhysicsBody` |
| `CPhysicsShape` | `0x003F7B58` | 52 | `IPhysicsShape` |
| `CPhysicsJoint` | `0x003F62A0` | 76 | `IPhysicsJoint` |
| `CPhysicsSoftbody` | `0x003F7DF0` | 133 | `IPhysicsSoftbody` |
| `CPhysicsRagdoll` | `0x003F6530` | 42 | `IPhysicsRagdoll`, `IPhysicsBodyList` |
| `CPhysicsVehicle` | `0x003F8220` | 93 | `IPhysicsVehicle` |
| `CPhysAggregateInstance` | `0x003F8750` | 70 | `IPhysAggregateInstance`, `IPhysicsBodyList` |
| `CRnQueryCache` | `0x003E1A90` | 6 | `IPhysicsQueryCache` (`0x003E1A58`) |

### `CRn*Contact` Hierarchy (Narrowphase Pairs)

| Class | VTable RVA | Slots | Base(s) | Key Slots |
|---|---|---|---|---|
| `CRnOverlappingPair` | `0x003DF768` | 1 | — | `[0]=0x1d1350` |
| `CRnContact` | `0x003DF778` | 8 | `CRnOverlappingPair` | `[0]=0x1d12e0`, `[1..3]=_purecall (0x356144)` |
| `CRnConvexContact` | `0x003E41B0` | 11 | `CRnContact` | `[3]=0x3074d0` (`FindTOI`) |
| `CRnMeshContact` | `0x003E4110` | 8 | `CRnContact` | `[3]=0x302250` (`FindTOI`) |
| `CRnWheelContact` | `0x003E42C0` | 8 | `CRnContact` | — |

### `CRn*Joint` Constraint Hierarchy (12–13 Slots)

Base `CRnJoint` (`0x003E0628`, inherits `CRnSolverJoint`) declares `_purecall` (`0x356144`) at slots `[3]` and `[5]`. Slot `[5]` is `LoadVelocityConstraints`:

| Class | VTable RVA | Slots | Slot `[0]` | Slot `[3]` | Slot `[5]` (`LoadVelocityConstraints`) |
|---|---|---|---|---|---|
| `CRnJoint` | `0x003E0628` | 12 | `0x204460` | `0x356144` | `0x356144` |
| `CRnSphericalJoint` | `0x003E0698` | 12 | `0x2060c0` | `0x208a60` | `0x206fd0` |
| `CRnPrismaticJoint` | `0x003E0700` | 12 | `0x20a180` | `0x210c50` | `0x20d180` (calls `RnInvertEffectiveMass3x3`) |
| `CRnPrismaticBlockJoint` | `0x003E0768` | 12 | `0x20a180` | `0x210c50` | `0x20ba00` |
| `CRnRevoluteJoint` | `0x003E07D8` | 12 | `0x2060c0` | `0x21ac80` | `0x216240` |
| `CRnRevoluteBlockJoint` | `0x003E0840` | 12 | `0x2060c0` | `0x21ac80` | `0x2143a0` |
| `CRnWeldJoint` | `0x003E08B8` | 12 | `0x21ce60` | `0x224400` | `0x220500` |
| `CRnBlockWeldJoint` | `0x003E0920` | 12 | `0x21ce60` | `0x224400` | `0x21e640` |
| `CRnSpringJoint` | `0x003E0988` | 12 | `0x2259e0` | `0x226630` | `0x225b10` \* |
| `CRnPulleyJoint` | `0x003E09F0` | 12 | `0x227330` | `0x228ba0` | `0x227830` |
| `CRnConicalJoint` | `0x003E0A60` | 12 | `0x228e40` | `0x22c400` | `0x229870` |
| `CRnGenericJoint` | `0x003E0AC8` | 12 | `0x22d630` | `0x22f890` | `0x22dde0` |
| `CRnSplineJoint` | `0x003E0B30` | 12 | `0x2309b0` | `0x234f30` | `0x231950` \* (calls `RnInvertEffectiveMass3x3`) |
| `CRnWheelJoint` | `0x003E0B98` | 12 | `0x22d630` | `0x23a870` | `0x237530` |
| `CRnNullJoint` | `0x003E43A8` | 13 | `0x313ad0` | `0x009030` | `0x313b30` |

> **\* Signature DB Discrepancy (Verified in Build `27459479`)**:
> `data/function_signatures.json` labels `0x180225b10` as `CRnDistanceJoint::LoadVelocityConstraints` and `0x180231950` as `CRnGenericJoint::LoadVelocityConstraints`. Build `27459479` RTTI vtables show that `0x180225b10` belongs to **`CRnSpringJoint`** (`0x003E0988`) and `0x180231950` belongs to **`CRnSplineJoint`** (`0x003E0B30`), while `CRnGenericJoint` (`0x003E0AC8`) implements slot `[5]` at `0x18022dde0`.

---

## 4. Collision Shape Hierarchy & Query Dispatch (`CRn*Shape`)

All six shape classes share a **33-slot** vtable layout rooted at `CRnShape` (`0x003E1258`). Call-graph tracing of `ConvexPolyhedronRaycast` (`0x1802544a0`) and `CapsuleSweepIntersection` (`0x18016caf0`) confirms that **slots `[2]`, `[3]`, and `[4]`** implement the primary ray/sweep query dispatch:

| Class | VTable RVA | Slot `[2]` (Ray/Query) | Slot `[3]` (Ray/Sweep) | Slot `[4]` (Shape Sweep) | Slot `[2]–[4]` Proven Callee |
|---|---|---|---|---|---|
| `CRnShape` | `0x003E1258` | `0x356144` (`_purecall`) | `0x356144` (`_purecall`) | `0x356144` (`_purecall`) | Abstract base |
| `CRnSphereShape` | `0x003E0F08` | `0x24bdc0` | `0x24be60` | `0x24c210` | `[2]` → `0x18016b0e0` (sphere-raycast helper); `[3]` → `0x18024cf30` |
| `CRnCapsuleShape` | `0x003E1020` | `0x24e9b0` | `0x24ea20` | `0x24f080` | All 3 call `CapsuleSweepIntersection` (`0x18016caf0`) |
| `CRnHullShape` | `0x003E1130` | `0x2505c0` | `0x250630` | `0x250b20` | `[2]` → `0x180251dc0` & `[3]` → `0x180252050` call `ConvexPolyhedronRaycast` (`0x1802544a0`) |
| `CRnMeshShape` | `0x003E0D50` | `0x242360` | `0x242430` | `0x242750` | `[2]` → `0x1802406c0` (BVH raycast); `[3]` → `0x180246370` (BVH query) |
| `CRnCompoundShape` | `0x003E1388` | `0x25b820` | `0x25bed0` | `0x25d0e0` | Compound child dispatch |

Other notable shared slots across `CRn*Shape`:
- `[1]`: Scalar/vector deleting destructor (`0x00b4f0` base/sphere/capsule/hull, `0x00b690` mesh, `0x00b530` compound).
- `[5]`: `0x24aff0` (shared across all 6).
- `[9]`: `0x254ca0` (shared across all 6).
- `[28]`: `0x009030` (trivial stub/override on all 5 concrete shapes).

---

## 5. Verified SchemaSystem Layouts (`build_id: 27459479`)

Exact offsets from `docs/api/v1/schemas/vphysics2.json` (`RnQueryShapeAttr_t` is not emitted as a reflected SchemaSystem class in `vphysics2.json` Build `27459479`).

### Shape Descriptors (`RnShapeDesc_t` base, size `24`)

| Offset | Field | Type |
|---|---|---|
| `+0x00` | `m_nCollisionAttributeIndex` | `uint32` |
| `+0x04` | `m_nSurfacePropertyIndex` | `uint32` |
| `+0x08` | `m_UserFriendlyName` | `CUtlSymbolLarge` |
| `+0x10` | `m_bUserFriendlyNameSealed` | `bool` |
| `+0x11` | `m_bUserFriendlyNameLong` | `bool` |
| `+0x14` | `m_nToolMaterialHash` | `uint32` |

Derived descriptors place their geometry payload at `+0x18` (`24`): `RnSphereDesc_t` (size `40`), `RnCapsuleDesc_t` (size `56`), `RnMeshDesc_t` (size `216`), `RnHullDesc_t` (size `272`).

### `RnHull_t` (size `248`)

| Offset | Field | Type |
|---|---|---|
| `+0x00` | `m_vCentroid` | `Vector` |
| `+0x0c` | `m_flMaxAngularRadius` | `float32` |
| `+0x10` | `m_flMinCentroidRadius` | `float32` |
| `+0x14` | `m_Bounds` | `AABB_t` |
| `+0x2c` | `m_vOrthographicAreas` | `Vector` |
| `+0x38` | `m_MassProperties` | `matrix3x4_t` |
| `+0x68` | `m_flVolume` | `float32` |
| `+0x6c` | `m_flSurfaceArea` | `float32` |
| `+0x70` | `m_VertexPositions` | `CUtlVector` |
| `+0x88` | `m_FacePlanes` | `CUtlVector` (`RnPlane_t`: `m_vNormal +0x00`, `m_flOffset +0x0c`) |
| `+0xa0` | `m_nFlags` | `uint32` |
| `+0xa8` | `m_pRegionSVM` | `CRegionSVM*` |
| `+0xb0` | `m_Vertices` | `CUtlVector` (`RnVertex_t`: `m_nEdge +0x00`) |
| `+0xc8` | `m_Edges` | `CUtlVector` (`RnHalfEdge_t`: `m_nNext +0x00`, `m_nTwin +0x01`, `m_nOrigin +0x02`, `m_nFace +0x03`) |
| `+0xe0` | `m_Faces` | `CUtlVector` (`RnFace_t`: `m_nEdge +0x00`) |

### `RnMesh_t` (size `192`) & BVH `RnNode_t` (size `32`)

| `RnMesh_t` Offset | Field | Type |
|---|---|---|
| `+0x00` | `m_vMin` | `Vector` |
| `+0x0c` | `m_vMax` | `Vector` |
| `+0x18` | `m_Nodes` | `CUtlVector` (`RnNode_t`) |
| `+0x30` | `m_Vertices` | `CUtlVectorSIMDPaddedVector` |
| `+0x48` | `m_Triangles` | `CUtlVector` (`RnTriangle_t`: `int32[3] m_nIndex`) |
| `+0x60` | `m_Wings` | `CUtlVector` |
| `+0x78` | `m_TriangleEdgeFlags` | `CUtlVector<uint8>` |
| `+0x90` | `m_Materials` | `CUtlVector<uint8>` |
| `+0xa8` | `m_vOrthographicAreas` | `Vector` |
| `+0xb4` | `m_nFlags` | `uint32` |
| `+0xb8` | `m_nDebugFlags` | `uint32` |
| `+0xbc` | `m_flSurfaceArea` | `float32` |

`RnNode_t` (32 bytes): `m_vMin` (`+0x00`, `Vector`), `m_nChildren` (`+0x0c`, `uint32`), `m_vMax` (`+0x10`, `Vector`), `m_nTriangleOffset` (`+0x1c`, `uint32`).

### `RnCapsule_t` (size `28`) & Softbody / Cloth (`Fe*`) Structs

- **`RnCapsule_t`**: `m_vCenter` (`+0x00`, `Vector[2]`), `m_flRadius` (`+0x18`, `float32`).
- **`FeAxialEdgeBend_t`** (size `40`): `te` (`+0x00`, `float32`), `tv` (`+0x04`, `float32`), `flDist` (`+0x08`, `float32`), `flWeight` (`+0x0c`, `float32[4]`), `nNode` (`+0x1c`, `uint16[6]`).
- **`FeSimdNodeBase_t`** (size `112`): `nNode[4]` (`+0x00`), `nNodeX0/X1/Y0/Y1` (`+0x08..+0x20`), `nDummy[4]` (`+0x28`), `qAdjust` (`+0x30`, `FourQuaternions`).
- **`FeSimdRodConstraint_t`** (size `80`): `nNode[4][2]` (`+0x00`), `f4MaxDist` (`+0x10`), `f4MinDist` (`+0x20`), `f4Weight0` (`+0x30`), `f4RelaxationFactor` (`+0x40`).
- **`FeSimdSpringIntegrator_t`** (size `80`): `nNode[4][2]` (`+0x00`), `flSpringRestLength` (`+0x10`), `flSpringConstant` (`+0x20`), `flSpringDamping` (`+0x30`), `flNodeWeight0` (`+0x40`).
- **`FeSimdQuad_t`** (size `304`): `nNode[4][4]` (`+0x00`), `f4Slack` (`+0x20`), `vShape[4]` (`+0x30`), `f4Weights[4]` (`+0xf0`).
- **`FeSimdTri_t`** (size `128`): `nNode[4][3]` (`+0x00`), `w1` (`+0x30`), `w2` (`+0x40`), `v1x` (`+0x50`), `v2` (`+0x60`).

### `RnBodyDesc_t` Solver Fields (size `224`)

Key per-body solver/iteration fields from `docs/api/v1/schemas/vphysics2.json`: `m_flMassInv` (`+0x6c`), `m_flLinearDamping` (`+0x7c`), `m_flAngularDamping` (`+0x80`), `m_flGravityScale` (`+0xb0`), `m_flTimeScale` (`+0xb4`), `m_nBodyType` (`+0xb8`), `m_nMinVelocityIterations` (`+0xc4`, `int8`), `m_nMinPositionIterations` (`+0xc5`, `int8`), `m_nMassPriority` (`+0xc6`, `int8`).

---

## 6. Verified `.rdata` Solver & Query Constants

Only float literals directly loaded via RIP-relative instructions in the cited functions are listed:

| Function (`vphysics2.dll`) | `.rdata` VA | Float Value | Notes |
|---|---|---|---|
| `ConvexPolyhedronRaycast` (`0x1802544a0`) | `0x1803daa84` | `0.03125f` (`1/32`) | Half-space skin / margin tolerance |
| `CapsuleSweepIntersection` (`0x18016caf0`) | `0x1803fdcf0` | `1e-5f` | Degenerate segment epsilon |
| `CapsuleSweepIntersection` (`0x18016caf0`) | `0x1803cfe08` | `0.0001f` | Distance/direction tolerance |
| `CapsuleSweepIntersection` (`0x18016caf0`) | `0x1803fdcf8` | `0.001f` | Sweep tolerance |
| `CapsuleSweepIntersection` (`0x18016caf0`) | `0x1803fdd44` | `1.0f` | Max ray fraction |
| `RnSolveConservativeAdvancement` (`0x1802dddd0`) | `0x1803e30ec` | `0.0078125f` (`1/128`) | Fine advancement threshold |
| `RnSolveConservativeAdvancement` (`0x1802dddd0`) | `0x1803daa84` | `0.03125f` (`1/32`) | Skin/contact separation |
| `RnSolveConservativeAdvancement` (`0x1802dddd0`) | `0x1803e30f0` | `0.09375f` (`3/32`) | Advancement margin |
| `RnSolveConservativeAdvancement` (`0x1802dddd0`) | `0x1803fdd30` | `0.5f` | Midpoint / blend factor |
| `CRnSpringJoint::LoadVelocityConstraints` (`0x180225b10`) | `0x1803daa84` | `0.03125f` (`1/32`) | Constraint tolerance |
| `CRnPulleyJoint::LoadVelocityConstraints` (`0x180227830`) | `0x1803e0a50` | `0.3125f` (`5/16`) | Joint constraint factor |
| `RnGJKDistanceSolver` (`0x1802d85c0`) | `0x1803fdce4` | `1.17549e-35f` | Near-zero denominator guard |

Embedded engine ConVar strings observed in `.rdata`: `phys_step_threaded`, `phys_cull_internal_mesh_contacts`, `phys_debug_draw`, `phys_min_motion_controller_count_to_run_in_job`, `CRnSolverJob::TYPE_PARALLEL_ITERATION` (`0x1803e4370`).
