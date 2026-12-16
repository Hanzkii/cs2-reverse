#include "pulse_interpreter.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>

namespace cs2::pulse_system {

namespace {

int StricmpAscii(const std::string& a, const std::string& b) {
    const std::size_t n = std::min(a.size(), b.size());
    for (std::size_t i = 0; i < n; ++i) {
        const unsigned char ca = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(a[i])));
        const unsigned char cb = static_cast<unsigned char>(std::tolower(static_cast<unsigned char>(b[i])));
        if (ca != cb) {
            return ca < cb ? -1 : 1;
        }
    }
    if (a.size() == b.size()) return 0;
    return a.size() < b.size() ? -1 : 1;
}

bool FloatApproxEq(float a, float b) noexcept {
    // Matches pulse_system.dll @ 0x1800b3d60 case 0x56 (relative tolerance 0.001f, floor 1.0f)
    const float maxAbs = std::max({1.0f, std::fabs(a), std::fabs(b)});
    return std::fabs(a - b) <= maxAbs * 0.001f;
}

bool VecApproxEq(float a, float b) noexcept {
    // Matches pulse_system.dll @ 0x1800b3d60 cases 0x57..0x5A (component-wise 0.001f)
    return std::fabs(a - b) <= 0.001f;
}

template <typename T>
T ReadReg(const CPulseExecCursor& cursor, std::int16_t regIdx, T fallback = T{}) {
    if (regIdx < 0 || static_cast<std::size_t>(regIdx) >= cursor.registers.size()) {
        return fallback;
    }
    if (const auto* val = std::get_if<T>(&cursor.registers[static_cast<std::size_t>(regIdx)])) {
        return *val;
    }
    return fallback;
}

void WriteReg(CPulseExecCursor& cursor, std::int16_t regIdx, PulseRegisterValue_t val) {
    if (regIdx < 0) return;
    const auto idx = static_cast<std::size_t>(regIdx);
    if (idx >= cursor.registers.size()) {
        cursor.registers.resize(idx + 1);
    }
    cursor.registers[idx] = std::move(val);
}

std::int32_t ClampElemIndex(std::int32_t idx, std::int32_t maxIndex) noexcept {
    if (idx < 1) return 0;
    return idx < maxIndex ? idx : maxIndex;
}

} // namespace

void CPulseInterpreter::LoadChunks(std::vector<PulseRuntimeChunk_t> chunks) {
    m_Chunks = std::move(chunks);
}

void CPulseInterpreter::SetConstant(std::uint16_t index, PulseRegisterValue_t value) {
    m_Constants[index] = std::move(value);
}

void CPulseInterpreter::SetVariable(std::int32_t varIndex, PulseRegisterValue_t value) {
    m_Variables[varIndex] = std::move(value);
}

const PulseRegisterValue_t* CPulseInterpreter::GetVariable(std::int32_t varIndex) const {
    const auto it = m_Variables.find(varIndex);
    return it != m_Variables.end() ? &it->second : nullptr;
}

void CPulseInterpreter::RegisterCellHandler(std::int32_t bindingIndex, PulseCellInvokeFn fn) {
    m_CellHandlers[bindingIndex] = std::move(fn);
}

std::uint32_t CPulseInterpreter::SpawnCursor(std::int32_t startChunk, std::int32_t startInstruction) {
    auto cursor = std::make_unique<CPulseExecCursor>();
    cursor->cursorId = m_NextCursorId++;
    cursor->state = PulseCursorState_t::Active;
    cursor->flags = PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP;
    cursor->chunkIndex = startChunk;
    cursor->instructionIndex = startInstruction;
    if (startChunk >= 0 && static_cast<std::size_t>(startChunk) < m_Chunks.size()) {
        cursor->registers.resize(static_cast<std::size_t>(
            std::max<std::int32_t>(16, m_Chunks[static_cast<std::size_t>(startChunk)].registerCount)));
    } else {
        cursor->registers.resize(32);
    }
    const std::uint32_t id = cursor->cursorId;
    m_Cursors.push_back(std::move(cursor));
    return id;
}

CPulseExecCursor* CPulseInterpreter::GetCursor(std::uint32_t cursorId) {
    for (auto& c : m_Cursors) {
        if (c->cursorId == cursorId) return c.get();
    }
    return nullptr;
}

const CPulseExecCursor* CPulseInterpreter::GetCursor(std::uint32_t cursorId) const {
    for (const auto& c : m_Cursors) {
        if (c->cursorId == cursorId) return c.get();
    }
    return nullptr;
}

