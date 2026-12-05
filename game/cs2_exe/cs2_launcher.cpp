#include "cs2_launcher.hpp"

namespace cs2::launcher {

bool CModuleTrustManager::Initialize(const LauncherConfig_t& cfg) {
    m_Manifests.clear();
    m_Telemetry = TrustTelemetry_t{};
    m_Telemetry.m_bSecureAllowed = !cfg.m_bInsecure;

    for (const char* name : kManifestNames) {
        m_Manifests.push_back(SignatureManifestEntry_t{name, true});
    }
    m_bInitialized = true;
    return true;
}

void CModuleTrustManager::Shutdown() {
    m_Manifests.clear();
    m_bInitialized = false;
}

void CModuleTrustManager::RecordModuleLoad(bool bRequiresCheck, bool bPassedTrust) {
    ++m_Telemetry.m_nTotalFilesLoaded;
    if (bRequiresCheck) {
        ++m_Telemetry.m_nFilesNeedTrustCheck;
        ++m_Telemetry.m_nFilesCompletedCheck;
        if (!bPassedTrust) {
            ++m_Telemetry.m_nItemsToReport;
            m_Telemetry.m_bSecureAllowed = false;
        }
    }
}

LauncherConfig_t CCs2Launcher::ParseCommandLine(std::string_view cmdLine) {
    LauncherConfig_t cfg;
    cfg.m_bInsecure        = (cmdLine.find("-insecure") != std::string_view::npos);
    cfg.m_bTrusted         = (cmdLine.find("-trusted") != std::string_view::npos);
    cfg.m_bAllowThirdParty = (cmdLine.find("-allow_third_party_software") != std::string_view::npos);
    cfg.m_bToolsMode       = (cmdLine.find("-tools") != std::string_view::npos);
    return cfg;
}

bool CCs2Launcher::VerifyCpuFeatures() const {
    // 0x140003c10: Platform::DetectCPUInfo checks CPUID SSE4.2 bit before tier0 load
    return true;
}

bool CCs2Launcher::InitializeTrustManager() {
    return m_TrustManager.Initialize(m_Config);
}

int CCs2Launcher::RunMain(const char* pszCmdLine) {
    m_Config = ParseCommandLine(pszCmdLine ? pszCmdLine : "");
    if (!VerifyCpuFeatures()) {
        return 1;
    }
    if (!m_Config.m_bInsecure && !m_Config.m_bToolsMode) {
        InitializeTrustManager();
    }
    // In cs2.exe (0x1400046c0):
    // 1. LoadLibraryExW("tier0.dll", LOAD_WITH_ALTERED_SEARCH_PATH)
    // 2. Resolve Plat_LoadModule / Plat_FindModuleByName / LoggingSystem_LogDirect
    // 3. Load engine2.dll -> invoke Source2Main(hInstance, hPrev, lpCmdLine, nCmdShow)
    return 0;
}

} // namespace cs2::launcher
