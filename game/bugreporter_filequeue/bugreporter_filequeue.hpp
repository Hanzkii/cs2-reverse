#pragma once

#include "../../sdk/include/bugreporter_filequeue/ibugreporter.hpp"
#include <vector>

namespace game::bugreporter_filequeue {

class CBugReporterQueue final : public cs2::bugreporter::IBugReporter {
public:
    bool Init() noexcept override;
    void Shutdown() noexcept override;
    std::uint32_t GetReportCount() const noexcept override;
    bool QueueSubmission(const cs2::bugreporter::BugReportPacket& packet) noexcept override;

private:
    bool initialized_{false};
    std::vector<cs2::bugreporter::BugReportPacket> pending_reports_;
};

void* CreateBugReporterInterface(const char* name, int* return_code) noexcept;

} // namespace game::bugreporter_filequeue
