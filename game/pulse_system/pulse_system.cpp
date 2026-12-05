#include "pulse_system.hpp"

namespace cs2::pulse_system {

bool CPulseSystem::Init() {
    initialized_ = true;
    return true;
}

void CPulseSystem::Shutdown() {
    graphs_.clear();
    initialized_ = false;
}

IPulseGraphInstance* CPulseSystem::CreateGraphInstance(const char* graph_name) {
    if (!initialized_ || graph_name == nullptr || graph_name[0] == '\0') {
        return nullptr;
    }

    auto rec = std::make_unique<PulseGraphRecord>();
    rec->name = graph_name;
    PulseGraphRecord* raw = rec.get();
    graphs_.push_back(std::move(rec));
    return reinterpret_cast<IPulseGraphInstance*>(raw);
}

void CPulseSystem::UpdateGraphs(float delta_seconds) {
    if (!initialized_) {
        return;
    }

    for (const auto& g : graphs_) {
        g->elapsed_seconds += delta_seconds;
        if (!g->yielded && g->cursor < g->instructions.size()) {
            ++g->cursor;
        }
    }
}

std::uint32_t CPulseSystem::GetActiveGraphCount() const {
    return static_cast<std::uint32_t>(graphs_.size());
}

} // namespace cs2::pulse_system
