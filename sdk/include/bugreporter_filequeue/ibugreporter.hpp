#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - BugReporter File Queue (bugreporter_filequeue.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>
#include <string_view>

namespace cs2::bugreporter {

inline constexpr std::string_view kInterfaceToken = "BugReporter005";

enum class ReportAttachmentKind : std::uint32_t {
    Minidump = 0,
    ConsoleLog = 1,
    Screenshot = 2,
    ConfigSnapshot = 3
};

struct BugReportPacket {
    std::uint64_t build_id{0};
    std::uint32_t report_flags{0};
    std::uint32_t attachment_count{0};
};

class IBugReporter {
public:
    virtual ~IBugReporter() = default;
    virtual bool Init() noexcept = 0;
    virtual void Shutdown() noexcept = 0;
    virtual std::uint32_t GetReportCount() const noexcept = 0;
    virtual bool QueueSubmission(const BugReportPacket& packet) noexcept = 0;
};

} // namespace cs2::bugreporter
