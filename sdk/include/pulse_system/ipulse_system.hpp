#pragma once

// ============================================================================
// Source 2 Pulse System SDK Interface (pulse_system.dll)
// Target Binary: pulse_system.dll (CS2 Build 27045800)
// Architecture: x86-64 (MSVC ABI, /std:c++20 /W4)
// ============================================================================

#include <cstdint>

namespace cs2::pulse_system {

inline constexpr const char* PULSESYSTEM_INTERFACE_VERSION = "IPulseSystem_001";

struct CPulse_OutflowConnection {
    std::uint64_t source_outflow_name{0}; // +0x0000 (PulseSymbol_t)
    std::int32_t dest_chunk{-1};          // +0x0008 (PulseRuntimeChunkIndex_t)
    std::int32_t instruction_index{0};    // +0x000C
};

struct PGDInstruction_t {
    std::uint16_t opcode{0};
    std::uint16_t domain_id{0};
    std::int32_t chunk_index{0};
    std::uint64_t arg0{0};
    std::uint64_t arg1{0};
    std::uint64_t arg2{0};
    std::uint64_t arg3{0};
    std::uint64_t arg4{0};
    std::uint64_t arg5{0};
};
static_assert(sizeof(PGDInstruction_t) == 56, "PGDInstruction_t must match 56-byte bytecode stride");

class IPulseGraphInstance;

/// Pure virtual interface for Source 2 `IPulseSystem_001` (`pulse_system.dll`).
class IPulseSystem {
public:
    virtual ~IPulseSystem() = default;

    /// Initializes Pulse bytecode VM, opcode dispatch tables, and coroutine pool.
    virtual bool Init() = 0;

    /// Shuts down active Pulse graph instances and fiber cursors.
    virtual void Shutdown() = 0;

    /// Instantiates a compiled `.vpulse_c` graph definition.
    virtual IPulseGraphInstance* CreateGraphInstance(const char* graph_name) = 0;

    /// Advances all active Pulse coroutine cursors for the current simulation step.
    virtual void UpdateGraphs(float delta_seconds) = 0;

    /// Returns active graph instance count.
    virtual std::uint32_t GetActiveGraphCount() const = 0;
};

} // namespace cs2::pulse_system
