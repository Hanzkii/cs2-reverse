#include "soundsystem.hpp"

#include <algorithm>

namespace cs2::soundsystem {

bool CSoundSystem::Init() {
    initialized_ = true;
    return true;
}

void CSoundSystem::Shutdown() {
    voices_.clear();
    initialized_ = false;
}

SoundGuid_t CSoundSystem::StartSoundEvent(const SoundStartParams& params) {
    if (!initialized_ || params.sound_event_name == nullptr || params.sound_event_name[0] == '\0') {
        return 0;
    }

    const SoundGuid_t guid = next_guid_++;
    ActiveSoundVoice voice{};
    voice.guid = guid;
    voice.event_name = params.sound_event_name;
    voice.origin = params.origin;
    voice.volume = std::clamp(params.volume, 0.0f, 4.0f);
    voice.pitch = std::clamp(params.pitch, 0.1f, 4.0f);
    voices_.emplace(guid, std::move(voice));
    return guid;
}

bool CSoundSystem::StopSoundEvent(SoundGuid_t guid) {
    return voices_.erase(guid) > 0;
}

void CSoundSystem::Update(float delta_seconds) {
    if (!initialized_ || delta_seconds <= 0.0f) {
        return;
    }
    for (auto& [guid, voice] : voices_) {
        voice.elapsed_seconds += delta_seconds;
    }
}

std::uint32_t CSoundSystem::GetActiveVoiceCount() const {
    return static_cast<std::uint32_t>(voices_.size());
}

} // namespace cs2::soundsystem
