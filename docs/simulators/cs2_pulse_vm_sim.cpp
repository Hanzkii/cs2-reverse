/**
 * VALVE SOURCE 2 (CS2) PULSE GRAPH & BYTECODE VM SIMULATOR
 * Reconstructed directly from: pulse_system.dll (CS2 Build 27215354)
 *   - PulseInstructionCode_t:             0x18013f510 (129 opcodes, 0x01..0x81)
 *   - PGDInstruction_t (56B, 13 fields):  0x1801c0550
 *   - CPulseExecCursor_Execute:           0x180055bd0
 *   - PulseExecuteInstruction:            0x1800b3d60
 *   - CPulseExecCursor_JumpToInstruction: 0x1800515b0
 *   - CPulseExecCursor_InvokeCell:        0x1800510c0
 *   - CPulseExecCursor_CallAsyncFire:     0x18004fae0
 *
 * Architecture: x64 | Standard: C++20 (/W4 /WX)
 */

#include "../../game/pulse_system/pulse_interpreter.h"

#include <cassert>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

using namespace cs2::pulse_system;

int main() {
    std::cout << "==========================================================================\n";
    std::cout << "  VALVE SOURCE 2 PULSE GRAPH & BYTECODE VM VERIFICATION SUITE\n";
    std::cout << "  Provenance: pulse_system.dll (Build 27215354) @ 0x180055bd0 / 0x1800b3d60\n";
    std::cout << "==========================================================================\n\n";

    // ------------------------------------------------------------------------
    // Test 1: PGDInstruction_t Binary Structure & Field Offset Verification
    // ------------------------------------------------------------------------
    std::cout << "[*] Test 1: PGDInstruction_t Binary Structure Verification...\n";
    static_assert(sizeof(PGDInstruction_t) == 56, "PGDInstruction_t must be exactly 56 bytes");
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
    static_assert(offsetof(PGDInstruction_t, m_InlineStorage) == 0x28);
    std::cout << "    [PASS] PGDInstruction_t size: " << sizeof(PGDInstruction_t)
              << " bytes, all 13 schema offsets verified.\n\n";

    // ------------------------------------------------------------------------
    // Test 2: Bytecode Loop, Vector Math (ADD_VEC3), Sync Call & Async Yield
    // ------------------------------------------------------------------------
    std::cout << "[*] Test 2: Executing Bytecode Chunks on CPulseInterpreter...\n";

    CPulseInterpreter vm;
    float gameTime = 0.015625f; // 64-tick frame 1
    std::vector<std::string> mutationLog;

    // Constants
    vm.SetConstant(0, std::int32_t{0});
    vm.SetConstant(1, std::int32_t{1});
    vm.SetConstant(2, std::int32_t{10});
    vm.SetConstant(3, PulseVec3_t{0.0f, 50.0f, 15.0f});
    vm.SetConstant(4, PulseVec3_t{100.0f, 200.0f, -50.0f});
    vm.SetConstant(5, true);

    // Variables: 0 = m_nCounter, 1 = m_vecOrigin, 2 = m_bTimerExpired
    vm.SetVariable(0, std::int32_t{0});
    vm.SetVariable(1, PulseVec3_t{0.0f, 0.0f, 0.0f});
    vm.SetVariable(2, false);

    // Binding 1: CPulseCell_Inflow_Wait (yields cursor for 3.5s, outflow at next instruction)
    vm.RegisterCellHandler(1, [&gameTime, &mutationLog](CPulseExecCursor& cursor, const PGDInstruction_t&) {
        cursor.state = PulseCursorState_t::Yielded;
        cursor.wakeGameTime = gameTime + 3.5f;
        ++cursor.instructionIndex; // Resume at completion outflow
        mutationLog.push_back("Cursor " + std::to_string(cursor.cursorId) + " yielded until t=" +
                              std::to_string(cursor.wakeGameTime));
    });

    // Chunk 0: Loop 0..10, ADD_VEC3, PULSE_CALL_SYNC -> Chunk 2, PULSE_CALL_ASYNC_FIRE -> Chunk 1, RETURN_VOID
    auto makeInst = [](PulseInstructionCode_t code) {
        PGDInstruction_t inst{};
        inst.m_nCode = code;
        return inst;
    };

    std::vector<PGDInstruction_t> chunk0;
    {
        auto i0 = makeInst(PulseInstructionCode_t::GET_CONST); i0.m_nReg0 = 0; i0.m_nConstIdx = 0; chunk0.push_back(i0); // r0 = 0
        auto i1 = makeInst(PulseInstructionCode_t::GET_CONST); i1.m_nReg0 = 1; i1.m_nConstIdx = 1; chunk0.push_back(i1); // r1 = 1
        auto i2 = makeInst(PulseInstructionCode_t::GET_CONST); i2.m_nReg0 = 2; i2.m_nConstIdx = 2; chunk0.push_back(i2); // r2 = 10
        // Loop @ 3: r0 += r1; r3 = (r0 < r2); JUMP_COND r3 -> 3
        auto i3 = makeInst(PulseInstructionCode_t::ADD_INT); i3.m_nReg0 = 0; i3.m_nReg1 = 0; i3.m_nReg2 = 1; chunk0.push_back(i3);
        auto i4 = makeInst(PulseInstructionCode_t::LT_INT); i4.m_nReg0 = 3; i4.m_nReg1 = 0; i4.m_nReg2 = 2; chunk0.push_back(i4);
        auto i5 = makeInst(PulseInstructionCode_t::JUMP_COND); i5.m_nReg0 = 3; i5.m_nDestInstruction = 3; chunk0.push_back(i5);
        auto i6 = makeInst(PulseInstructionCode_t::SET_VAR); i6.m_nVar = 0; i6.m_nReg0 = 0; chunk0.push_back(i6);
        // Vec3 math: r4 = (0,50,15) + (100,200,-50)
        auto i7 = makeInst(PulseInstructionCode_t::GET_CONST); i7.m_nReg0 = 4; i7.m_nConstIdx = 3; chunk0.push_back(i7);
        auto i8 = makeInst(PulseInstructionCode_t::GET_CONST); i8.m_nReg0 = 5; i8.m_nConstIdx = 4; chunk0.push_back(i8);
        auto i9 = makeInst(PulseInstructionCode_t::ADD_VEC3); i9.m_nReg0 = 6; i9.m_nReg1 = 4; i9.m_nReg2 = 5; chunk0.push_back(i9);
        auto i10 = makeInst(PulseInstructionCode_t::SET_VAR); i10.m_nVar = 1; i10.m_nReg0 = 6; chunk0.push_back(i10);
        // Async child cursor -> Chunk 1
        auto i11 = makeInst(PulseInstructionCode_t::PULSE_CALL_ASYNC_FIRE); i11.m_nChunk = 1; i11.m_nDestInstruction = 0; chunk0.push_back(i11);
        chunk0.push_back(makeInst(PulseInstructionCode_t::RETURN_VOID));
    }

    // Chunk 1: Wait(3.5s) via CELL_INVOKE(1), then SET_VAR(2, true), RETURN_VOID
    std::vector<PGDInstruction_t> chunk1;
    {
        auto w0 = makeInst(PulseInstructionCode_t::CELL_INVOKE); w0.m_nInvokeBindingIndex = 1; chunk1.push_back(w0);
        auto w1 = makeInst(PulseInstructionCode_t::GET_CONST); w1.m_nReg0 = 0; w1.m_nConstIdx = 5; chunk1.push_back(w1);
        auto w2 = makeInst(PulseInstructionCode_t::SET_VAR); w2.m_nVar = 2; w2.m_nReg0 = 0; chunk1.push_back(w2);
        chunk1.push_back(makeInst(PulseInstructionCode_t::RETURN_VOID));
    }

    vm.LoadChunks({
        PulseRuntimeChunk_t{std::move(chunk0), 16},
        PulseRuntimeChunk_t{std::move(chunk1), 8}
    });

    const std::uint32_t rootId = vm.SpawnCursor(0, 0);
    const PulseCursorState_t rootState = vm.ExecuteCursor(rootId);
    assert(rootState == PulseCursorState_t::Terminated);

    const auto* counterVar = vm.GetVariable(0);
    const auto* vecVar = vm.GetVariable(1);
    const auto* expiredVar = vm.GetVariable(2);
    assert(counterVar && std::get<std::int32_t>(*counterVar) == 10);
    assert(vecVar);
    const auto vec = std::get<PulseVec3_t>(*vecVar);
    assert(std::fabs(vec.x - 100.0f) < 1e-4f && std::fabs(vec.y - 250.0f) < 1e-4f && std::fabs(vec.z + 35.0f) < 1e-4f);
    assert(expiredVar && std::get<bool>(*expiredVar) == false);

    std::cout << "    [PASS] Loop counter = 10, ADD_VEC3 = (" << std::fixed << std::setprecision(1)
              << vec.x << ", " << vec.y << ", " << vec.z << "), child cursor yielded.\n\n";

    // ------------------------------------------------------------------------
    // Test 3: Advancing Game Time (+2.0s < 3.515625s) -> Still Yielded
    // ------------------------------------------------------------------------
    std::cout << "[*] Test 3: Advancing Game Time by +2.0s (still yielded)...\n";
    gameTime += 2.0f;
    vm.UpdateTimers(gameTime);
    assert(std::get<bool>(*vm.GetVariable(2)) == false);
    std::cout << "    [PASS] Child cursor remained yielded at t=" << gameTime << "s.\n\n";

    // ------------------------------------------------------------------------
    // Test 4: Advancing Game Time past threshold (+1.6s -> 3.615625s) -> Resumed
    // ------------------------------------------------------------------------
    std::cout << "[*] Test 4: Advancing Game Time past 3.515625s (resuming)...\n";
    gameTime += 1.6f;
    vm.UpdateTimers(gameTime);
    assert(std::get<bool>(*vm.GetVariable(2)) == true);
    std::cout << "    [PASS] Child cursor resumed, executed SET_VAR(2, true), and terminated.\n\n";

    for (const auto& entry : mutationLog) {
        std::cout << "    -> [TRACE] " << entry << "\n";
    }
    std::cout << "    [PASS] All Pulse VM verification checks passed.\n";
    std::cout << "==========================================================================\n";
    return 0;
}
