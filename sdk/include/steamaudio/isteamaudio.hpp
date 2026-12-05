#pragma once

// ============================================================================
// Source 2 Steam Audio SDK Interface (steamaudio.dll)
// Target Binary: steamaudio.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::steamaudio {

inline constexpr const char* STEAMAUDIO_INTERFACE_VERSION = "SteamAudio001";

struct AudioVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct AcousticRayResult {
    float occlusion{0.0f};
    float transmission_low{1.0f};
    float transmission_mid{1.0f};
    float transmission_high{1.0f};
    float reverb_wet{0.0f};
};

/// Pure virtual interface for Source 2 `SteamAudio001` (`steamaudio.dll`).
class ISteamAudioSystem {
public:
    virtual ~ISteamAudioSystem() = default;

    /// Initializes Phonon HRTF binaural filters and Embree BVH scene geometry.
    virtual bool Init(std::uint32_t sample_rate, std::uint32_t frame_size) = 0;

    /// Shuts down Steam Audio context and releases BVH acoustic meshes.
    virtual void Shutdown() = 0;

    /// Computes direct occlusion and 3-band transmission between source and listener.
    virtual AcousticRayResult TraceAcousticOcclusion(
        const AudioVec3& source_pos,
        const AudioVec3& listener_pos) const = 0;
};

} // namespace cs2::steamaudio
