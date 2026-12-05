#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::launcher {

// Signature manifest files verified by CModuleTrustManager (0x140005050)
inline constexpr const char* kManifestNames[4] = {
    "csgo.signatures",
    "steam.signatures",
    "system.signatures",
    "foreign.signatures"
};

struct LauncherConfig_t {
    bool m_bInsecure{false};              // -insecure
    bool m_bTrusted{false};               // -trusted
    bool m_bAllowThirdParty{false};       // -allow_third_party_software
    bool m_bToolsMode{false};             // -tools
};

struct TrustTelemetry_t {
    uint32_t m_nTotalFilesLoaded{0};      // Export: GetTotalFilesLoaded (0x140004cb0)
    uint32_t m_nFilesNeedTrustCheck{0};   // Export: CountFilesNeedTrustCheck (0x140004cc0)
    uint32_t m_nFilesCompletedCheck{0};   // Export: CountFilesCompletedTrustCheck (0x140004cd0)
    uint32_t m_nItemsToReport{0};         // Export: CountItemsToReport (0x140004ce0)
    bool     m_bSecureAllowed{true};      // Export: BSecureAllowed (0x140004cf0)
};

class ICs2Launcher {
public:
    virtual ~ICs2Launcher() = default;
    virtual bool VerifyCpuFeatures() const = 0;
    virtual bool InitializeTrustManager() = 0;
    virtual int  RunMain(const char* pszCmdLine) = 0;
    virtual const TrustTelemetry_t& GetTrustTelemetry() const = 0;
};

} // namespace cs2::launcher
