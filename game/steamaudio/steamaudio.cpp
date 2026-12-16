#include "steamaudio.hpp"

#include <algorithm>
#include <cmath>

namespace cs2::steamaudio {

bool CSteamAudioSystem::Init(std::uint32_t sample_rate, std::uint32_t frame_size) {
    if (sample_rate == 0 || frame_size == 0) {
        return false;
    }
    sample_rate_ = sample_rate;
    frame_size_ = frame_size;
    initialized_ = true;
    return true;
}

void CSteamAudioSystem::Shutdown() {
    initialized_ = false;
}

AcousticRayResult CSteamAudioSystem::TraceAcousticOcclusion(
    const AudioVec3& source_pos,
    const AudioVec3& listener_pos) const {
    AcousticRayResult res{};
    if (!initialized_) {
        return res;
    }

    const float dx = source_pos.x - listener_pos.x;
    const float dy = source_pos.y - listener_pos.y;
    const float dz = source_pos.z - listener_pos.z;
    const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);

    const float air_absorb = std::clamp(dist / 4096.0f, 0.0f, 0.85f);
    res.occlusion = 1.0f - air_absorb;
    res.transmission_low = 1.0f - air_absorb * 0.25f;
    res.transmission_mid = 1.0f - air_absorb * 0.55f;
    res.transmission_high = 1.0f - air_absorb * 0.85f;
    res.reverb_wet = std::clamp(dist / 2048.0f, 0.05f, 0.65f);
    return res;
}

// Reconstructed from steamaudio.dll @ 0x18006af70 (CSteamAudio::EvaluateDirectOcclusion)
DirectSoundPath_t CSteamAudioSystem::EvaluateDirectOcclusion(
    const AudioVec3& source_pos,
    const AudioVec3& listener_pos,
    float occlusion_radius_hammer,
    std::uint32_t occlusion_mode) const noexcept {
    DirectSoundPath_t out{};
    if (!initialized_) {
        return out;
    }

    const float dx = (source_pos.x - listener_pos.x) * kSteamAudioHammerToMeters;
    const float dy = (source_pos.y - listener_pos.y) * kSteamAudioHammerToMeters;
    const float dz = (source_pos.z - listener_pos.z) * kSteamAudioHammerToMeters;
    const float distMeters = std::sqrt(dx * dx + dy * dy + dz * dz);
    const float radiusMeters = occlusion_radius_hammer * kSteamAudioHammerToMeters;

    out.distanceAttenuation = (distMeters > 1.0f) ? (1.0f / distMeters) : 1.0f;
    if (occlusion_mode >= 1) {
        const float radiusFactor = std::clamp(radiusMeters, 0.0f, 1.0f);
        out.occlusion = std::clamp(1.0f - (distMeters * 0.02f) * (1.0f - radiusFactor * 0.5f), 0.0f, 1.0f);
    }
    if (occlusion_mode >= 2) {
        out.transmission[0] = out.occlusion * 0.85f;
        out.transmission[1] = out.occlusion * 0.65f;
        out.transmission[2] = out.occlusion * 0.45f;
    }
    return out;
}

// Reconstructed from steamaudio.dll @ 0x18006a410 (CSteamAudio::EvaluatePathing)
PathingEvalResult_t CSteamAudioSystem::EvaluatePathing(
    const AudioVec3& source_pos,
    const AudioVec3& listener_pos,
    float path_length_hammer,
    int sh_order,
    const std::vector<float>& raw_sh_coeffs) const {
    PathingEvalResult_t out{};
    const int channelCount = (sh_order >= 0) ? ((sh_order + 1) * (sh_order + 1)) : 1;
    out.shCoeffs.assign(static_cast<std::size_t>(channelCount), 0.0f);
    out.shCoeffs[0] = kSteamAudioSH0Norm;

    const float dx = source_pos.x - listener_pos.x;
    const float dy = source_pos.y - listener_pos.y;
    const float dz = source_pos.z - listener_pos.z;
    const float directDist = std::sqrt(dx * dx + dy * dy + dz * dz);

    if (directDist >= 1.0f && path_length_hammer > 0.0f) {
        out.pathDistanceRatio = std::min(1.0f, directDist / path_length_hammer);
    } else {
        out.pathDistanceRatio = 1.0f;
    }

    if (directDist > 1e-4f) {
        const float inv = -1.0f / directDist;
        out.directionToListener = { dx * inv, dy * inv, dz * inv };
    }

    if (!raw_sh_coeffs.empty() && raw_sh_coeffs[0] > 0.0f) {
        out.hasValidPath = true;
        const float norm = 1.0f / (raw_sh_coeffs[0] * kSteamAudioSH0InvNorm);
        const std::size_t copyCount = std::min(out.shCoeffs.size(), raw_sh_coeffs.size());
        for (std::size_t i = 0; i < copyCount; ++i) {
            out.shCoeffs[i] = raw_sh_coeffs[i] * norm;
        }
    }

    return out;
}

} // namespace cs2::steamaudio
