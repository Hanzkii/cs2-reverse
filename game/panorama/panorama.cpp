#include "panorama.hpp"

namespace cs2::panorama {

bool CPanoramaUIEngine::Init() {
    initialized_ = true;
    elapsed_time_ = 0.0;
    return true;
}

void CPanoramaUIEngine::Shutdown() {
    panels_.clear();
    initialized_ = false;
}

IUIPanelNode* CPanoramaUIEngine::CreatePanel(
    const char* panel_type,
    const char* panel_id,
    IUIPanelNode* parent) {
    if (!initialized_ || panel_type == nullptr || panel_id == nullptr) {
        return nullptr;
    }

    auto rec = std::make_unique<UIPanelRecord>();
    rec->panel_type = panel_type;
    rec->panel_id = panel_id;
    rec->parent = parent;
    UIPanelRecord* raw = rec.get();
    panels_.push_back(std::move(rec));
    return reinterpret_cast<IUIPanelNode*>(raw);
}

void CPanoramaUIEngine::RunFrame(float delta_seconds) {
    if (!initialized_ || delta_seconds <= 0.0f) {
        return;
    }
    elapsed_time_ += static_cast<double>(delta_seconds);
}

std::uint32_t CPanoramaUIEngine::GetPanelCount() const {
    return static_cast<std::uint32_t>(panels_.size());
}

} // namespace cs2::panorama
