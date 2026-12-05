# Particle System & Volumetric Simulation (`particles.dll`)

> **Binary Target**: `particles.dll` (CS2 Build `27045800`, 14,320 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/particles/iparticles.hpp`](../sdk/include/particles/iparticles.hpp), [`game/particles/particles.hpp`](../game/particles/particles.hpp), [`game/particles/particles.cpp`](../game/particles/particles.cpp)

---

## 1. Overview & Exported ABI Surface

`particles.dll` drives Source 2's particle operator VM (`ParticleSystemMgr003`), volumetric smoke 32x32x32 Morton voxel grids (`C_OP_RenderVolumetricEmitter`), inferno fire propagation, bullet tracers, and GPU particle rendering.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x000d0360` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x000d07b0` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x004252f0` | Factory for `ParticleSystemMgr003` (`IParticleSystemMgr`) |
| `GetResourceManifestCount` | `0x00429720` | Returns `.vpcf_c` resource manifest count |
| `GetResourceManifests` | `0x00429730` | Enumerates particle resource manifests |
| `InstallSchemaBindings` | `0x00429a60` | Registers `C_OP_*` particle operator schemas |

---

## 2. Particle Operator & Volumetric Grid Pipeline

```mermaid
flowchart TD
    A["Effect Spawn (.vpcf_c)"] --> B["ParticleSystemMgr003::CreateParticleCollection"]
    B --> C["Emitter Operators (Rate, Instantaneous, Volumetric)"]
    C --> D["Initializer & Force Operators"]
    D --> E["32x32x32 Morton Voxel Grid & 3D DDA Raymarch"]
    E --> F["Renderers (Sprite, Trail, Volumetric Emitter)"]
```

---

## 3. `.pdata` Function Coverage

All **14,320** `.pdata` entries in `particles.dll` are registered in `data/signatures/particles.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
