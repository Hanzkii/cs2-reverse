#include "helpsystem.hpp"

namespace game::helpsystem {

bool CHelpSystem::RegisterTopic(const cs2::helpsystem::HelpTopicDesc& desc) noexcept {
    topics_.push_back(desc);
    return true;
}

bool CHelpSystem::TriggerTopic(std::uint32_t topic_id) noexcept {
    for (const auto& t : topics_) {
        if (t.topic_id == topic_id && !t.dismissed) {
            active_topic_id_ = topic_id;
            return true;
        }
    }
    return false;
}

void CHelpSystem::DismissActiveTopic() noexcept {
    for (auto& t : topics_) {
        if (t.topic_id == active_topic_id_) {
            t.dismissed = true;
        }
    }
    active_topic_id_ = 0;
}

} // namespace game::helpsystem
