#pragma once

#include "../../sdk/include/cs2_exe/ics2_launcher.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace cs2::launcher {

struct SignatureManifestEntry_t {
    std::string m_ManifestName;
    bool        m_bSignatureValid{false};
};

class CModuleTrustManager {
public:
    // 0x140005050: Registers the 4 signature manifests & configures load hooks
    bool Initialize(const LauncherConfig_t& cfg);
    void Shutdown();

    // 0x140004cb0..0x140004cf0: Exported trust telemetry counters
    uint32_t GetTotalFilesLoaded() const { return m_Telemetry.m_nTotalFilesLoaded; }
    uint32_t CountFilesNeedTrustCheck() const { return m_Telemetry.m_nFilesNeedTrustCheck; }
    uint32_t CountFilesCompletedTrustCheck() const { return m_Telemetry.m_nFilesCompletedCheck; }
    uint32_t CountItemsToReport() const { return m_Telemetry.m_nItemsToReport; }
    bool     BSecureAllowed() const { return m_Telemetry.m_bSecureAllowed; }

    void RecordModuleLoad(bool bRequiresCheck, bool bPassedTrust);
    const TrustTelemetry_t& GetTelemetry() const { return m_Telemetry; }
    const std::vector<SignatureManifestEntry_t>& GetManifests() const { return m_Manifests; }

private:
    TrustTelemetry_t m_Telemetry{};
    std::vector<SignatureManifestEntry_t> m_Manifests;
    bool m_bInitialized{false};
};

class CCs2Launcher final : public ICs2Launcher {
public:
    CCs2Launcher() = default;
    ~CCs2Launcher() override = default;

    // 0x140003c10: Verifies SSE4.2 CPU support required by Source 2
    bool VerifyCpuFeatures() const override;

    // 0x140005050: Initializes CModuleTrustManager
    bool InitializeTrustManager() override;

    // 0x1400046c0: Parses CLI flags, loads tier0.dll -> engine2.dll!Source2Main
    int RunMain(const char* pszCmdLine) override;

    const TrustTelemetry_t& GetTrustTelemetry() const override { return m_TrustManager.GetTelemetry(); }
    const LauncherConfig_t& GetConfig() const { return m_Config; }

    static LauncherConfig_t ParseCommandLine(std::string_view cmdLine);

private:
    LauncherConfig_t m_Config{};
    CModuleTrustManager m_TrustManager;
};

} // namespace cs2::launcher
