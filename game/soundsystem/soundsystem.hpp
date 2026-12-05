#pragma once

// ============================================================================
// Source 2 Sound System Implementation Header (soundsystem.dll)
// Provenance:
//   BinaryProperties_GetValue: soundsystem.dll @ 0x1800aa420
//   ExtractModuleMetadata:     soundsystem.dll @ 0x1800aa870
//   opus_decode:               soundsystem.dll @ 0x1802107c0
//   opus_encode:               soundsystem.dll @ 0x180213ec0
// ============================================================================

#include "../../sdk/include/soundsystem/isoundsystem.hpp"
#include <string>
#include <unordered_map>

namespace cs2::soundsystem {

struct ActiveSoundVoice {
    SoundGuid_t guid{0};
    std::string event_name;
    SoundVec3 origin{};
    float volume{1.0f};
    float pitch{1.0f};
    float elapsed_seconds{0.0f};
};

class CSoundSystem final : public ISoundSystem {
public:
    CSoundSystem() noexcept = default;
    ~CSoundSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    SoundGuid_t StartSoundEvent(const SoundStartParams& params) override;
    bool StopSoundEvent(SoundGuid_t guid) override;
    void Update(float delta_seconds) override;
    std::uint32_t GetActiveVoiceCount() const override;

private:
    bool initialized_{false};
    SoundGuid_t next_guid_{1};
    std::unordered_map<SoundGuid_t, ActiveSoundVoice> voices_;
};

} // namespace cs2::soundsystem
