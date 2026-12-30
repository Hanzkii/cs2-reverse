# Pulse Visual Scripting VM Specification (`pulse_system.dll`, CS2 Build `27459479`)

> **Binary**: `pulse_system.dll` (CS2 Build `27459479`, 2,032,280 bytes)
> **Header**: [`game/pulse_system/pulse_vm.hpp`](../game/pulse_system/pulse_vm.hpp)
> **Schema Source**: [`docs/api/v1/schemas/pulse_system.json`](api/v1/schemas/pulse_system.json) (131 classes, 15 enums)
> **Note**: Supersedes the Build `27045800` overview in [`43_pulse_system_architecture.md`](43_pulse_system_architecture.md) with verified `27459479` VAs, the complete 130-entry jump table, and runtime-only `PGDInstruction_t` tail slots.

---

## 1. PE Metadata & Exported Surface

| Property | Value |
| :--- | :--- |
| `ImageBase` | `0x180000000` |
| `SizeOfImage` | `0x278000` |
| `TimeDateStamp` | `0x6B208C60` |
| `EntryRVA` | `0x00101F60` |
| `.pdata` entries | `6,354` |
| Interface token | `IPulseSystem_001` (`pulse_system.dll @ 0x18019C5B0`, RVA `0x19C5B0`) |

### Exports

| Export | RVA | VA |
| :--- | :--- | :--- |
| `BinaryProperties_GetValue` | `0x00021610` | `0x180021610` |
| `ExtractModuleMetadata` | `0x00021A60` | `0x180021A60` |
| `CreateInterface` | `0x000FDEF0` | `0x1800FDEF0` |
| `InstallSchemaBindings` | `0x001010A0` | `0x1801010A0` |
| `GetResourceManifestCount` | `0x001014B0` | `0x1801014B0` |
| `GetResourceManifests` | `0x001014C0` | `0x1801014C0` |

### Sections

| Name | RVA | Virtual Size | Raw Size | Characteristics |
| :--- | :--- | :--- | :--- | :--- |
| `.text` | `0x00001000` | `0x0013991A` | `0x00139A00` | `0x60000020` |
| `.rdata` | `0x0013B000` | `0x000821DA` | `0x00082200` | `0x40000040` |
| `.data` | `0x001BE000` | `0x000A120C` | `0x0001A000` | `0xC0000040` |
| `.pdata` | `0x00260000` | `0x000129D8` | `0x00012A00` | `0x40000040` |
| `.reloc` | `0x00273000` | `0x00004BBC` | `0x00004C00` | `0x42000040` |

---

## 2. Core VM Execution & Helper VAs (Build `27459479`)

All 11 named VM/export signatures in `data/function_signatures.json` resolve with **1 unique match** in Build `27459479`.

| Function | RVA | VA | Role |
| :--- | :--- | :--- | :--- |
| `CPulseExecCursor_Execute` | `0x00055BD0` | `0x180055BD0` | Main cursor loop; fetches `m_Instructions[ip]` using `imul r8, rax, 0x38` (`0x180055DC2`) |
| `PulseExecuteInstruction` | `0x000B3D60` | `0x1800B3D60` | Opcode decoder & switch dispatcher (`cmp eax, 0x81; ja 0x1800B60EA`) |
| Opcode jump table | `0x000B6100` | `0x1800B6100` | 130 × `uint32` RVA-relative targets (`0x00..0x81`, 104 unique handlers) |
| `PulseInstructionDispatchLoop` | `0x0008F930` | `0x18008F930` | Outer dispatch loop (delta `+0x120` from Build `27045800` baseline `0x18008F810`) |
| `CPulseExecCursor_JumpToInstruction` | `0x000515B0` | `0x1800515B0` | Intra-chunk / inter-chunk IP & call-info transition |
| `CPulseExecCursor_InvokeCell` | `0x000510C0` | `0x1800510C0` | Dispatches `CELL_INVOKE` and `LIBRARY_INVOKE` bindings |
| `CPulseExecCursor_CallAsyncFire` | `0x0004FAE0` | `0x18004FAE0` | `PULSE_CALL_ASYNC_FIRE` launcher |
| `CPulseExecCursor_CreateChildCursorOutflow` | `0x0004D7E0` | `0x18004D7E0` | Spawns child cursor for parallel outflow |
| `CPulseExecCursor_ReturnValue` | `0x00050850` | `0x180050850` | `RETURN_VALUE` handler |
| `CPulseExecCursor_LoopBreak` | `0x0004CE80` | `0x18004CE80` | `LOOP_BREAK` handler |
| `CPulseExecCursor_Terminate` | `0x000505A0` | `0x1800505A0` | Cursor termination / cleanup |
| `CPulseExecFrame_GetDestRegisterPtr` | `0x000502A0` | `0x1800502A0` | Resolves writable register pointer (`rcx = cursor + 0x58`) |
| `CPulseExecFrame_GetSrcRegisterPtr` | `0x00050320` | `0x180050320` | Resolves read-only register pointer (`rcx = cursor + 0x58`) |

