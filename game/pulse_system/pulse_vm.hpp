#pragma once

// ============================================================================
// Source 2 Pulse Visual Scripting VM Definitions (pulse_system.dll)
// Target Binary: pulse_system.dll (CS2 Build 27459479)
//   ImageBase:       0x180000000
//   SizeOfImage:     0x278000
//   TimeDateStamp:   0x6B208C60
//   EntryRVA:        0x00101F60
//   .pdata entries:  6,354
//
// Exports:
//   BinaryProperties_GetValue: pulse_system.dll @ 0x180021610
//   ExtractModuleMetadata:     pulse_system.dll @ 0x180021A60
//   CreateInterface:           pulse_system.dll @ 0x1800FDEF0 ("IPulseSystem_001" @ 0x18019C5B0)
//   InstallSchemaBindings:     pulse_system.dll @ 0x1801010A0
//   GetResourceManifestCount:  pulse_system.dll @ 0x1801014B0
//   GetResourceManifests:      pulse_system.dll @ 0x1801014C0
//
// Core VM Execution & Dispatch Provenance:
//   CPulseExecCursor_Execute:                  pulse_system.dll @ 0x180055BD0 (stride imul r8, rax, 0x38 @ 0x180055DC2)
//   PulseExecuteInstruction:                   pulse_system.dll @ 0x1800B3D60
//   Opcode Jump Table (130 x uint32 RVA rel):  pulse_system.dll @ 0x1800B6100
//   PulseInstructionDispatchLoop:              pulse_system.dll @ 0x18008F930
//   CPulseExecCursor_JumpToInstruction:        pulse_system.dll @ 0x1800515B0
//   CPulseExecCursor_InvokeCell:               pulse_system.dll @ 0x1800510C0
//   CPulseExecCursor_CallAsyncFire:            pulse_system.dll @ 0x18004FAE0
//   CPulseExecCursor_CreateChildCursorOutflow: pulse_system.dll @ 0x18004D7E0
//   CPulseExecCursor_ReturnValue:              pulse_system.dll @ 0x180050850
//   CPulseExecCursor_LoopBreak:                pulse_system.dll @ 0x18004CE80
//   CPulseExecCursor_Terminate:                pulse_system.dll @ 0x1800505A0
//   CPulseExecFrame_GetDestRegisterPtr:        pulse_system.dll @ 0x1800502A0
//   CPulseExecFrame_GetSrcRegisterPtr:         pulse_system.dll @ 0x180050320
//
// Schema Source: docs/api/v1/schemas/pulse_system.json (131 classes, 15 enums)
// ============================================================================

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace cs2::pulse_system::vm {

// ----------------------------------------------------------------------------
// Constants / Verified Binary Addresses (Build 27459479)
// ----------------------------------------------------------------------------
inline constexpr std::uint64_t kImageBase = 0x180000000ULL;
inline constexpr std::uint32_t kSizeOfImage = 0x278000U;
inline constexpr std::uint32_t kTimeDateStamp = 0x6B208C60U;
inline constexpr std::uint32_t kEntryRva = 0x00101F60U;
inline constexpr std::uint32_t kPdataFunctionCount = 6354U;
inline constexpr std::string_view kInterfaceName = "IPulseSystem_001";
inline constexpr std::uint64_t kInterfaceNameVa = 0x18019C5B0ULL;

inline constexpr std::uint64_t kVaExecCursorExecute = 0x180055BD0ULL;
inline constexpr std::uint64_t kVaExecuteInstruction = 0x1800B3D60ULL;
inline constexpr std::uint64_t kVaOpcodeJumpTable = 0x1800B6100ULL;
inline constexpr std::uint64_t kVaDispatchLoop = 0x18008F930ULL;
inline constexpr std::uint64_t kVaJumpToInstruction = 0x1800515B0ULL;
inline constexpr std::uint64_t kVaInvokeCell = 0x1800510C0ULL;
inline constexpr std::uint64_t kVaCallAsyncFire = 0x18004FAE0ULL;
inline constexpr std::uint64_t kVaCreateChildCursorOutflow = 0x18004D7E0ULL;
inline constexpr std::uint64_t kVaReturnValue = 0x180050850ULL;
inline constexpr std::uint64_t kVaLoopBreak = 0x18004CE80ULL;
inline constexpr std::uint64_t kVaTerminate = 0x1800505A0ULL;
inline constexpr std::uint64_t kVaGetDestRegisterPtr = 0x1800502A0ULL;
inline constexpr std::uint64_t kVaGetSrcRegisterPtr = 0x180050320ULL;

inline constexpr std::size_t kOpcodeCount = 130; // 0x00 .. 0x81 inclusive

// ----------------------------------------------------------------------------
// Boxed Index Types (pulse_system.json)
// ----------------------------------------------------------------------------
struct PulseDocNodeID_t { std::int32_t m_Value; };
struct PulseCursorID_t { std::int32_t m_Value; };
struct PulseCursorYieldToken_t { std::int32_t m_Value; };
struct PulseGraphInstanceID_t { std::uint32_t m_Value; };
struct PulseRuntimeVarIndex_t { std::int32_t m_Value; };
struct PulseRuntimeRegisterIndex_t { std::int16_t m_Value; };
struct PulseRuntimeInvokeIndex_t { std::int32_t m_Value; };
struct PulseRuntimeChunkIndex_t { std::int32_t m_Value; };
struct PulseRuntimeCallInfoIndex_t { std::int32_t m_Value; };
struct PulseRuntimeCellIndex_t { std::int32_t m_Value; };
struct PulseRuntimeEntrypointIndex_t { std::int32_t m_Value; };
struct PulseRuntimeOutputIndex_t { std::int32_t m_Value; };
struct PulseRuntimeConstantIndex_t { std::int16_t m_Value; };
struct PulseRuntimeDomainValueIndex_t { std::int16_t m_Value; };
struct PulseRuntimeBlackboardReferenceIndex_t { std::int16_t m_Value; };
struct PulseRuntimeTempVarBankIndex_t { std::int16_t m_Value; };
struct PulseRuntimeTempVarIndex_t { std::int16_t m_Value; };
struct PulseRuntimeStateOffset_t { std::uint16_t m_Value; };

static_assert(sizeof(PulseRuntimeVarIndex_t) == 4);
static_assert(sizeof(PulseRuntimeRegisterIndex_t) == 2);
static_assert(sizeof(PulseRuntimeInvokeIndex_t) == 4);
static_assert(sizeof(PulseRuntimeChunkIndex_t) == 4);
static_assert(sizeof(PulseRuntimeCallInfoIndex_t) == 4);
static_assert(sizeof(PulseRuntimeConstantIndex_t) == 2);
static_assert(sizeof(PulseRuntimeDomainValueIndex_t) == 2);
static_assert(sizeof(PulseRuntimeBlackboardReferenceIndex_t) == 2);
static_assert(sizeof(PulseRuntimeTempVarIndex_t) == 2);

// ----------------------------------------------------------------------------
// Core VM Enums (pulse_system.json + pulse_system.dll @ 0x18013F310 / 0x18013F358)
// ----------------------------------------------------------------------------

/// PulseInstructionCode_t (size 2, align 2; 130 values: 0x00..0x81)
enum class PulseInstructionCode_t : std::uint16_t {
    INVALID = 0,
    IMMEDIATE_HALT = 1,
    RETURN_VOID = 2,
    RETURN_VALUE = 3,
    LOOP_BREAK = 4,
    NOP = 5,
    JUMP = 6,
    JUMP_COND = 7,
    CHUNK_LEAP = 8,
    CHUNK_LEAP_COND = 9,
    PULSE_CALL_SYNC = 10,
    PULSE_CALL_ASYNC_FIRE = 11,
    CREATE_CHILD_CURSOR_OUTFLOW = 12,
    CELL_INVOKE = 13,
    LIBRARY_INVOKE = 14,
    SET_VAR = 15,
    GET_VAR = 16,
    GET_VAR_DETACH = 17,
    DETACH_REGISTER = 18,
    SET_VAR_ARRAY_ELEMENT_1D = 19,
    SET_VAR_OBSERVABLE = 20,
    GET_CONST = 21,
    GET_ARRAY_ELEMENT = 22,
    GET_DOMAIN_VALUE = 23,
    COPY = 24,
    NOT = 25,
    NEGATE = 26,
    ADD = 27,
    SUB = 28,
    MUL = 29,
    DIV = 30,
    MOD = 31,
    LT = 32,
    LTE = 33,
    EQ = 34,
    NE = 35,
    AND = 36,
    OR = 37,
    SCALE = 38,
    SCALE_INV = 39,
    ELEMENT_ACCESS = 40,
    CONVERT_VALUE = 41,
    REINTERPRET_INSTANCE = 42,
    GET_BLACKBOARD_REFERENCE = 43,
    SET_BLACKBOARD_REFERENCE = 44,
    GET_TEMPVAR = 45,
    SET_TEMPVAR = 46,
    SET_TEMPVAR_OBSERVABLE = 47,
    LAST_SERIALIZED_CODE = 48,
    NEGATE_INT = 49,
    NEGATE_FLOAT = 50,
    NEGATE_VEC2 = 51,
    NEGATE_VEC3 = 52,
    NEGATE_VEC4 = 53,
    ADD_INT = 54,
    ADD_FLOAT = 55,
    ADD_STRING = 56,
    ADD_VEC2 = 57,
    ADD_VEC3 = 58,
    ADD_VEC3WS_VEC3 = 59,
    ADD_VEC3_VEC3WS = 60,
    ADD_VEC4 = 61,
    ADD_GAMETIME_FLOAT = 62,
    ADD_FLOAT_GAMETIME = 63,
    SUB_INT = 64,
    SUB_FLOAT = 65,
    SUB_VEC2 = 66,
    SUB_VEC3 = 67,
    SUB_VEC3WS_VEC3 = 68,
    SUB_VEC3WS_VEC3WS = 69,
    SUB_VEC4 = 70,
    SUB_GAMETIME_FLOAT = 71,
    SUB_GAMETIME = 72,
    MUL_INT = 73,
    MUL_FLOAT = 74,
    DIV_FLOAT = 75,
    MOD_INT = 76,
    MOD_FLOAT = 77,
    LT_INT = 78,
    LT_FLOAT = 79,
    LT_GAMETIME = 80,
    LTE_INT = 81,
    LTE_FLOAT = 82,
    LTE_GAMETIME = 83,
    EQ_BOOL = 84,
    EQ_INT = 85,
    EQ_FLOAT = 86,
    EQ_VEC2 = 87,
    EQ_VEC3 = 88,
    EQ_VEC3WS = 89,
    EQ_VEC4 = 90,
    EQ_STRING = 91,
    EQ_ENTITY_NAME = 92,
    EQ_SCHEMA_ENUM = 93,
    EQ_EHANDLE = 94,
    EQ_PANEL_HANDLE = 95,
    EQ_OPAQUE_HANDLE = 96,
    EQ_TEST_HANDLE = 97,
    EQ_COLOR_RGB = 98,
    EQ_ARRAY = 99,
    EQ_GAMETIME = 100,
    NE_BOOL = 101,
    NE_INT = 102,
    NE_FLOAT = 103,
    NE_VEC2 = 104,
    NE_VEC3 = 105,
    NE_VEC3WS = 106,
    NE_VEC4 = 107,
    NE_STRING = 108,
    NE_ENTITY_NAME = 109,
    NE_SCHEMA_ENUM = 110,
    NE_EHANDLE = 111,
    NE_PANEL_HANDLE = 112,
    NE_OPAQUE_HANDLE = 113,
    NE_TEST_HANDLE = 114,
    NE_COLOR_RGB = 115,
    NE_ARRAY = 116,
    NE_GAMETIME = 117,
    SCALE_VEC3 = 118,
    SCALE_VEC2 = 119,
    SCALE_VEC4 = 120,
    SCALE_INV_VEC3 = 121,
    SCALE_INV_VEC2 = 122,
    SCALE_INV_VEC4 = 123,
    ELEMENT_ACCESS_VEC2 = 124,
    ELEMENT_ACCESS_VEC3 = 125,
    ELEMENT_ACCESS_VEC3WS = 126,
    ELEMENT_ACCESS_VEC4 = 127,
    ELEMENT_ACCESS_COLOR_RGB = 128,
    GET_CONST_INLINE_STORAGE = 129,
};

/// PulseValueType_t (size 4, align 4; -1..33)
enum class PulseValueType_t : std::int32_t {
    PVAL_VOID = -1,
    PVAL_BOOL = 0,
    PVAL_INT = 1,
    PVAL_FLOAT = 2,
    PVAL_STRING = 3,
    PVAL_VEC2 = 4,
    PVAL_VEC3 = 5,
    PVAL_QANGLE = 6,
    PVAL_VEC3_WORLDSPACE = 7,
    PVAL_VEC4 = 8,
    PVAL_TRANSFORM = 9,
    PVAL_TRANSFORM_WORLDSPACE = 10,
    PVAL_COLOR_RGB = 11,
    PVAL_GAMETIME = 12,
    PVAL_EHANDLE = 13,
    PVAL_RESOURCE = 14,
    PVAL_RESOURCE_NAME = 15,
    PVAL_SNDEVT_GUID = 16,
    PVAL_SNDEVT_NAME = 17,
    PVAL_ENTITY_NAME = 18,
    PVAL_OPAQUE_HANDLE = 19,
    PVAL_TYPESAFE_INT = 20,
    PVAL_MODEL_MATERIAL_GROUP = 21,
    PVAL_CURSOR_FLOW = 22,
    PVAL_VARIANT = 23,
    PVAL_UNKNOWN = 24,
    PVAL_SCHEMA_ENUM = 25,
    PVAL_PANORAMA_PANEL_HANDLE = 26,
    PVAL_TEST_HANDLE = 27,
    PVAL_ARRAY = 28,
    PVAL_TYPESAFE_INT64 = 29,
    PVAL_PARTICLE_EHANDLE = 30,
    PVAL_ANIM_SEQUENCE = 31,
    PVAL_VDATA_CHOICE = 32,
    PVAL_COUNT = 33,
};

/// PulseDomainValueType_t (size 4)
enum class PulseDomainValueType_t : std::int32_t {
    INVALID = -1,
    ENTITY_NAME = 0,
    PANEL_ID = 1,
    COUNT = 2,
};

/// PulseMethodCallMode_t (size 4)
enum class PulseMethodCallMode_t : std::int32_t {
    SYNC_WAIT_FOR_COMPLETION = 0,
    ASYNC_FIRE_AND_FORGET = 1,
};

/// PulseCursorCancelPriority_t (size 4)
enum class PulseCursorCancelPriority_t : std::int32_t {
    None = 0,
    CancelOnSucceeded = 1,
    SoftCancel = 2,
    HardCancel = 3,
};

/// PulseCursorWakePriority_t (size 4)
enum class PulseCursorWakePriority_t : std::int32_t {
    WakeElegantly = 0,
    WakeImmediate = 1,
};

/// PulseVariableKeysSource_t (size 4)
enum class PulseVariableKeysSource_t : std::int32_t {
    PRIVATE = 0,
    CPP = 1,
    VMAP = 2,
    VMDL = 3,
    XML = 4,
    VDATA = 5,
    COUNT = 6,
};

/// PulseBestOutflowRules_t (size 4)
enum class PulseBestOutflowRules_t : std::int32_t {
    SORT_BY_NUMBER_OF_VALID_CRITERIA = 0,
    SORT_BY_OUTFLOW_INDEX = 1,
};

/// PulseApiFeature_t (bitflags, size 4)
enum class PulseApiFeature_t : std::uint32_t {
    AF_NONE = 0,
    AF_ENTITIES = 1,
    AF_PANORAMA = 2,
    AF_PARTICLES = 8,
    AF_FAKE_ENTITIES = 16,
    AF_SELECTORS_WITHOUT_REQUIREMENTS = 32,
};

/// EPulseGraphExecutionHistoryFlag (bitflags, size 4)
enum class EPulseGraphExecutionHistoryFlag : std::uint32_t {
    NO_FLAGS = 0,
    CURSOR_ADD_TAG = 1,
    CURSOR_REMOVE_TAG = 2,
    CURSOR_RETIRED = 4,
    CURSOR_CREATE_CHILD = 8,
    REQUIREMENT_PASS = 16,
    REQUIREMENT_FAIL = 32,
    CALL_TO_PULSE = 64,
    RETURN = 128,
};

// ----------------------------------------------------------------------------
// PGDInstruction_t — Fixed 56-byte (0x38) Bytecode Instruction
// Verified against:
//   - pulse_system.json schema offsets (0x00..0x27)
//   - CPulseExecCursor_Execute @ 0x180055DC2 (`imul r8, rax, 0x38`)
//   - CELL_INVOKE @ 0x1800B45E4 (`mov rdx, [r15 + 0x28]`)
//   - LIBRARY_INVOKE @ 0x1800B4607 (`mov rdx, [r15 + 0x28]`)
//   - GET_CONST_INLINE_STORAGE @ 0x1800B5D48 (`add r8, 0x30`)
// ----------------------------------------------------------------------------
struct alignas(8) PGDInstruction_t {
    PulseInstructionCode_t m_nCode;                      // +0x00
    std::uint16_t pad_02;                                // +0x02
    PulseRuntimeVarIndex_t m_nVar;                       // +0x04
    PulseRuntimeRegisterIndex_t m_nReg0;                 // +0x08
    PulseRuntimeRegisterIndex_t m_nReg1;                 // +0x0A
    PulseRuntimeRegisterIndex_t m_nReg2;                 // +0x0C
    std::uint16_t pad_0E;                                // +0x0E
    PulseRuntimeInvokeIndex_t m_nInvokeBindingIndex;     // +0x10
    PulseRuntimeChunkIndex_t m_nChunk;                   // +0x14
    std::int32_t m_nDestInstruction;                     // +0x18
    PulseRuntimeCallInfoIndex_t m_nCallInfoIndex;        // +0x1C
    PulseRuntimeConstantIndex_t m_nConstIdx;             // +0x20
    PulseRuntimeDomainValueIndex_t m_nDomainValueIdx;    // +0x22
    PulseRuntimeBlackboardReferenceIndex_t m_nBlackboardReferenceIdx; // +0x24
    PulseRuntimeTempVarIndex_t m_nTempVarIdx;            // +0x26
    // Runtime tail slots populated post-load (not schema-reflected):
    std::uint64_t m_pInvokeContextOrCallback;            // +0x28 (read by CELL_INVOKE / LIBRARY_INVOKE)
    std::uint8_t m_InlineConstStorage[8];                // +0x30 (passed by GET_CONST_INLINE_STORAGE)
};

static_assert(sizeof(PGDInstruction_t) == 0x38, "PGDInstruction_t must be 56 bytes");
static_assert(offsetof(PGDInstruction_t, m_nCode) == 0x00);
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
static_assert(offsetof(PGDInstruction_t, m_pInvokeContextOrCallback) == 0x28);
static_assert(offsetof(PGDInstruction_t, m_InlineConstStorage) == 0x30);

// ----------------------------------------------------------------------------
// Helper Decoders (pure constexpr, zero dependencies)
// ----------------------------------------------------------------------------
[[nodiscard]] constexpr bool IsValidOpcode(std::uint16_t raw) noexcept {
    return raw <= static_cast<std::uint16_t>(PulseInstructionCode_t::GET_CONST_INLINE_STORAGE);
}

[[nodiscard]] constexpr bool IsSerializedOpcode(PulseInstructionCode_t op) noexcept {
    const auto v = static_cast<std::uint16_t>(op);
    return v > 0 && v < static_cast<std::uint16_t>(PulseInstructionCode_t::LAST_SERIALIZED_CODE);
}

[[nodiscard]] constexpr bool IsTypeSpecializedOpcode(PulseInstructionCode_t op) noexcept {
    const auto v = static_cast<std::uint16_t>(op);
    return v > static_cast<std::uint16_t>(PulseInstructionCode_t::LAST_SERIALIZED_CODE)
        && v <= static_cast<std::uint16_t>(PulseInstructionCode_t::GET_CONST_INLINE_STORAGE);
}

/// Returns true for the 16 opcodes that route to the shared stub @ 0x1800B60D2.
[[nodiscard]] constexpr bool IsStubbedGenericOrInvalid(PulseInstructionCode_t op) noexcept {
    switch (op) {
        case PulseInstructionCode_t::INVALID:
        case PulseInstructionCode_t::NOP:
        case PulseInstructionCode_t::NEGATE:
        case PulseInstructionCode_t::ADD:
        case PulseInstructionCode_t::SUB:
        case PulseInstructionCode_t::MUL:
        case PulseInstructionCode_t::DIV:
        case PulseInstructionCode_t::MOD:
        case PulseInstructionCode_t::LT:
        case PulseInstructionCode_t::LTE:
        case PulseInstructionCode_t::EQ:
        case PulseInstructionCode_t::NE:
        case PulseInstructionCode_t::SCALE:
        case PulseInstructionCode_t::SCALE_INV:
        case PulseInstructionCode_t::ELEMENT_ACCESS:
        case PulseInstructionCode_t::LAST_SERIALIZED_CODE:
            return true;
        default:
            return false;
    }
}

[[nodiscard]] constexpr PulseInstructionCode_t DecodeOpcode(const PGDInstruction_t& insn) noexcept {
    const auto raw = static_cast<std::uint16_t>(insn.m_nCode);
    return IsValidOpcode(raw) ? insn.m_nCode : PulseInstructionCode_t::INVALID;
}

[[nodiscard]] constexpr std::string_view OpcodeName(PulseInstructionCode_t op) noexcept {
    constexpr std::array<std::string_view, kOpcodeCount> kNames = {
        "INVALID", "IMMEDIATE_HALT", "RETURN_VOID", "RETURN_VALUE", "LOOP_BREAK",
        "NOP", "JUMP", "JUMP_COND", "CHUNK_LEAP", "CHUNK_LEAP_COND",
        "PULSE_CALL_SYNC", "PULSE_CALL_ASYNC_FIRE", "CREATE_CHILD_CURSOR_OUTFLOW",
        "CELL_INVOKE", "LIBRARY_INVOKE", "SET_VAR", "GET_VAR", "GET_VAR_DETACH",
        "DETACH_REGISTER", "SET_VAR_ARRAY_ELEMENT_1D", "SET_VAR_OBSERVABLE",
        "GET_CONST", "GET_ARRAY_ELEMENT", "GET_DOMAIN_VALUE", "COPY", "NOT",
        "NEGATE", "ADD", "SUB", "MUL", "DIV", "MOD", "LT", "LTE", "EQ", "NE",
        "AND", "OR", "SCALE", "SCALE_INV", "ELEMENT_ACCESS", "CONVERT_VALUE",
        "REINTERPRET_INSTANCE", "GET_BLACKBOARD_REFERENCE", "SET_BLACKBOARD_REFERENCE",
        "GET_TEMPVAR", "SET_TEMPVAR", "SET_TEMPVAR_OBSERVABLE", "LAST_SERIALIZED_CODE",
        "NEGATE_INT", "NEGATE_FLOAT", "NEGATE_VEC2", "NEGATE_VEC3", "NEGATE_VEC4",
        "ADD_INT", "ADD_FLOAT", "ADD_STRING", "ADD_VEC2", "ADD_VEC3",
        "ADD_VEC3WS_VEC3", "ADD_VEC3_VEC3WS", "ADD_VEC4", "ADD_GAMETIME_FLOAT",
        "ADD_FLOAT_GAMETIME", "SUB_INT", "SUB_FLOAT", "SUB_VEC2", "SUB_VEC3",
        "SUB_VEC3WS_VEC3", "SUB_VEC3WS_VEC3WS", "SUB_VEC4", "SUB_GAMETIME_FLOAT",
        "SUB_GAMETIME", "MUL_INT", "MUL_FLOAT", "DIV_FLOAT", "MOD_INT", "MOD_FLOAT",
        "LT_INT", "LT_FLOAT", "LT_GAMETIME", "LTE_INT", "LTE_FLOAT", "LTE_GAMETIME",
        "EQ_BOOL", "EQ_INT", "EQ_FLOAT", "EQ_VEC2", "EQ_VEC3", "EQ_VEC3WS", "EQ_VEC4",
        "EQ_STRING", "EQ_ENTITY_NAME", "EQ_SCHEMA_ENUM", "EQ_EHANDLE", "EQ_PANEL_HANDLE",
        "EQ_OPAQUE_HANDLE", "EQ_TEST_HANDLE", "EQ_COLOR_RGB", "EQ_ARRAY", "EQ_GAMETIME",
        "NE_BOOL", "NE_INT", "NE_FLOAT", "NE_VEC2", "NE_VEC3", "NE_VEC3WS", "NE_VEC4",
        "NE_STRING", "NE_ENTITY_NAME", "NE_SCHEMA_ENUM", "NE_EHANDLE", "NE_PANEL_HANDLE",
        "NE_OPAQUE_HANDLE", "NE_TEST_HANDLE", "NE_COLOR_RGB", "NE_ARRAY", "NE_GAMETIME",
        "SCALE_VEC3", "SCALE_VEC2", "SCALE_VEC4", "SCALE_INV_VEC3", "SCALE_INV_VEC2",
        "SCALE_INV_VEC4", "ELEMENT_ACCESS_VEC2", "ELEMENT_ACCESS_VEC3",
        "ELEMENT_ACCESS_VEC3WS", "ELEMENT_ACCESS_VEC4", "ELEMENT_ACCESS_COLOR_RGB",
        "GET_CONST_INLINE_STORAGE",
    };
    const auto idx = static_cast<std::size_t>(op);
    return idx < kNames.size() ? kNames[idx] : std::string_view{"UNKNOWN"};
}

[[nodiscard]] constexpr std::string_view ValueTypeName(PulseValueType_t vt) noexcept {
    switch (vt) {
        case PulseValueType_t::PVAL_VOID: return "PVAL_VOID";
        case PulseValueType_t::PVAL_BOOL: return "PVAL_BOOL";
        case PulseValueType_t::PVAL_INT: return "PVAL_INT";
        case PulseValueType_t::PVAL_FLOAT: return "PVAL_FLOAT";
        case PulseValueType_t::PVAL_STRING: return "PVAL_STRING";
        case PulseValueType_t::PVAL_VEC2: return "PVAL_VEC2";
        case PulseValueType_t::PVAL_VEC3: return "PVAL_VEC3";
        case PulseValueType_t::PVAL_QANGLE: return "PVAL_QANGLE";
        case PulseValueType_t::PVAL_VEC3_WORLDSPACE: return "PVAL_VEC3_WORLDSPACE";
        case PulseValueType_t::PVAL_VEC4: return "PVAL_VEC4";
        case PulseValueType_t::PVAL_TRANSFORM: return "PVAL_TRANSFORM";
        case PulseValueType_t::PVAL_TRANSFORM_WORLDSPACE: return "PVAL_TRANSFORM_WORLDSPACE";
        case PulseValueType_t::PVAL_COLOR_RGB: return "PVAL_COLOR_RGB";
        case PulseValueType_t::PVAL_GAMETIME: return "PVAL_GAMETIME";
        case PulseValueType_t::PVAL_EHANDLE: return "PVAL_EHANDLE";
        case PulseValueType_t::PVAL_RESOURCE: return "PVAL_RESOURCE";
        case PulseValueType_t::PVAL_RESOURCE_NAME: return "PVAL_RESOURCE_NAME";
        case PulseValueType_t::PVAL_SNDEVT_GUID: return "PVAL_SNDEVT_GUID";
        case PulseValueType_t::PVAL_SNDEVT_NAME: return "PVAL_SNDEVT_NAME";
        case PulseValueType_t::PVAL_ENTITY_NAME: return "PVAL_ENTITY_NAME";
        case PulseValueType_t::PVAL_OPAQUE_HANDLE: return "PVAL_OPAQUE_HANDLE";
        case PulseValueType_t::PVAL_TYPESAFE_INT: return "PVAL_TYPESAFE_INT";
        case PulseValueType_t::PVAL_MODEL_MATERIAL_GROUP: return "PVAL_MODEL_MATERIAL_GROUP";
        case PulseValueType_t::PVAL_CURSOR_FLOW: return "PVAL_CURSOR_FLOW";
        case PulseValueType_t::PVAL_VARIANT: return "PVAL_VARIANT";
        case PulseValueType_t::PVAL_UNKNOWN: return "PVAL_UNKNOWN";
        case PulseValueType_t::PVAL_SCHEMA_ENUM: return "PVAL_SCHEMA_ENUM";
        case PulseValueType_t::PVAL_PANORAMA_PANEL_HANDLE: return "PVAL_PANORAMA_PANEL_HANDLE";
        case PulseValueType_t::PVAL_TEST_HANDLE: return "PVAL_TEST_HANDLE";
        case PulseValueType_t::PVAL_ARRAY: return "PVAL_ARRAY";
        case PulseValueType_t::PVAL_TYPESAFE_INT64: return "PVAL_TYPESAFE_INT64";
        case PulseValueType_t::PVAL_PARTICLE_EHANDLE: return "PVAL_PARTICLE_EHANDLE";
        case PulseValueType_t::PVAL_ANIM_SEQUENCE: return "PVAL_ANIM_SEQUENCE";
        case PulseValueType_t::PVAL_VDATA_CHOICE: return "PVAL_VDATA_CHOICE";
        case PulseValueType_t::PVAL_COUNT: return "PVAL_COUNT";
        default: return "UNKNOWN";
    }
}

} // namespace cs2::pulse_system::vm
