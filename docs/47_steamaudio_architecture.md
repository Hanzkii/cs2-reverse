# Steam Audio Spatial Acoustics (`steamaudio.dll`)

> **Binary Target**: `steamaudio.dll` (CS2 Build `27045800`, 8,917 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/steamaudio/isteamaudio.hpp`](../sdk/include/steamaudio/isteamaudio.hpp), [`game/steamaudio/steamaudio.hpp`](../game/steamaudio/steamaudio.hpp), [`game/steamaudio/steamaudio.cpp`](../game/steamaudio/steamaudio.cpp)

---

## 1. Overview & Exported ABI Surface

`steamaudio.dll` embeds Valve's Phonon/Steam Audio spatialization engine (`SteamAudio001`), providing HRTF binaural filtering, Embree BVH acoustic raytracing, 3-band material transmission, and real-time convolution reverb.

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00091b20` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x00091f90` | Extracts thread-safe module descriptor metadata |
| `CreateInterface` | `0x001e3a50` | Factory for `SteamAudio001` (`ISteamAudioSystem`) |
| `InstallSchemaBindings` | `0x001e5970` | Registers reflected SchemaSystem types |
| `GetResourceManifestCount` | `0x001e5d80` | Returns registered resource manifest count |
| `GetResourceManifests` | `0x001e5d90` | Enumerates acoustic probe/mesh manifests |

---

## 2. Binaural & Occlusion Raytracing Pipeline

```mermaid
flowchart TD
    A["Audio Source & Listener Positions"] --> B["SteamAudio001::TraceAcousticOcclusion"]
    B --> C["Embree BVH Raycast & Surface Absorption"]
    C --> D["3-Band Transmission (Low / Mid / High)"]
    D --> E["HRTF Binaural Spatializer & Convolution Reverb"]
    E --> F["Mixed Stereo Output to SoundSystem"]
```

---

## 3. `.pdata` Function Coverage

All **8,917** `.pdata` entries in `steamaudio.dll` are registered in `data/function_signatures.json` and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
