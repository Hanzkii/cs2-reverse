#pragma once

#include "../../sdk/include/helpsystem/ihelpsystem.hpp"
#include <vector>

namespace game::helpsystem {

class CHelpSystem final : public cs2::helpsystem::IHelpSystem {
public:
    bool RegisterTopic(const cs2::helpsystem::HelpTopicDesc& desc) noexcept override;
    bool TriggerTopic(std::uint32_t topic_id) noexcept override;
    void DismissActiveTopic() noexcept override;

private:
    std::vector<cs2::helpsystem::HelpTopicDesc> topics_;
    std::uint32_t active_topic_id_{0};
};

} // namespace game::helpsystem