```mermaid
flowchart TD
    A["CPulseExecCursor_Execute (0x180055BD0)"] --> B["Fetch PGDInstruction_t (stride 0x38 @ 0x180055DC2)"]
    B --> C["PulseExecuteInstruction (0x1800B3D60)"]
    C --> D["Bounds check: eax <= 0x81"]
    D -->|"valid"| E["Jump table @ 0x1800B6100 (130 x uint32 RVA)"]
    D -->|"invalid"| F["Default exit (0x1800B60EA)"]
    E --> G["Control Flow: Jump / Leap / Call / Return"]
    E --> H["Invoke: CELL_INVOKE / LIBRARY_INVOKE -> 0x1800510C0"]
    E --> I["Typed ALU / Cmp / Access (0x31..0x80)"]
    E --> J["Stubbed Generic / Invalid (0x1800B60D2)"]
```

---

## 3. `PGDInstruction_t` Layout (56 bytes / `0x38`)

Schema-reflected fields occupy `0x00..0x27`; the final 16 bytes (`0x28..0x37`) are populated at runtime and directly confirmed by disassembly:

| Offset | Size | Field | Type | Binary Verification |
| :--- | :--- | :--- | :--- | :--- |
| `0x00` | 2 | `m_nCode` | `PulseInstructionCode_t` | `movzx eax, word ptr [r8]` @ `0x1800B3D77` |
| `0x04` | 4 | `m_nVar` | `PulseRuntimeVarIndex_t` | Schema (`pulse_system.json`) |
| `0x08` | 2 | `m_nReg0` | `PulseRuntimeRegisterIndex_t` | `RETURN_VALUE` @ `0x1800B3E4D`, `JUMP_COND` @ `0x1800B3E87` |
| `0x0A` | 2 | `m_nReg1` | `PulseRuntimeRegisterIndex_t` | Schema + binary ALU handlers (`0x1800B5D64`) |
| `0x0C` | 2 | `m_nReg2` | `PulseRuntimeRegisterIndex_t` | Schema + binary ALU handlers (`0x1800B5D75`) |
| `0x10` | 4 | `m_nInvokeBindingIndex` | `PulseRuntimeInvokeIndex_t` | `CELL_INVOKE` @ `0x1800B45C1`, `LIBRARY_INVOKE` @ `0x1800B45FB` |
| `0x14` | 4 | `m_nChunk` | `PulseRuntimeChunkIndex_t` | `CHUNK_LEAP` @ `0x1800B3ED0`, `PULSE_CALL_SYNC` @ `0x1800B3EF5` |
| `0x18` | 4 | `m_nDestInstruction` | `int32` | `JUMP` @ `0x1800B3E6C`, `JUMP_COND` @ `0x1800B3E9E` |
| `0x1C` | 4 | `m_nCallInfoIndex` | `PulseRuntimeCallInfoIndex_t` | `PULSE_CALL_SYNC` @ `0x1800B3EEA` |
| `0x20` | 2 | `m_nConstIdx` | `PulseRuntimeConstantIndex_t` | Schema (`pulse_system.json`) |
| `0x22` | 2 | `m_nDomainValueIdx` | `PulseRuntimeDomainValueIndex_t` | Schema (`pulse_system.json`) |
| `0x24` | 2 | `m_nBlackboardReferenceIdx` | `PulseRuntimeBlackboardReferenceIndex_t` | Schema (`pulse_system.json`) |
| `0x26` | 2 | `m_nTempVarIdx` | `PulseRuntimeTempVarIndex_t` | Schema (`pulse_system.json`) |
| `0x28` | 8 | `m_pInvokeContextOrCallback` | `uint64` (runtime tail) | `mov rdx, [r15 + 0x28]` in `CELL_INVOKE` (`0x1800B45E4`) & `LIBRARY_INVOKE` (`0x1800B4607`) |
| `0x30` | 8 | `m_InlineConstStorage[8]` | `uint8[8]` (runtime tail) | `add r8, 0x30` in `GET_CONST_INLINE_STORAGE` (`0x1800B5D48`) |

