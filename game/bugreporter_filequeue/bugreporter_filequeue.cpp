#include "bugreporter_filequeue.hpp"
#include <string_view>

namespace game::bugreporter_filequeue {

bool CBugReporterQueue::Init() noexcept {
    initialized_ = true;
    return true;
}

void CBugReporterQueue::Shutdown() noexcept {
    pending_reports_.clear();
    initialized_ = false;
}

std::uint32_t CBugReporterQueue::GetReportCount() const noexcept {
    return static_cast<std::uint32_t>(pending_reports_.size());
}

bool CBugReporterQueue::QueueSubmission(const cs2::bugreporter::BugReportPacket& packet) noexcept {
    if (!initialized_) {
        return false;
    }
    pending_reports_.push_back(packet);
    return true;
}

void* CreateBugReporterInterface(const char* name, int* return_code) noexcept {
    static CBugReporterQueue instance;
    if (name && std::string_view{name} == cs2::bugreporter::kInterfaceToken) {
        if (return_code) *return_code = 0;
        return &instance;
    }
    if (return_code) *return_code = 1;
    return nullptr;
}

} // namespace game::bugreporter_filequeue
