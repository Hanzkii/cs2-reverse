#include "animationsystem.hpp"

#include <algorithm>
#include <cmath>

namespace cs2::animationsystem {

bool CAnimationSystem::Init() {
    initialized_ = true;
    return true;
}

void CAnimationSystem::Shutdown() {
    graphs_.clear();
    initialized_ = false;
}

IAnimGraphInstance* CAnimationSystem::CreateAnimGraph(const char* graph_name) {
    if (!initialized_ || graph_name == nullptr || graph_name[0] == '\0') {
        return nullptr;
    }
    auto rec = std::make_unique<AnimGraphRecord>();
    rec->name = graph_name;
    AnimGraphRecord* raw = rec.get();
    graphs_.push_back(std::move(rec));
    return reinterpret_cast<IAnimGraphInstance*>(raw);
}

float CAnimationSystem::SolveTwoBoneIKAngle(float len1, float len2, float target_dist) const {
    if (len1 <= 0.0f || len2 <= 0.0f || target_dist <= 0.0f) {
        return 0.0f;
    }
    const float clamped_d = std::clamp(target_dist, std::fabs(len1 - len2) + 1e-4f, len1 + len2 - 1e-4f);
    const float cos_alpha = (len1 * len1 + clamped_d * clamped_d - len2 * len2) / (2.0f * len1 * clamped_d);
    return std::acos(std::clamp(cos_alpha, -1.0f, 1.0f));
}

void CAnimationSystem::UpdateGraphs(float delta_seconds) {
    if (!initialized_ || delta_seconds <= 0.0f) {
        return;
    }
    for (const auto& g : graphs_) {
        g->time_seconds += delta_seconds;
    }
}

} // namespace cs2::animationsystem