---

## 4. Key Runtime Findings: Shared Handlers & Opcode Lowering

Across the **130** opcodes (`0x00..0x81`), the jump table at `0x1800B6100` maps to **104 unique handler blocks**:

- **Shared No-Op / Stub (`0x1800B60D2`, 16 opcodes)**: `INVALID(0x00)`, `NOP(0x05)`, `NEGATE(0x1A)`, `ADD(0x1B)`, `SUB(0x1C)`, `MUL(0x1D)`, `DIV(0x1E)`, `MOD(0x1F)`, `LT(0x20)`, `LTE(0x21)`, `EQ(0x22)`, `NE(0x23)`, `SCALE(0x26)`, `SCALE_INV(0x27)`, `ELEMENT_ACCESS(0x28)`, `LAST_SERIALIZED_CODE(0x30)`. Generic arithmetic/comparison opcodes are lowered into type-specialized runtime opcodes (`0x31..0x80`) before execution.
- **Type-aliased Handler Sharing (9 groups)**:
  - `0x1800B48E5`: `ADD_VEC3WS_VEC3(0x3B)`, `ADD_VEC3_VEC3WS(0x3C)`
  - `0x1800B49BC`: `ADD_FLOAT(0x37)`, `ADD_GAMETIME_FLOAT(0x3E)`, `ADD_FLOAT_GAMETIME(0x3F)`
  - `0x1800B4AED`: `SUB_VEC3WS_VEC3(0x44)`, `SUB_VEC3WS_VEC3WS(0x45)`
  - `0x1800B4BC4`: `SUB_FLOAT(0x41)`, `SUB_GAMETIME_FLOAT(0x47)`, `SUB_GAMETIME(0x48)`
  - `0x1800B53D3`: `EQ_ENTITY_NAME(0x5C)`, `EQ_SCHEMA_ENUM(0x5D)`
  - `0x1800B5620`: `EQ_INT(0x55)`, `EQ_COLOR_RGB(0x62)`
  - `0x1800B5A04`: `NE_ENTITY_NAME(0x6D)`, `NE_SCHEMA_ENUM(0x6E)`
  - `0x1800B5C51`: `NE_INT(0x66)`, `NE_COLOR_RGB(0x73)`
  - `0x1800B5FF0`: `ELEMENT_ACCESS_VEC3(0x7D)`, `ELEMENT_ACCESS_VEC3WS(0x7E)`

---

## 5. Complete `PulseInstructionCode_t` Table (130 Opcodes, Build `27459479`)

String anchors in `.rdata`: `PulseInstructionCode_t @ 0x18013F310`, `PGDInstruction_t @ 0x18013F340`, `IMMEDIATE_HALT @ 0x180140550`, `GET_CONST_INLINE_STORAGE @ 0x180140CD8`.