void CPulseInterpreter::JumpToInstruction(
    CPulseExecCursor& cursor,
    std::int32_t chunk,
    std::int32_t instruction,
    std::int32_t callInfoIndex) {
    // Matches CPulseExecCursor_JumpToInstruction (pulse_system.dll @ 0x1800515b0)
    if (chunk == -1 && instruction == -1) {
        cursor.state = PulseCursorState_t::Terminated;
        return;
    }
    if (callInfoIndex != -1) {
        PulseCallStackFrame_t frame;
        frame.returnChunk = cursor.chunkIndex;
        frame.returnInstruction = cursor.instructionIndex + 1;
        frame.callInfoIndex = callInfoIndex;
        frame.savedRegisters = cursor.registers;
        cursor.callStack.push_back(std::move(frame));
    }
    if ((cursor.flags & PULSE_CURSOR_FLAG_IN_NATIVE_CALL) != 0) {
        cursor.flags |= PULSE_CURSOR_FLAG_NATIVE_CALL_JUMPED;
    }
    cursor.chunkIndex = chunk;
    cursor.instructionIndex = instruction;
    if (chunk >= 0 && static_cast<std::size_t>(chunk) < m_Chunks.size()) {
        const auto regCount = static_cast<std::size_t>(
            std::max<std::int32_t>(16, m_Chunks[static_cast<std::size_t>(chunk)].registerCount));
        if (cursor.registers.size() < regCount) {
            cursor.registers.resize(regCount);
        }
    }
    cursor.flags &= static_cast<std::uint8_t>(~PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP);
}

PulseCursorState_t CPulseInterpreter::ExecuteCursor(std::uint32_t cursorId, std::size_t maxInstructions) {
    CPulseExecCursor* cursorPtr = GetCursor(cursorId);
    if (cursorPtr == nullptr) {
        return PulseCursorState_t::Terminated;
    }
    CPulseExecCursor& cursor = *cursorPtr;
    if (cursor.state != PulseCursorState_t::Active || m_Halted) {
        return cursor.state;
    }

    // Matches CPulseExecCursor_Execute (pulse_system.dll @ 0x180055bd0)
    cursor.flags |= PULSE_CURSOR_FLAG_IN_LOOP;
    std::size_t executed = 0;

    while (cursor.state == PulseCursorState_t::Active) {
        ++executed;
        if (executed > maxInstructions || m_Halted) {
            cursor.state = PulseCursorState_t::Terminated;
            break;
        }
        if (cursor.chunkIndex < 0 || static_cast<std::size_t>(cursor.chunkIndex) >= m_Chunks.size()) {
            cursor.state = PulseCursorState_t::Terminated;
            break;
        }
        const auto& chunk = m_Chunks[static_cast<std::size_t>(cursor.chunkIndex)];
        if (cursor.instructionIndex < 0 ||
            static_cast<std::size_t>(cursor.instructionIndex) >= chunk.instructions.size()) {
            cursor.state = PulseCursorState_t::Terminated;
            break;
        }

        const PGDInstruction_t& inst = chunk.instructions[static_cast<std::size_t>(cursor.instructionIndex)];
        ExecuteInstruction(cursor, inst);

        if (cursor.state != PulseCursorState_t::Active) {
            break;
        }
        if ((cursor.flags & PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP) != 0) {
            ++cursor.instructionIndex;
        }
        cursor.flags |= PULSE_CURSOR_FLAG_AUTO_INCREMENT_IP;
    }

    cursor.flags &= static_cast<std::uint8_t>(~PULSE_CURSOR_FLAG_IN_LOOP);
    return cursor.state;
}

void CPulseInterpreter::UpdateTimers(float currentGameTime, std::size_t maxInstructionsPerCursor) {
    const std::size_t count = m_Cursors.size();
    for (std::size_t i = 0; i < count; ++i) {
        if (m_Cursors[i]->state == PulseCursorState_t::Yielded &&
            currentGameTime >= m_Cursors[i]->wakeGameTime) {
            m_Cursors[i]->state = PulseCursorState_t::Active;
            ExecuteCursor(m_Cursors[i]->cursorId, maxInstructionsPerCursor);
        }
    }
}

