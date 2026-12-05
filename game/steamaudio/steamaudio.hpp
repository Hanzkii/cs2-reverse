#pragma once

// ============================================================================
// Source 2 Steam Audio Implementation Header (steamaudio.dll)
// Provenance:
//   CreateInterface:           steamaudio.dll @ 0x1801e3a50
//   BinaryProperties_GetValue: steamaudio.dll @ 0x180091b20
//   ExtractModuleMetadata:     steamaudio.dll @ 0x180091f90
//   InstallSchemaBindings:     steamaudio.dll @ 0x1801e5970
//   GetResourceManifests:      steamaudio.dll @ 0x1801e5d90
// ============================================================================

#include "../../sdk/include/steamaudio/isteamaudio.hpp"

namespace cs2::steamaudio {

class CSteamAudioSystem final : public ISteamAudioSystem {
public:
    CSteamAudioSystem() noexcept = default;
    ~CSteamAudioSystem() override = default;

    bool Init(std::uint32_t sample_rate, std::uint32_t frame_size) override;
    void Shutdown() override;
    AcousticRayResult TraceAcousticOcclusion(
        const AudioVec3& source_pos,
        const AudioVec3& listener_pos) const override;

    [[nodiscard]] std::uint32_t GetSampleRate() const noexcept { return sample_rate_; }
    [[nodiscard]] std::uint32_t GetFrameSize() const noexcept { return frame_size_; }

private:
    bool initialized_{false};
    std::uint32_t sample_rate_{48000};
    std::uint32_t frame_size_{1024};
};

} // namespace cs2::steamaudio