| Dec | Hex | Opcode | Handler VA | Shared Count |
| ---: | :--- | :--- | :--- | ---: |
|   0 | 0x00 | `INVALID` | `0x1800B60D2` | 16 |
|   1 | 0x01 | `IMMEDIATE_HALT` | `0x1800B3DB0` | 1 |
|   2 | 0x02 | `RETURN_VOID` | `0x1800B3E3E` | 1 |
|   3 | 0x03 | `RETURN_VALUE` | `0x1800B3E4D` | 1 |
|   4 | 0x04 | `LOOP_BREAK` | `0x1800B3E5F` | 1 |
|   5 | 0x05 | `NOP` | `0x1800B60D2` | 16 |
|   6 | 0x06 | `JUMP` | `0x1800B3E6C` | 1 |
|   7 | 0x07 | `JUMP_COND` | `0x1800B3E87` | 1 |
|   8 | 0x08 | `CHUNK_LEAP` | `0x1800B3ED0` | 1 |
|   9 | 0x09 | `CHUNK_LEAP_COND` | `0x1800B3EB9` | 1 |
|  10 | 0x0A | `PULSE_CALL_SYNC` | `0x1800B3EEA` | 1 |
|  11 | 0x0B | `PULSE_CALL_ASYNC_FIRE` | `0x1800B3F03` | 1 |
|  12 | 0x0C | `CREATE_CHILD_CURSOR_OUTFLOW` | `0x1800B3F1C` | 1 |
|  13 | 0x0D | `CELL_INVOKE` | `0x1800B45C1` | 1 |
|  14 | 0x0E | `LIBRARY_INVOKE` | `0x1800B45FB` | 1 |
|  15 | 0x0F | `SET_VAR` | `0x1800B3F9C` | 1 |
|  16 | 0x10 | `GET_VAR` | `0x1800B40CB` | 1 |
|  17 | 0x11 | `GET_VAR_DETACH` | `0x1800B40E1` | 1 |
|  18 | 0x12 | `DETACH_REGISTER` | `0x1800B42CA` | 1 |
|  19 | 0x13 | `SET_VAR_ARRAY_ELEMENT_1D` | `0x1800B4086` | 1 |
|  20 | 0x14 | `SET_VAR_OBSERVABLE` | `0x1800B3FA9` | 1 |
|  21 | 0x15 | `GET_CONST` | `0x1800B43ED` | 1 |
|  22 | 0x16 | `GET_ARRAY_ELEMENT` | `0x1800B4404` | 1 |
|  23 | 0x17 | `GET_DOMAIN_VALUE` | `0x1800B4531` | 1 |
|  24 | 0x18 | `COPY` | `0x1800B4313` | 1 |
|  25 | 0x19 | `NOT` | `0x1800B432B` | 1 |
|  26 | 0x1A | `NEGATE` | `0x1800B60D2` | 16 |
|  27 | 0x1B | `ADD` | `0x1800B60D2` | 16 |
|  28 | 0x1C | `SUB` | `0x1800B60D2` | 16 |
|  29 | 0x1D | `MUL` | `0x1800B60D2` | 16 |
|  30 | 0x1E | `DIV` | `0x1800B60D2` | 16 |
|  31 | 0x1F | `MOD` | `0x1800B60D2` | 16 |
|  32 | 0x20 | `LT` | `0x1800B60D2` | 16 |
|  33 | 0x21 | `LTE` | `0x1800B60D2` | 16 |
|  34 | 0x22 | `EQ` | `0x1800B60D2` | 16 |
|  35 | 0x23 | `NE` | `0x1800B60D2` | 16 |
|  36 | 0x24 | `AND` | `0x1800B4357` | 1 |
|  37 | 0x25 | `OR` | `0x1800B43A2` | 1 |
|  38 | 0x26 | `SCALE` | `0x1800B60D2` | 16 |
|  39 | 0x27 | `SCALE_INV` | `0x1800B60D2` | 16 |
|  40 | 0x28 | `ELEMENT_ACCESS` | `0x1800B60D2` | 16 |
|  41 | 0x29 | `CONVERT_VALUE` | `0x1800B42E0` | 1 |
|  42 | 0x2A | `REINTERPRET_INSTANCE` | `0x1800B42F8` | 1 |
|  43 | 0x2B | `GET_BLACKBOARD_REFERENCE` | `0x1800B45A7` | 1 |
|  44 | 0x2C | `SET_BLACKBOARD_REFERENCE` | `0x1800B45B4` | 1 |
|  45 | 0x2D | `GET_TEMPVAR` | `0x1800B411F` | 1 |
|  46 | 0x2E | `SET_TEMPVAR` | `0x1800B415C` | 1 |
|  47 | 0x2F | `SET_TEMPVAR_OBSERVABLE` | `0x1800B4193` | 1 |
|  48 | 0x30 | `LAST_SERIALIZED_CODE` | `0x1800B60D2` | 16 |
|  49 | 0x31 | `NEGATE_INT` | `0x1800B461E` | 1 |
|  50 | 0x32 | `NEGATE_FLOAT` | `0x1800B4648` | 1 |
|  51 | 0x33 | `NEGATE_VEC2` | `0x1800B467B` | 1 |
|  52 | 0x34 | `NEGATE_VEC3` | `0x1800B46BF` | 1 |
|  53 | 0x35 | `NEGATE_VEC4` | `0x1800B470E` | 1 |
|  54 | 0x36 | `ADD_INT` | `0x1800B4778` | 1 |
|  55 | 0x37 | `ADD_FLOAT` | `0x1800B49BC` | 3 |
|  56 | 0x38 | `ADD_STRING` | `0x1800B47B1` | 1 |
|  57 | 0x39 | `ADD_VEC2` | `0x1800B4838` | 1 |
|  58 | 0x3A | `ADD_VEC3` | `0x1800B4888` | 1 |
|  59 | 0x3B | `ADD_VEC3WS_VEC3` | `0x1800B48E5` | 2 |
|  60 | 0x3C | `ADD_VEC3_VEC3WS` | `0x1800B48E5` | 2 |
|  61 | 0x3D | `ADD_VEC4` | `0x1800B4942` | 1 |
|  62 | 0x3E | `ADD_GAMETIME_FLOAT` | `0x1800B49BC` | 3 |
|  63 | 0x3F | `ADD_FLOAT_GAMETIME` | `0x1800B49BC` | 3 |
|  64 | 0x40 | `SUB_INT` | `0x1800B49FD` | 1 |
|  65 | 0x41 | `SUB_FLOAT` | `0x1800B4BC4` | 3 |
|  66 | 0x42 | `SUB_VEC2` | `0x1800B4A36` | 1 |
|  67 | 0x43 | `SUB_VEC3` | `0x1800B4A86` | 1 |
|  68 | 0x44 | `SUB_VEC3WS_VEC3` | `0x1800B4AED` | 2 |
|  69 | 0x45 | `SUB_VEC3WS_VEC3WS` | `0x1800B4AED` | 2 |
|  70 | 0x46 | `SUB_VEC4` | `0x1800B4B4A` | 1 |
|  71 | 0x47 | `SUB_GAMETIME_FLOAT` | `0x1800B4BC4` | 3 |
|  72 | 0x48 | `SUB_GAMETIME` | `0x1800B4BC4` | 3 |
|  73 | 0x49 | `MUL_INT` | `0x1800B4C05` | 1 |
|  74 | 0x4A | `MUL_FLOAT` | `0x1800B4C3F` | 1 |
|  75 | 0x4B | `DIV_FLOAT` | `0x1800B4C80` | 1 |
|  76 | 0x4C | `MOD_INT` | `0x1800B4D5C` | 1 |
|  77 | 0x4D | `MOD_FLOAT` | `0x1800B4E1D` | 1 |
|  78 | 0x4E | `LT_INT` | `0x1800B4EE7` | 1 |
|  79 | 0x4F | `LT_FLOAT` | `0x1800B4F25` | 1 |
|  80 | 0x50 | `LT_GAMETIME` | `0x1800B4F66` | 1 |
|  81 | 0x51 | `LTE_INT` | `0x1800B4FEB` | 1 |
|  82 | 0x52 | `LTE_FLOAT` | `0x1800B5029` | 1 |
|  83 | 0x53 | `LTE_GAMETIME` | `0x1800B506A` | 1 |
|  84 | 0x54 | `EQ_BOOL` | `0x1800B50EB` | 1 |
|  85 | 0x55 | `EQ_INT` | `0x1800B5620` | 2 |
|  86 | 0x56 | `EQ_FLOAT` | `0x1800B512A` | 1 |
|  87 | 0x57 | `EQ_VEC2` | `0x1800B519F` | 1 |
|  88 | 0x58 | `EQ_VEC3` | `0x1800B5212` | 1 |
|  89 | 0x59 | `EQ_VEC3WS` | `0x1800B5297` | 1 |
|  90 | 0x5A | `EQ_VEC4` | `0x1800B52D9` | 1 |
|  91 | 0x5B | `EQ_STRING` | `0x1800B5370` | 1 |
|  92 | 0x5C | `EQ_ENTITY_NAME` | `0x1800B53D3` | 2 |
|  93 | 0x5D | `EQ_SCHEMA_ENUM` | `0x1800B53D3` | 2 |
|  94 | 0x5E | `EQ_EHANDLE` | `0x1800B5413` | 1 |
|  95 | 0x5F | `EQ_PANEL_HANDLE` | `0x1800B5490` | 1 |
|  96 | 0x60 | `EQ_OPAQUE_HANDLE` | `0x1800B550D` | 1 |
|  97 | 0x61 | `EQ_TEST_HANDLE` | `0x1800B5587` | 1 |
|  98 | 0x62 | `EQ_COLOR_RGB` | `0x1800B5620` | 2 |
|  99 | 0x63 | `EQ_ARRAY` | `0x1800B56A6` | 1 |
| 100 | 0x64 | `EQ_GAMETIME` | `0x1800B565E` | 1 |
| 101 | 0x65 | `NE_BOOL` | `0x1800B570E` | 1 |
| 102 | 0x66 | `NE_INT` | `0x1800B5C51` | 2 |
| 103 | 0x67 | `NE_FLOAT` | `0x1800B574D` | 1 |
| 104 | 0x68 | `NE_VEC2` | `0x1800B57C2` | 1 |
| 105 | 0x69 | `NE_VEC3` | `0x1800B5839` | 1 |
| 106 | 0x6A | `NE_VEC3WS` | `0x1800B58C2` | 1 |
| 107 | 0x6B | `NE_VEC4` | `0x1800B5906` | 1 |
| 108 | 0x6C | `NE_STRING` | `0x1800B59A1` | 1 |
| 109 | 0x6D | `NE_ENTITY_NAME` | `0x1800B5A04` | 2 |
| 110 | 0x6E | `NE_SCHEMA_ENUM` | `0x1800B5A04` | 2 |
| 111 | 0x6F | `NE_EHANDLE` | `0x1800B5A44` | 1 |
| 112 | 0x70 | `NE_PANEL_HANDLE` | `0x1800B5AC1` | 1 |
| 113 | 0x71 | `NE_OPAQUE_HANDLE` | `0x1800B5B3E` | 1 |
| 114 | 0x72 | `NE_TEST_HANDLE` | `0x1800B5BB8` | 1 |
| 115 | 0x73 | `NE_COLOR_RGB` | `0x1800B5C51` | 2 |
| 116 | 0x74 | `NE_ARRAY` | `0x1800B5CD5` | 1 |
| 117 | 0x75 | `NE_GAMETIME` | `0x1800B5C8F` | 1 |
| 118 | 0x76 | `SCALE_VEC3` | `0x1800B5DFA` | 1 |
| 119 | 0x77 | `SCALE_VEC2` | `0x1800B5D56` | 1 |
| 120 | 0x78 | `SCALE_VEC4` | `0x1800B5EB4` | 1 |
| 121 | 0x79 | `SCALE_INV_VEC3` | `0x1800B5E53` | 1 |
| 122 | 0x7A | `SCALE_INV_VEC2` | `0x1800B5DA4` | 1 |
| 123 | 0x7B | `SCALE_INV_VEC4` | `0x1800B5F28` | 1 |
| 124 | 0x7C | `ELEMENT_ACCESS_VEC2` | `0x1800B5FA3` | 1 |
| 125 | 0x7D | `ELEMENT_ACCESS_VEC3` | `0x1800B5FF0` | 2 |
| 126 | 0x7E | `ELEMENT_ACCESS_VEC3WS` | `0x1800B5FF0` | 2 |
| 127 | 0x7F | `ELEMENT_ACCESS_VEC4` | `0x1800B603D` | 1 |
| 128 | 0x80 | `ELEMENT_ACCESS_COLOR_RGB` | `0x1800B6087` | 1 |
| 129 | 0x81 | `GET_CONST_INLINE_STORAGE` | `0x1800B5D3F` | 1 |

