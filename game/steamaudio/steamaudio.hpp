#pragma once

// ============================================================================
// Source 2 Steam Audio Implementation Header (steamaudio.dll)
// Provenance:
//   CreateInterface:                    steamaudio.dll @ 0x1801e3a50
//   BinaryProperties_GetValue:          steamaudio.dll @ 0x180091b20
//   ExtractModuleMetadata:              steamaudio.dll @ 0x180091f90
//   InstallSchemaBindings:              steamaudio.dll @ 0x1801e5970
//   GetResourceManifests:               steamaudio.dll @ 0x1801e5d90
//   CSteamAudio::EvaluatePathing:       steamaudio.dll @ 0x18006a410
//   CSteamAudio::EvaluateDirectOcclusion: steamaudio.dll @ 0x18006af70
// ============================================================================

#include "../../sdk/include/steamaudio/isteamaudio.hpp"
#include <vector>

namespace cs2::steamaudio {

inline constexpr float kSteamAudioHammerToMeters = 0.0254f;     // steamaudio.dll @ 0x18006a410
inline constexpr float kSteamAudioSH0Norm         = 0.28209478f; // 1 / (2*sqrt(pi)), 0x3e906eba
inline constexpr float kSteamAudioSH0InvNorm      = 3.5449078f;  // 2*sqrt(pi), steamaudio.dll @ 0x18006a410

// Direct simulation output packet (steamaudio.dll @ 0x18006af70, 0x28 bytes)
struct DirectSoundPath_t {
    float distanceAttenuation{ 1.0f };              // +0x00
    float airAbsorption[3]{ 1.0f, 1.0f, 1.0f };     // +0x04..+0x0C
    float directivity{ 1.0f };                      // +0x10
    float occlusion{ 1.0f };                        // +0x14
    float reserved{ 0.0f };                         // +0x18
    float transmission[3]{ 0.0f, 0.0f, 1.0f };      // +0x1C..+0x24
};
static_assert(sizeof(DirectSoundPath_t) == 0x28);

// Pathing evaluation result (steamaudio.dll @ 0x18006a410)
struct PathingEvalResult_t {
    float              pathDistanceRatio{ 1.0f };
    AudioVec3          directionToListener{};
    std::vector<float> shCoeffs{};
    bool               hasValidPath{ false };
};

class CSteamAudioSystem final : public ISteamAudioSystem {
public:
    CSteamAudioSystem() noexcept = default;
    ~CSteamAudioSystem() override = default;

    bool Init(std::uint32_t sample_rate, std::uint32_t frame_size) override;
    void Shutdown() override;
    AcousticRayResult TraceAcousticOcclusion(
        const AudioVec3& source_pos,
        const AudioVec3& listener_pos) const override;

    [[nodiscard]] DirectSoundPath_t EvaluateDirectOcclusion(
        const AudioVec3& source_pos,
        const AudioVec3& listener_pos,
        float occlusion_radius_hammer,
        std::uint32_t occlusion_mode) const noexcept;

    [[nodiscard]] PathingEvalResult_t EvaluatePathing(
        const AudioVec3& source_pos,
        const AudioVec3& listener_pos,
        float path_length_hammer,
        int sh_order,
        const std::vector<float>& raw_sh_coeffs) const;

    [[nodiscard]] std::uint32_t GetSampleRate() const noexcept { return sample_rate_; }
    [[nodiscard]] std::uint32_t GetFrameSize() const noexcept { return frame_size_; }

private:
    bool initialized_{false};
    std::uint32_t sample_rate_{48000};
    std::uint32_t frame_size_{1024};
};

} // namespace cs2::steamaudio
