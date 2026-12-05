#pragma once

// ============================================================================
// Source 2 Sound System SDK Interface (soundsystem.dll)
// Target Binary: soundsystem.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::soundsystem {

inline constexpr const char* SOUNDSYSTEM_INTERFACE_VERSION = "SoundSystem001";

struct SoundVec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};
};

struct SoundStartParams {
    const char* sound_event_name{nullptr};
    SoundVec3 origin{};
    float volume{1.0f};
    float pitch{1.0f};
    std::int32_t source_entity_index{-1};
};

using SoundGuid_t = std::uint64_t;

/// Pure virtual interface for Source 2 `SoundSystem001` (`soundsystem.dll`).
class ISoundSystem {
public:
    virtual ~ISoundSystem() = default;

    /// Initializes Sound Operator Stack (SOS) VM, Opus voice codec, and mixer threads.
    virtual bool Init() = 0;

    /// Shuts down active sound voices and frees Opus encoder/decoder state.
    virtual void Shutdown() = 0;

    /// Starts a SoundEvent via SOS operator stack dispatch.
    virtual SoundGuid_t StartSoundEvent(const SoundStartParams& params) = 0;

    /// Stops an active SoundEvent by GUID.
    virtual bool StopSoundEvent(SoundGuid_t guid) = 0;

    /// Advances the SOS graph mixer and voice attenuation state.
    virtual void Update(float delta_seconds) = 0;

    /// Returns count of currently active sound voices.
    virtual std::uint32_t GetActiveVoiceCount() const = 0;
};

} // namespace cs2::soundsystem