---

## 6. `PulseValueType_t` Enum (35 Entries)

String anchor in `.rdata`: `PulseValueType_t @ 0x18013F358`, `PVAL_VDATA_CHOICE @ 0x180141DE8`.

| Value | Name |
| ---: | :--- |
| `-1` | `PVAL_VOID` |
| ` 0` | `PVAL_BOOL` |
| ` 1` | `PVAL_INT` |
| ` 2` | `PVAL_FLOAT` |
| ` 3` | `PVAL_STRING` |
| ` 4` | `PVAL_VEC2` |
| ` 5` | `PVAL_VEC3` |
| ` 6` | `PVAL_QANGLE` |
| ` 7` | `PVAL_VEC3_WORLDSPACE` |
| ` 8` | `PVAL_VEC4` |
| ` 9` | `PVAL_TRANSFORM` |
| `10` | `PVAL_TRANSFORM_WORLDSPACE` |
| `11` | `PVAL_COLOR_RGB` |
| `12` | `PVAL_GAMETIME` |
| `13` | `PVAL_EHANDLE` |
| `14` | `PVAL_RESOURCE` |
| `15` | `PVAL_RESOURCE_NAME` |
| `16` | `PVAL_SNDEVT_GUID` |
| `17` | `PVAL_SNDEVT_NAME` |
| `18` | `PVAL_ENTITY_NAME` |
| `19` | `PVAL_OPAQUE_HANDLE` |
| `20` | `PVAL_TYPESAFE_INT` |
| `21` | `PVAL_MODEL_MATERIAL_GROUP` |
| `22` | `PVAL_CURSOR_FLOW` |
| `23` | `PVAL_VARIANT` |
| `24` | `PVAL_UNKNOWN` |
| `25` | `PVAL_SCHEMA_ENUM` |
| `26` | `PVAL_PANORAMA_PANEL_HANDLE` |
| `27` | `PVAL_TEST_HANDLE` |
| `28` | `PVAL_ARRAY` |
| `29` | `PVAL_TYPESAFE_INT64` |
| `30` | `PVAL_PARTICLE_EHANDLE` |
| `31` | `PVAL_ANIM_SEQUENCE` |
| `32` | `PVAL_VDATA_CHOICE` |
| `33` | `PVAL_COUNT` |

