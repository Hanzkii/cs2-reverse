#pragma once

// ============================================================================
// Source 2 Pulse System Implementation Header (pulse_system.dll)
// Provenance:
//   CreateInterface:           pulse_system.dll @ 0x1800fdef0
//   BinaryProperties_GetValue: pulse_system.dll @ 0x180021610
//   ExtractModuleMetadata:     pulse_system.dll @ 0x180021a60
//   InstallSchemaBindings:     pulse_system.dll @ 0x1801010a0
//   GetResourceManifests:      pulse_system.dll @ 0x1801014c0
//   Instruction Dispatch Loop: pulse_system.dll @ 0x18008f810
// ============================================================================

#include "../../sdk/include/pulse_system/ipulse_system.hpp"
#include <memory>
#include <string>
#include <vector>

namespace cs2::pulse_system {

struct PulseGraphRecord {
    std::string name;
    std::vector<PGDInstruction_t> instructions;
    std::uint32_t cursor{0};
    float elapsed_seconds{0.0f};
    bool yielded{false};
};

class CPulseSystem final : public IPulseSystem {
public:
    CPulseSystem() noexcept = default;
    ~CPulseSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    IPulseGraphInstance* CreateGraphInstance(const char* graph_name) override;
    void UpdateGraphs(float delta_seconds) override;
    std::uint32_t GetActiveGraphCount() const override;

private:
    bool initialized_{false};
    std::vector<std::unique_ptr<PulseGraphRecord>> graphs_;
};

} // namespace cs2::pulse_system