void CPulseInterpreter::ExecuteInstruction(CPulseExecCursor& cursor, const PGDInstruction_t& inst) {
    // Matches PulseExecuteInstruction (pulse_system.dll @ 0x1800b3d60)
    switch (inst.m_nCode) {
    case PulseInstructionCode_t::NOP:
    case PulseInstructionCode_t::LAST_SERIALIZED_CODE:
        break;

    case PulseInstructionCode_t::IMMEDIATE_HALT:
        cursor.state = PulseCursorState_t::Terminated;
        break;

    case PulseInstructionCode_t::RETURN_VOID:
        if (cursor.callStack.empty()) {
            cursor.state = PulseCursorState_t::Terminated;
        } else {
            const PulseCallStackFrame_t frame = std::move(cursor.callStack.back());
            cursor.callStack.pop_back();
            cursor.registers = frame.savedRegisters;
            JumpToInstruction(cursor, frame.returnChunk, frame.returnInstruction);
        }
        break;

    case PulseInstructionCode_t::RETURN_VALUE:
        if (inst.m_nReg0 >= 0 && static_cast<std::size_t>(inst.m_nReg0) < cursor.registers.size()) {
            cursor.returnValue = cursor.registers[static_cast<std::size_t>(inst.m_nReg0)];
        }
        if (cursor.callStack.empty()) {
            cursor.state = PulseCursorState_t::Terminated;
        } else {
            const PulseCallStackFrame_t frame = std::move(cursor.callStack.back());
            cursor.callStack.pop_back();
            cursor.registers = frame.savedRegisters;
            JumpToInstruction(cursor, frame.returnChunk, frame.returnInstruction);
        }
        break;

    case PulseInstructionCode_t::LOOP_BREAK:
        while (!cursor.callStack.empty()) {
            const PulseCallStackFrame_t frame = std::move(cursor.callStack.back());
            cursor.callStack.pop_back();
            if (frame.loopBreakChunk != -1) {
                cursor.registers = frame.savedRegisters;
                JumpToInstruction(cursor, frame.loopBreakChunk, frame.loopBreakInstruction);
                return;
            }
        }
        cursor.state = PulseCursorState_t::Terminated;
        break;

    case PulseInstructionCode_t::JUMP:
        JumpToInstruction(cursor, cursor.chunkIndex, inst.m_nDestInstruction);
        break;

    case PulseInstructionCode_t::JUMP_COND:
        if (ReadReg<bool>(cursor, inst.m_nReg0, false)) {
            JumpToInstruction(cursor, cursor.chunkIndex, inst.m_nDestInstruction);
        }
        break;

    case PulseInstructionCode_t::CHUNK_LEAP:
        JumpToInstruction(cursor, inst.m_nChunk, 0);
        break;

    case PulseInstructionCode_t::CHUNK_LEAP_COND:
        if (ReadReg<bool>(cursor, inst.m_nReg0, false)) {
            JumpToInstruction(cursor, inst.m_nChunk, 0);
        }
        break;

    case PulseInstructionCode_t::PULSE_CALL_SYNC:
        JumpToInstruction(cursor, inst.m_nChunk, inst.m_nDestInstruction, inst.m_nCallInfoIndex);
        break;

    case PulseInstructionCode_t::PULSE_CALL_ASYNC_FIRE: {
        const std::uint32_t childId = SpawnCursor(inst.m_nChunk, inst.m_nDestInstruction);
        if (CPulseExecCursor* child = GetCursor(childId)) {
            child->parentCursorId = cursor.cursorId;
            ExecuteCursor(childId);
        }
        break;
    }

    case PulseInstructionCode_t::CREATE_CHILD_CURSOR_OUTFLOW: {
        const std::uint32_t childId = SpawnCursor(inst.m_nChunk, inst.m_nDestInstruction);
        if (CPulseExecCursor* child = GetCursor(childId)) {
            child->parentCursorId = cursor.cursorId;
            child->registers = cursor.registers;
        }
        break;
    }

    case PulseInstructionCode_t::CELL_INVOKE:
    case PulseInstructionCode_t::LIBRARY_INVOKE: {
        const auto it = m_CellHandlers.find(inst.m_nInvokeBindingIndex);
        if (it != m_CellHandlers.end()) {
            cursor.flags = static_cast<std::uint8_t>((cursor.flags & ~PULSE_CURSOR_FLAG_NATIVE_CALL_JUMPED) |
                                                     PULSE_CURSOR_FLAG_IN_NATIVE_CALL);
            it->second(cursor, inst);
            cursor.flags &= static_cast<std::uint8_t>(~PULSE_CURSOR_FLAG_IN_NATIVE_CALL);
        }
        break;
    }

    case PulseInstructionCode_t::SET_VAR:
    case PulseInstructionCode_t::SET_VAR_OBSERVABLE:
        if (inst.m_nReg0 >= 0 && static_cast<std::size_t>(inst.m_nReg0) < cursor.registers.size()) {
            m_Variables[inst.m_nVar] = cursor.registers[static_cast<std::size_t>(inst.m_nReg0)];
        }
        break;

    case PulseInstructionCode_t::GET_VAR:
        if (const auto* val = GetVariable(inst.m_nVar)) {
            WriteReg(cursor, inst.m_nReg0, *val);
        }
        break;

    case PulseInstructionCode_t::GET_VAR_DETACH:
        if (const auto* val = GetVariable(inst.m_nVar)) {
            WriteReg(cursor, inst.m_nReg0, *val);
            m_Variables.erase(inst.m_nVar);
        }
        break;

    case PulseInstructionCode_t::GET_CONST:
        if (const auto it = m_Constants.find(inst.m_nConstIdx); it != m_Constants.end()) {
            WriteReg(cursor, inst.m_nReg0, it->second);
        }
        break;

    case PulseInstructionCode_t::GET_CONST_INLINE_STORAGE: {
        std::int32_t inlineVal = 0;
        std::memcpy(&inlineVal, inst.m_InlineStorage + 8, sizeof(inlineVal));
        WriteReg(cursor, inst.m_nReg0, inlineVal);
        break;
    }

    case PulseInstructionCode_t::COPY:
        if (inst.m_nReg1 >= 0 && static_cast<std::size_t>(inst.m_nReg1) < cursor.registers.size()) {
            WriteReg(cursor, inst.m_nReg0, cursor.registers[static_cast<std::size_t>(inst.m_nReg1)]);
        }
        break;

    case PulseInstructionCode_t::NOT:
        WriteReg(cursor, inst.m_nReg0, !ReadReg<bool>(cursor, inst.m_nReg1, false));
        break;

    case PulseInstructionCode_t::AND:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<bool>(cursor, inst.m_nReg1, false) && ReadReg<bool>(cursor, inst.m_nReg2, false));
        break;

    case PulseInstructionCode_t::OR:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<bool>(cursor, inst.m_nReg1, false) || ReadReg<bool>(cursor, inst.m_nReg2, false));
        break;

    case PulseInstructionCode_t::NEGATE_INT:
        WriteReg(cursor, inst.m_nReg0, -ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0));
        break;

    case PulseInstructionCode_t::NEGATE_FLOAT:
        WriteReg(cursor, inst.m_nReg0, -ReadReg<float>(cursor, inst.m_nReg1, 0.0f));
        break;

    case PulseInstructionCode_t::NEGATE_VEC2: {
        const auto v = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        WriteReg(cursor, inst.m_nReg0, PulseVec2_t{-v.x, -v.y});
        break;
    }

    case PulseInstructionCode_t::NEGATE_VEC3: {
        const auto v = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        WriteReg(cursor, inst.m_nReg0, PulseVec3_t{-v.x, -v.y, -v.z});
        break;
    }

    case PulseInstructionCode_t::NEGATE_VEC4: {
        const auto v = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        WriteReg(cursor, inst.m_nReg0, PulseVec4_t{-v.x, -v.y, -v.z, -v.w});
        break;
    }

    case PulseInstructionCode_t::ADD_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) +
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::ADD_FLOAT:
    case PulseInstructionCode_t::ADD_GAMETIME_FLOAT:
    case PulseInstructionCode_t::ADD_FLOAT_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) +
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::ADD_STRING:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::string>(cursor, inst.m_nReg1) + ReadReg<std::string>(cursor, inst.m_nReg2));
        break;

    case PulseInstructionCode_t::ADD_VEC2: {
        const auto a = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec2_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec2_t{a.x + b.x, a.y + b.y});
        break;
    }

    case PulseInstructionCode_t::ADD_VEC3:
    case PulseInstructionCode_t::ADD_VEC3WS_VEC3:
    case PulseInstructionCode_t::ADD_VEC3_VEC3WS: {
        const auto a = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec3_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec3_t{a.x + b.x, a.y + b.y, a.z + b.z});
        break;
    }

    case PulseInstructionCode_t::ADD_VEC4: {
        const auto a = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec4_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec4_t{a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w});
        break;
    }

    case PulseInstructionCode_t::SUB_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) -
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::SUB_FLOAT:
    case PulseInstructionCode_t::SUB_GAMETIME_FLOAT:
    case PulseInstructionCode_t::SUB_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) -
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::SUB_VEC2: {
        const auto a = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec2_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec2_t{a.x - b.x, a.y - b.y});
        break;
    }

    case PulseInstructionCode_t::SUB_VEC3:
    case PulseInstructionCode_t::SUB_VEC3WS_VEC3:
    case PulseInstructionCode_t::SUB_VEC3WS_VEC3WS: {
        const auto a = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec3_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec3_t{a.x - b.x, a.y - b.y, a.z - b.z});
        break;
    }

    case PulseInstructionCode_t::SUB_VEC4: {
        const auto a = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec4_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, PulseVec4_t{a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w});
        break;
    }

    case PulseInstructionCode_t::MUL_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) *
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::MUL_FLOAT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) *
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::DIV_FLOAT: {
        const float b = ReadReg<float>(cursor, inst.m_nReg2, 0.0f);
        WriteReg(cursor, inst.m_nReg0, ReadReg<float>(cursor, inst.m_nReg1, 0.0f) / b);
        break;
    }

    case PulseInstructionCode_t::MOD_INT: {
        const std::int32_t b = ReadReg<std::int32_t>(cursor, inst.m_nReg2, 1);
        WriteReg(cursor, inst.m_nReg0, b != 0 ? ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) % b : 0);
        break;
    }

    case PulseInstructionCode_t::MOD_FLOAT:
        WriteReg(cursor, inst.m_nReg0,
                 std::fmod(ReadReg<float>(cursor, inst.m_nReg1, 0.0f),
                           ReadReg<float>(cursor, inst.m_nReg2, 1.0f)));
        break;

    case PulseInstructionCode_t::LT_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) <
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::LT_FLOAT:
    case PulseInstructionCode_t::LT_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) <
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::LTE_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) <=
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::LTE_FLOAT:
    case PulseInstructionCode_t::LTE_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) <=
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::EQ_BOOL:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<bool>(cursor, inst.m_nReg1, false) ==
                     ReadReg<bool>(cursor, inst.m_nReg2, false));
        break;

    case PulseInstructionCode_t::EQ_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) ==
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::EQ_FLOAT:
        WriteReg(cursor, inst.m_nReg0,
                 FloatApproxEq(ReadReg<float>(cursor, inst.m_nReg1, 0.0f),
                               ReadReg<float>(cursor, inst.m_nReg2, 0.0f)));
        break;

    case PulseInstructionCode_t::EQ_VEC2: {
        const auto a = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec2_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y));
        break;
    }

    case PulseInstructionCode_t::EQ_VEC3:
    case PulseInstructionCode_t::EQ_VEC3WS: {
        const auto a = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec3_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0,
                 VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y) && VecApproxEq(a.z, b.z));
        break;
    }

    case PulseInstructionCode_t::EQ_VEC4: {
        const auto a = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec4_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0,
                 VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y) &&
                     VecApproxEq(a.z, b.z) && VecApproxEq(a.w, b.w));
        break;
    }

    case PulseInstructionCode_t::EQ_STRING:
        WriteReg(cursor, inst.m_nReg0,
                 StricmpAscii(ReadReg<std::string>(cursor, inst.m_nReg1),
                              ReadReg<std::string>(cursor, inst.m_nReg2)) == 0);
        break;

    case PulseInstructionCode_t::EQ_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) ==
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::NE_BOOL:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<bool>(cursor, inst.m_nReg1, false) !=
                     ReadReg<bool>(cursor, inst.m_nReg2, false));
        break;

    case PulseInstructionCode_t::NE_INT:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<std::int32_t>(cursor, inst.m_nReg1, 0) !=
                     ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0));
        break;

    case PulseInstructionCode_t::NE_FLOAT:
        WriteReg(cursor, inst.m_nReg0,
                 !FloatApproxEq(ReadReg<float>(cursor, inst.m_nReg1, 0.0f),
                                ReadReg<float>(cursor, inst.m_nReg2, 0.0f)));
        break;

    case PulseInstructionCode_t::NE_VEC2: {
        const auto a = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec2_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0, !(VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y)));
        break;
    }

    case PulseInstructionCode_t::NE_VEC3:
    case PulseInstructionCode_t::NE_VEC3WS: {
        const auto a = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec3_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0,
                 !(VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y) && VecApproxEq(a.z, b.z)));
        break;
    }

    case PulseInstructionCode_t::NE_VEC4: {
        const auto a = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const auto b = ReadReg<PulseVec4_t>(cursor, inst.m_nReg2);
        WriteReg(cursor, inst.m_nReg0,
                 !(VecApproxEq(a.x, b.x) && VecApproxEq(a.y, b.y) &&
                   VecApproxEq(a.z, b.z) && VecApproxEq(a.w, b.w)));
        break;
    }

    case PulseInstructionCode_t::NE_STRING:
        WriteReg(cursor, inst.m_nReg0,
                 StricmpAscii(ReadReg<std::string>(cursor, inst.m_nReg1),
                              ReadReg<std::string>(cursor, inst.m_nReg2)) != 0);
        break;

    case PulseInstructionCode_t::NE_GAMETIME:
        WriteReg(cursor, inst.m_nReg0,
                 ReadReg<float>(cursor, inst.m_nReg1, 0.0f) !=
                     ReadReg<float>(cursor, inst.m_nReg2, 0.0f));
        break;

    case PulseInstructionCode_t::SCALE_VEC2: {
        const auto v = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const float s = ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec2_t{v.x * s, v.y * s});
        break;
    }

    case PulseInstructionCode_t::SCALE_VEC3: {
        const auto v = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const float s = ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec3_t{v.x * s, v.y * s, v.z * s});
        break;
    }

    case PulseInstructionCode_t::SCALE_VEC4: {
        const auto v = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const float s = ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec4_t{v.x * s, v.y * s, v.z * s, v.w * s});
        break;
    }

    case PulseInstructionCode_t::SCALE_INV_VEC2: {
        const auto v = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const float inv = 1.0f / ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec2_t{v.x * inv, v.y * inv});
        break;
    }

    case PulseInstructionCode_t::SCALE_INV_VEC3: {
        const auto v = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const float inv = 1.0f / ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec3_t{v.x * inv, v.y * inv, v.z * inv});
        break;
    }

    case PulseInstructionCode_t::SCALE_INV_VEC4: {
        const auto v = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const float s = ReadReg<float>(cursor, inst.m_nReg2, 1.0f);
        WriteReg(cursor, inst.m_nReg0, PulseVec4_t{v.x / s, v.y / s, v.z / s, v.w / s});
        break;
    }

    case PulseInstructionCode_t::ELEMENT_ACCESS_VEC2: {
        const auto v = ReadReg<PulseVec2_t>(cursor, inst.m_nReg1);
        const std::int32_t idx = ClampElemIndex(ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0), 2);
        const float comps[3] = {v.x, v.y, 0.0f};
        WriteReg(cursor, inst.m_nReg0, comps[idx]);
        break;
    }

    case PulseInstructionCode_t::ELEMENT_ACCESS_VEC3:
    case PulseInstructionCode_t::ELEMENT_ACCESS_VEC3WS: {
        const auto v = ReadReg<PulseVec3_t>(cursor, inst.m_nReg1);
        const std::int32_t idx = ClampElemIndex(ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0), 3);
        const float comps[4] = {v.x, v.y, v.z, 0.0f};
        WriteReg(cursor, inst.m_nReg0, comps[idx]);
        break;
    }

    case PulseInstructionCode_t::ELEMENT_ACCESS_VEC4: {
        const auto v = ReadReg<PulseVec4_t>(cursor, inst.m_nReg1);
        const std::int32_t idx = ClampElemIndex(ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0), 4);
        const float comps[5] = {v.x, v.y, v.z, v.w, 0.0f};
        WriteReg(cursor, inst.m_nReg0, comps[idx]);
        break;
    }

    case PulseInstructionCode_t::ELEMENT_ACCESS_COLOR_RGB: {
        const auto c = ReadReg<PulseColorRGB_t>(cursor, inst.m_nReg1);
        const std::int32_t idx = ClampElemIndex(ReadReg<std::int32_t>(cursor, inst.m_nReg2, 0), 2);
        const std::uint8_t comps[3] = {c.r, c.g, c.b};
        WriteReg(cursor, inst.m_nReg0, static_cast<std::int32_t>(comps[idx]));
        break;
    }

    default:
        break;
    }
}

} // namespace cs2::pulse_system
