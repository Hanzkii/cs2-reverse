#ifndef CS2_PULSE_INTERPRETER_H
#define CS2_PULSE_INTERPRETER_H

// ============================================================================
// Source 2 Pulse Bytecode VM & Execution Cursor (pulse_system.dll)
// Target Binary: pulse_system.dll (CS2 Build 27215354)
// Provenance:
//   PulseInstructionCode_t:                    pulse_system.dll @ 0x18013f510
//   PGDInstruction_t (56 bytes, 13 fields):    pulse_system.dll @ 0x1801c0550
//   CPulseExecCursor_Execute:                  pulse_system.dll @ 0x180055bd0
//   PulseExecuteInstruction:                   pulse_system.dll @ 0x1800b3d60
//   CPulseExecCursor_JumpToInstruction:        pulse_system.dll @ 0x1800515b0
//   CPulseExecCursor_InvokeCell:               pulse_system.dll @ 0x1800510c0
//   CPulseExecCursor_CallAsyncFire:            pulse_system.dll @ 0x18004fae0
//   CPulseExecCursor_CreateChildCursorOutflow: pulse_system.dll @ 0x18004d7e0
//   CPulseExecCursor_ReturnValue:              pulse_system.dll @ 0x180050850
//   CPulseExecCursor_LoopBreak:                pulse_system.dll @ 0x18004ce80
//   CPulseExecCursor_Terminate:                pulse_system.dll @ 0x1800505a0
//   CPulseExecFrame_GetDestRegisterPtr:        pulse_system.dll @ 0x1800502a0
//   CPulseExecFrame_GetSrcRegisterPtr:         pulse_system.dll @ 0x180050320
// ============================================================================

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace cs2::pulse_system {

/// Canonical Pulse bytecode opcode enum (`PulseInstructionCode_t`, pulse_system.dll @ 0x18013f510).
enum class PulseInstructionCode_t : std::uint16_t {
    IMMEDIATE_HALT = 0x01,
    RETURN_VOID = 0x02,
    RETURN_VALUE = 0x03,
    LOOP_BREAK = 0x04,
    NOP = 0x05,
    JUMP = 0x06,
    JUMP_COND = 0x07,
    CHUNK_LEAP = 0x08,
    CHUNK_LEAP_COND = 0x09,
    PULSE_CALL_SYNC = 0x0A,
    PULSE_CALL_ASYNC_FIRE = 0x0B,
    CREATE_CHILD_CURSOR_OUTFLOW = 0x0C,
    CELL_INVOKE = 0x0D,
    LIBRARY_INVOKE = 0x0E,
    SET_VAR = 0x0F,
    GET_VAR = 0x10,
    GET_VAR_DETACH = 0x11,
    DETACH_REGISTER = 0x12,
    SET_VAR_ARRAY_ELEMENT_1D = 0x13,
    SET_VAR_OBSERVABLE = 0x14,
    GET_CONST = 0x15,
    GET_ARRAY_ELEMENT = 0x16,
    GET_DOMAIN_VALUE = 0x17,
    COPY = 0x18,
    NOT = 0x19,
    NEGATE = 0x1A,
    ADD = 0x1B,
    SUB = 0x1C,
    MUL = 0x1D,
    DIV = 0x1E,
    MOD = 0x1F,
    LT = 0x20,
    LTE = 0x21,
    EQ = 0x22,
    NE = 0x23,
    AND = 0x24,
    OR = 0x25,
    SCALE = 0x26,
    SCALE_INV = 0x27,
    ELEMENT_ACCESS = 0x28,
    CONVERT_VALUE = 0x29,
    REINTERPRET_INSTANCE = 0x2A,
    GET_BLACKBOARD_REFERENCE = 0x2B,
    SET_BLACKBOARD_REFERENCE = 0x2C,
    GET_TEMPVAR = 0x2D,
    SET_TEMPVAR = 0x2E,
    SET_TEMPVAR_OBSERVABLE = 0x2F,
    LAST_SERIALIZED_CODE = 0x30,
    NEGATE_INT = 0x31,
    NEGATE_FLOAT = 0x32,
    NEGATE_VEC2 = 0x33,
    NEGATE_VEC3 = 0x34,
    NEGATE_VEC4 = 0x35,
    ADD_INT = 0x36,
    ADD_FLOAT = 0x37,
    ADD_STRING = 0x38,
    ADD_VEC2 = 0x39,
    ADD_VEC3 = 0x3A,
    ADD_VEC3WS_VEC3 = 0x3B,
    ADD_VEC3_VEC3WS = 0x3C,
    ADD_VEC4 = 0x3D,
    ADD_GAMETIME_FLOAT = 0x3E,
    ADD_FLOAT_GAMETIME = 0x3F,
    SUB_INT = 0x40,
    SUB_FLOAT = 0x41,
    SUB_VEC2 = 0x42,
    SUB_VEC3 = 0x43,
    SUB_VEC3WS_VEC3 = 0x44,
    SUB_VEC3WS_VEC3WS = 0x45,
    SUB_VEC4 = 0x46,
    SUB_GAMETIME_FLOAT = 0x47,
    SUB_GAMETIME = 0x48,
    MUL_INT = 0x49,
    MUL_FLOAT = 0x4A,
    DIV_FLOAT = 0x4B,
    MOD_INT = 0x4C,
    MOD_FLOAT = 0x4D,
    LT_INT = 0x4E,
    LT_FLOAT = 0x4F,
    LT_GAMETIME = 0x50,
    LTE_INT = 0x51,
    LTE_FLOAT = 0x52,
    LTE_GAMETIME = 0x53,
    EQ_BOOL = 0x54,
    EQ_INT = 0x55,
    EQ_FLOAT = 0x56,
    EQ_VEC2 = 0x57,
    EQ_VEC3 = 0x58,
    EQ_VEC3WS = 0x59,
    EQ_VEC4 = 0x5A,
    EQ_STRING = 0x5B,
    EQ_ENTITY_NAME = 0x5C,
    EQ_SCHEMA_ENUM = 0x5D,
    EQ_EHANDLE = 0x5E,
    EQ_PANEL_HANDLE = 0x5F,
    EQ_OPAQUE_HANDLE = 0x60,
    EQ_TEST_HANDLE = 0x61,
    EQ_COLOR_RGB = 0x62,
    EQ_ARRAY = 0x63,
    EQ_GAMETIME = 0x64,
    NE_BOOL = 0x65,
    NE_INT = 0x66,
    NE_FLOAT = 0x67,
    NE_VEC2 = 0x68,
    NE_VEC3 = 0x69,
    NE_VEC3WS = 0x6A,
    NE_VEC4 = 0x6B,
    NE_STRING = 0x6C,
    NE_ENTITY_NAME = 0x6D,
    NE_SCHEMA_ENUM = 0x6E,
    NE_EHANDLE = 0x6F,
    NE_PANEL_HANDLE = 0x70,
    NE_OPAQUE_HANDLE = 0x71,
    NE_TEST_HANDLE = 0x72,
    NE_COLOR_RGB = 0x73,
    NE_ARRAY = 0x74,
    NE_GAMETIME = 0x75,
    SCALE_VEC3 = 0x76,
    SCALE_VEC2 = 0x77,
    SCALE_VEC4 = 0x78,
    SCALE_INV_VEC3 = 0x79,
    SCALE_INV_VEC2 = 0x7A,
    SCALE_INV_VEC4 = 0x7B,
    ELEMENT_ACCESS_VEC2 = 0x7C,
    ELEMENT_ACCESS_VEC3 = 0x7D,
    ELEMENT_ACCESS_VEC3WS = 0x7E,
    ELEMENT_ACCESS_VEC4 = 0x7F,
    ELEMENT_ACCESS_COLOR_RGB = 0x80,
    GET_CONST_INLINE_STORAGE = 0x81
};

/// Exact 56-byte instruction layout from `PGDInstruction_t` schema (`pulse_system.dll @ 0x1801c0550`).
struct alignas(8) PGDInstruction_t {
    PulseInstructionCode_t m_nCode{PulseInstructionCode_t::NOP}; // +0x00
    std::uint16_t m_nPad0{0};                                    // +0x02
    std::int32_t m_nVar{-1};                                     // +0x04
    std::int16_t m_nReg0{-1};                                    // +0x08 (Dst)
    std::int16_t m_nReg1{-1};                                    // +0x0A (Src A)
    std::int16_t m_nReg2{-1};                                    // +0x0C (Src B)
    std::uint16_t m_nPad1{0};                                    // +0x0E
    std::int32_t m_nInvokeBindingIndex{-1};                      // +0x10
    std::int32_t m_nChunk{-1};                                   // +0x14
    std::int32_t m_nDestInstruction{-1};                         // +0x18
    std::int32_t m_nCallInfoIndex{-1};                           // +0x1C
    std::uint16_t m_nConstIdx{0};                                // +0x20
    std::uint16_t m_nDomainValueIdx{0};                          // +0x22
    std::uint16_t m_nBlackboardReferenceIdx{0};                  // +0x24
    std::uint16_t m_nTempVarIdx{0};                              // +0x26
    std::uint8_t m_InlineStorage[16]{};                          // +0x28..+0x37 (inline const data at +0x30)
};

static_assert(sizeof(PGDInstruction_t) == 56, "PGDInstruction_t must match 56 bytes");
static_assert(offsetof(PGDInstruction_t, m_nVar) == 0x04);
static_assert(offsetof(PGDInstruction_t, m_nReg0) == 0x08);
static_assert(offsetof(PGDInstruction_t, m_nReg1) == 0x0A);
static_assert(offsetof(PGDInstruction_t, m_nReg2) == 0x0C);
static_assert(offsetof(PGDInstruction_t, m_nInvokeBindingIndex) == 0x10);
static_assert(offsetof(PGDInstruction_t, m_nChunk) == 0x14);
static_assert(offsetof(PGDInstruction_t, m_nDestInstruction) == 0x18);
static_assert(offsetof(PGDInstruction_t, m_nCallInfoIndex) == 0x1C);
static_assert(offsetof(PGDInstruction_t, m_nConstIdx) == 0x20);
static_assert(offsetof(PGDInstruction_t, m_nDomainValueIdx) == 0x22);
static_assert(offsetof(PGDInstruction_t, m_nBlackboardReferenceIdx) == 0x24);
static_assert(offsetof(PGDInstruction_t, m_nTempVarIdx) == 0x26);
static_assert(offsetof(PGDInstruction_t, m_InlineStorage) == 0x28);

/// Cursor execution state (`CPulseExecCursor + 0xC8`, pulse_system.dll @ 0x180055bd0 / 0x1800505a0).
enum class PulseCursorState_t : std::int32_t {
    Active = 0,
    Yielded = 1,
    Terminated = 2
};

/// Cursor execution flags (`CPulseExecCursor + 0xD4`, pulse_system.dll @ 0x180055bd0 / 0x1800515b0).
enum PulseCursorFlags_t : std::uint8_t {
    PULSE_CURSOR_FLAG_NONE = 0x00,
    PULSE_CURSOR_FLAG_IN_LOOP = 0x01,
    PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP = 0x02,
    PULSE_CURSOR_FLAG_IN_NATIVE_CALL = 0x04,
    PULSE_CURSOR_FLAG_NATIVE_CALL_JUMPED = 0x08
};

struct PulseVec2_t {
    float x{0.0f}, y{0.0f};
};

struct PulseVec3_t {
    float x{0.0f}, y{0.0f}, z{0.0f};
};

struct PulseVec4_t {
    float x{0.0f}, y{0.0f}, z{0.0f}, w{0.0f};
};

struct PulseColorRGB_t {
    std::uint8_t r{0}, g{0}, b{0}, a{255};
};

using PulseRegisterValue_t = std::variant<
    std::monostate,
    bool,
    std::int32_t,
    float,
    PulseVec2_t,
    PulseVec3_t,
    PulseVec4_t,
    PulseColorRGB_t,
    std::string,
    std::uint64_t>;

struct PulseRuntimeChunk_t {
    std::vector<PGDInstruction_t> instructions;
    std::int32_t registerCount{32};
};

struct PulseCallStackFrame_t {
    std::int32_t returnChunk{-1};
    std::int32_t returnInstruction{-1};
    std::int32_t callInfoIndex{-1};
    std::int32_t loopBreakChunk{-1};
    std::int32_t loopBreakInstruction{-1};
    std::vector<PulseRegisterValue_t> savedRegisters;
};

struct CPulseExecCursor {
    std::uint32_t cursorId{0};                                  // +0xCC
    std::uint32_t parentCursorId{0};                            // +0xD0
    PulseCursorState_t state{PulseCursorState_t::Active};       // +0xC8
    std::uint8_t flags{PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP};    // +0xD4
    std::int32_t chunkIndex{0};                                 // +0x58
    std::int32_t instructionIndex{0};                           // +0x5C
    float wakeGameTime{0.0f};
    std::vector<PulseRegisterValue_t> registers;                // +0x68
    std::vector<PulseCallStackFrame_t> callStack;               // +0x40
    PulseRegisterValue_t returnValue;                           // +0x28
};

using PulseCellInvokeFn = std::function<void(CPulseExecCursor&, const PGDInstruction_t&)>;

/**
 * @brief Clean-room reconstruction of the `pulse_system.dll` bytecode VM & `CPulseExecCursor` engine.
 */
class CPulseInterpreter {
public:
    CPulseInterpreter() = default;

    void LoadChunks(std::vector<PulseRuntimeChunk_t> chunks);
    void SetConstant(std::uint16_t index, PulseRegisterValue_t value);
    void SetVariable(std::int32_t varIndex, PulseRegisterValue_t value);
    [[nodiscard]] const PulseRegisterValue_t* GetVariable(std::int32_t varIndex) const;

    void RegisterCellHandler(std::int32_t bindingIndex, PulseCellInvokeFn fn);

    std::uint32_t SpawnCursor(std::int32_t startChunk = 0, std::int32_t startInstruction = 0);
    [[nodiscard]] CPulseExecCursor* GetCursor(std::uint32_t cursorId);
    [[nodiscard]] const CPulseExecCursor* GetCursor(std::uint32_t cursorId) const;

    /// Matches `CPulseExecCursor_JumpToInstruction` (`pulse_system.dll @ 0x1800515b0`).
    void JumpToInstruction(CPulseExecCursor& cursor, std::int32_t chunk, std::int32_t instruction, std::int32_t callInfoIndex = -1);

    /// Matches `CPulseExecCursor_Execute` (`pulse_system.dll @ 0x180055bd0`).
    PulseCursorState_t ExecuteCursor(std::uint32_t cursorId, std::size_t maxInstructions = 10000);

    /// Advances yielded cursors whose `wakeGameTime <= currentGameTime` and resumes execution.
    void UpdateTimers(float currentGameTime, std::size_t maxInstructionsPerCursor = 10000);

    void SetHalted(bool halted) noexcept { m_Halted = halted; }
    [[nodiscard]] bool IsHalted() const noexcept { return m_Halted; }

private:
    /// Matches `PulseExecuteInstruction` (`pulse_system.dll @ 0x1800b3d60`).
    void ExecuteInstruction(CPulseExecCursor& cursor, const PGDInstruction_t& inst);

    std::vector<PulseRuntimeChunk_t> m_Chunks;
    std::unordered_map<std::uint16_t, PulseRegisterValue_t> m_Constants;
    std::unordered_map<std::int32_t, PulseRegisterValue_t> m_Variables;
    std::unordered_map<std::int32_t, PulseCellInvokeFn> m_CellHandlers;
    std::vector<std::unique_ptr<CPulseExecCursor>> m_Cursors;
    std::uint32_t m_NextCursorId{1};
    bool m_Halted{false};
};

} // namespace cs2::pulse_system

#endif // CS2_PULSE_INTERPRETER_H
