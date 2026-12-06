# Video64 Media Playback & Transcoding (`video64.dll`)

> **Binary**: `game/bin/win64/video64.dll` (4.40 MB, **11,966** `.pdata` functions, 100% coverage)  
> **Primary Exports**: `CreateInterface` (`0x18009aeb0`), `CreateVideoPlayer` (`0x18008ee40`), `BConvertYUVtoRGB` (`0x180091440`), `CreateRTMPStream` (`0x180090f20`)  
> **Reconstructed SDK**: [`ivideo64.hpp`](../sdk/include/video64/ivideo64.hpp), [`video64.cpp`](../game/video64/video64.cpp)

`video64.dll` is Source 2's unified media playback, YUV/NV12 scaling, audio resampling, and RTMP streaming runtime used by Panorama video panels and Valve media wrappers.

```mermaid
flowchart LR
    Media["WebM / MP4 / RTMP Stream"] -->|"CreateVideoPlayer"| V64["CVideoPlayer (video64.dll)"]
    V64 -->|"BConvertYUVtoRGB"| RGB["RGB Framebuffer"]
    V64 -->|"CreateAudioFileDecoder"| Audio["Resampled PCM Audio"]
```
