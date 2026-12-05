# Animation System & AnimGraph 2 Runtime (`animationsystem.dll`)

> **Binary Target**: `animationsystem.dll` (CS2 Build `27045800`, 31,627 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/animationsystem/ianimationsystem.hpp`](../sdk/include/animationsystem/ianimationsystem.hpp), [`game/animationsystem/animationsystem.hpp`](../game/animationsystem/animationsystem.hpp), [`game/animationsystem/animationsystem.cpp`](../game/animationsystem/animationsystem.cpp)

---

## 1. Overview & Exported ABI Surface

`animationsystem.dll` executes Source 2's AnimGraph 2 task graph (`AnimationSystem_001`), 8-way directional locomotion blend spaces, AimMatrix additive layers, `CTwoBoneIKPoseOperation` analytical inverse kinematics, and `CHitBox` / `CHitBoxSet` definitions.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x0008bca0` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x0008c180` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x005e1090` | Factory for `AnimationSystem_001` (`IAnimationSystem`) |
| `InstallSchemaBindings` | `0x005e84e0` | Registers `CHitBox` and animation schemas |
| `GetResourceManifestCount` | `0x005e88f0` | Returns `.vanim_c` / `.vnm_c` manifest count |
| `GetResourceManifests` | `0x005e8900` | Enumerates animation resource manifests |

---

## 2. AnimGraph 2 & Two-Bone IK Pipeline

```mermaid
flowchart TD
    A["AnimGraph 2 Parameters (Speed, Yaw, Pitch)"] --> B["8-Way Directional Blend & AimMatrix"]
    B --> C["Quaternion SLERP Pose Blend"]
    C --> D["CTwoBoneIKPoseOperation (0x1802f9750)"]
    D --> E["Solve Law of Cosines Foot/Hand Placement"]
    E --> F["Update Bone Matrices & CHitBox Transforms"]
```

---

## 3. `.pdata` Function Coverage

All **31,627** `.pdata` entries in `animationsystem.dll` are registered in `data/signatures/animationsystem.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
