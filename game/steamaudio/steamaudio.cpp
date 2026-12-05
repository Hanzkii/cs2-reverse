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

} // namespace cs2::steamaudio
