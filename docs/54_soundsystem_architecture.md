# Sound System & Opus Voice Mixer (`soundsystem.dll`)

> **Binary Target**: `soundsystem.dll` (CS2 Build `27045800`, 15,565 `.pdata` entries — **100% reversed & signature-verified**)  
> **SDK & Reconstruction**: [`sdk/include/soundsystem/isoundsystem.hpp`](../sdk/include/soundsystem/isoundsystem.hpp), [`game/soundsystem/soundsystem.hpp`](../game/soundsystem/soundsystem.hpp), [`game/soundsystem/soundsystem.cpp`](../game/soundsystem/soundsystem.cpp)

---

## 1. Overview & Exported ABI Surface

`soundsystem.dll` implements Source 2's Sound Operator Stack (SOS) graph VM (`SoundSystem001`), real-time voice mixing, spatial audio dispatch into `steamaudio.dll`, and the embedded Opus voice codec (`opus_encode*` / `opus_decode*`).

| Exported Symbol | RVA | Purpose |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x000aa420` | Queries compiled binary metadata properties |
| `ExtractModuleMetadata` | `0x000aa870` | Extracts thread-safe module descriptor metadata |
| `opus_decode` / `opus_decode_float` | `0x002107c0` | Decodes compressed Opus voice frames |
| `opus_encode` / `opus_encode_float` | `0x00213ec0` | Encodes microphone PCM into Opus frames |

---

## 2. SoundEvent & Opus Voice Pipeline

```mermaid
flowchart TD
    A["Game SoundEvent Trigger"] --> B["SoundSystem001::StartSoundEvent"]
    B --> C["Execute Sound Operator Stack (SOS) Graph"]
    C --> D["Query SteamAudio001 Occlusion & HRTF"]
    D --> E["Mix PCM Voices & Opus Voice Streams"]
    E --> F["WASAPI / Audio Device Output"]
```

---

## 3. `.pdata` Function Coverage

All **15,565** `.pdata` entries in `soundsystem.dll` are registered in `data/signatures/soundsystem.dll.json` (and `data/function_signatures.json`) and verified 100% unique (`0 Broken`, `0 Ambiguous`) via `tools/scan_signatures.py`.
