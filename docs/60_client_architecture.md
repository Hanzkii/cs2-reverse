# Client Prediction, View & Skeletons (`client.dll`)

> **Binary Target**: `client.dll` (CS2 Build `27045800`, 128,157 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/client/iclient_game.hpp`](../sdk/include/client/iclient_game.hpp), [`game/client/client.hpp`](../game/client/client.hpp), [`game/client/client.cpp`](../game/client/client.cpp)

---

## 1. Overview & Exported ABI Surface

`client.dll` implements Counter-Strike 2's client-side game simulation (`Source2Client002`): `CSGOInput` sub-tick `CSGOUserCmdPB` sampling, local movement prediction, `CViewRender::SetUpView` camera/ViewMatrix construction, `CSkeletonInstance::CalculateWorldBones`, and `C_CSPlayerPawn` aim-punch / weapon spread rendering.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00c2cd20` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00c2d520` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x019ce200` | Factory for `Source2Client002` (`ISource2ClientDLL`) |
| `GetResourceManifestCount` | `0x019d9b70` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x019d9b80` | Enumerates client entity/model manifests |
| `InstallSchemaBindings` | `0x019db960` | Registers `C_CSPlayerPawn`, `CSkeletonInstance`, and client schemas |

---

## 2. Client Frame & Prediction Pipeline

```mermaid
flowchart TD
    A["inputsystem.dll + CSGOInput"] --> B["Sample Sub-Tick CSGOUserCmdPB"]
    B --> C["Source2Client002::PredictCommand"]
    C --> D["Sub-Tick Movement & Recoil Prediction"]
    D --> E["CSkeletonInstance::CalculateWorldBones (0x180aa0f80)"]
    E --> F["CViewRender::SetUpView (0x180c147b0)"]
    F --> G["Submit View & Entities to SceneSystem"]
```

---

## 3. `.pdata` Function Coverage

All **128,157** `.pdata` entries in `client.dll` are registered in `data/signatures/client.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