---

## 7. `CPulseCell_*` Node Class Hierarchy (`pulse_system.json`)

Base class `CPulseCell_Base` is 72 bytes (`m_nEditorNodeID` at `+0x08`). All 73 reflected cell classes in `pulse_system.dll`:

| Class | Base | Size (bytes) | Fields |
| :--- | :--- | ---: | ---: |
| `CPulseCell_Base` | `—` | 72 | 1 |
| `CPulseCell_BaseFlow` | `CPulseCell_Base` | 72 | 0 |
| `CPulseCell_BaseLerp` | `CPulseCell_BaseYieldingInflow` | 288 | 1 |
| `CPulseCell_BaseLerp::CursorState_t` | `—` | 8 | 2 |
| `CPulseCell_BaseRequirement` | `CPulseCell_Base` | 72 | 0 |
| `CPulseCell_BaseState` | `CPulseCell_BaseYieldingInflow` | 216 | 0 |
| `CPulseCell_BaseValue` | `CPulseCell_Base` | 72 | 0 |
| `CPulseCell_BaseYieldingInflow` | `CPulseCell_BaseFlow` | 216 | 2 |
| `CPulseCell_BooleanSwitchState` | `CPulseCell_BaseState` | 504 | 3 |
| `CPulseCell_CursorQueue` | `CPulseCell_WaitForCursorsWithTagBase` | 304 | 1 |
| `CPulseCell_ExampleCriteria` | `CPulseCell_BaseRequirement` | 72 | 0 |
| `CPulseCell_ExampleCriteria::Criteria_t` | `—` | 12 | 3 |
| `CPulseCell_ExampleSelector` | `CPulseCell_BaseFlow` | 96 | 1 |
| `CPulseCell_FireCursors` | `CPulseCell_BaseYieldingInflow` | 320 | 3 |
| `CPulseCell_Inflow_BaseEntrypoint` | `CPulseCell_BaseFlow` | 128 | 2 |
| `CPulseCell_Inflow_EntOutputHandler` | `CPulseCell_Inflow_BaseEntrypoint` | 184 | 3 |
| `CPulseCell_Inflow_EventHandler` | `CPulseCell_Inflow_BaseEntrypoint` | 144 | 1 |
| `CPulseCell_Inflow_GraphHook` | `CPulseCell_Inflow_BaseEntrypoint` | 144 | 1 |
| `CPulseCell_Inflow_Method` | `CPulseCell_Inflow_BaseEntrypoint` | 192 | 5 |
| `CPulseCell_Inflow_ObservableVariableListener` | `CPulseCell_Inflow_BaseEntrypoint` | 136 | 2 |
| `CPulseCell_Inflow_Wait` | `CPulseCell_BaseYieldingInflow` | 288 | 1 |
| `CPulseCell_Inflow_Yield` | `CPulseCell_BaseYieldingInflow` | 288 | 1 |
| `CPulseCell_InlineNodeSkipSelector` | `CPulseCell_BaseFlow` | 176 | 4 |
| `CPulseCell_IntervalTimer` | `CPulseCell_BaseYieldingInflow` | 360 | 2 |
| `CPulseCell_IntervalTimer::CursorState_t` | `—` | 20 | 5 |
| `CPulseCell_IsRequirementValid` | `CPulseCell_BaseRequirement` | 72 | 0 |
| `CPulseCell_IsRequirementValid::Criteria_t` | `—` | 1 | 1 |
| `CPulseCell_LimitCount` | `CPulseCell_BaseRequirement` | 80 | 1 |
| `CPulseCell_LimitCount::Criteria_t` | `—` | 1 | 1 |
| `CPulseCell_LimitCount::InstanceState_t` | `—` | 4 | 1 |
| `CPulseCell_Outflow_CycleOrdered` | `CPulseCell_BaseFlow` | 96 | 1 |
| `CPulseCell_Outflow_CycleOrdered::InstanceState_t` | `—` | 4 | 1 |
| `CPulseCell_Outflow_CycleRandom` | `CPulseCell_BaseFlow` | 96 | 1 |
| `CPulseCell_Outflow_CycleShuffled` | `CPulseCell_BaseFlow` | 96 | 1 |
| `CPulseCell_Outflow_CycleShuffled::InstanceState_t` | `—` | 40 | 2 |
| `CPulseCell_Outflow_TestExplicitYesNo` | `CPulseCell_BaseFlow` | 216 | 2 |
| `CPulseCell_Outflow_TestRandomYesNo` | `CPulseCell_BaseFlow` | 216 | 2 |
| `CPulseCell_PickBestOutflowSelector` | `CPulseCell_BaseFlow` | 104 | 2 |
| `CPulseCell_RaceCursors` | `CPulseCell_BaseYieldingInflow` | 312 | 2 |
| `CPulseCell_ReturnValues` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Step_CallExternalMethod` | `CPulseCell_BaseYieldingInflow` | 336 | 5 |
| `CPulseCell_Step_DebugLog` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Step_PublicOutput` | `CPulseCell_BaseFlow` | 80 | 1 |
| `CPulseCell_Step_TestDomainCreateFakeEntity` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Step_TestDomainDestroyFakeEntity` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Step_TestDomainEntFire` | `CPulseCell_BaseFlow` | 80 | 1 |
| `CPulseCell_Step_TestDomainTracepoint` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_TestEnums` | `CPulseCell_BaseValue` | 80 | 2 |
| `CPulseCell_TestWaitWithAutoTracepoints` | `CPulseCell_BaseYieldingInflow` | 296 | 2 |
| `CPulseCell_TestWaitWithCursorState` | `CPulseCell_BaseYieldingInflow` | 360 | 2 |
| `CPulseCell_TestWaitWithCursorState::CursorState_t` | `—` | 36 | 5 |
| `CPulseCell_TestWaitWithCursorState::InstanceState_t` | `—` | 4 | 1 |
| `CPulseCell_TestYieldForever` | `CPulseCell_BaseYieldingInflow` | 216 | 0 |
| `CPulseCell_TestYieldWithObservables` | `CPulseCell_BaseYieldingInflow` | 592 | 5 |
| `CPulseCell_Test_MultiInflow_NoDefault` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Test_MultiInflow_WithDefault` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Test_MultiOutflow_WithParams` | `CPulseCell_BaseFlow` | 216 | 2 |
| `CPulseCell_Test_MultiOutflow_WithParams_Yielding` | `CPulseCell_BaseYieldingInflow` | 576 | 5 |
| `CPulseCell_Test_MultiOutflow_WithParams_Yielding::CursorState_t` | `—` | 4 | 1 |
| `CPulseCell_Test_NoInflow` | `CPulseCell_BaseFlow` | 72 | 0 |
| `CPulseCell_Timeline` | `CPulseCell_BaseYieldingInflow` | 320 | 3 |
| `CPulseCell_Timeline::TimelineEvent_t` | `—` | 80 | 2 |
| `CPulseCell_Unknown` | `CPulseCell_Base` | 88 | 1 |
| `CPulseCell_Val_TestDomainFindEntityByName` | `CPulseCell_BaseValue` | 72 | 0 |
| `CPulseCell_Val_TestDomainGetEntityName` | `CPulseCell_BaseValue` | 72 | 0 |
| `CPulseCell_Value_Curve` | `CPulseCell_BaseValue` | 136 | 1 |
| `CPulseCell_Value_Gradient` | `CPulseCell_BaseValue` | 96 | 1 |
| `CPulseCell_Value_RandomFloat` | `CPulseCell_BaseValue` | 72 | 0 |
| `CPulseCell_Value_RandomInt` | `CPulseCell_BaseValue` | 72 | 0 |
| `CPulseCell_Value_TestValue50` | `CPulseCell_BaseValue` | 72 | 0 |
| `CPulseCell_WaitForCursorsWithTag` | `CPulseCell_WaitForCursorsWithTagBase` | 304 | 2 |
| `CPulseCell_WaitForCursorsWithTagBase` | `CPulseCell_BaseYieldingInflow` | 296 | 2 |
| `CPulseCell_WaitForObservable` | `CPulseCell_BaseYieldingInflow` | 432 | 2 |
