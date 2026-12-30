# AnimGraph2 (`CNm*`) Evaluator, State Machine & Pose Task Pipeline (Build `27459479`)

> **Binary Provenance**: `versions/archive/2026-12-16_27459479/animationsystem.dll` (PE32+, `ImageBase = 0x180000000`, `.text VA 0x1000..0x63E720`, `.rdata VA 0x63F000..0x7D46A2`, `.pdata VA 0xB73000..0xBCFA84`).
> **Sources**: Cross-verified against [vtables/animationsystem.json](api/v1/vtables/animationsystem.json) and [schemas/animationsystem.json](api/v1/schemas/animationsystem.json) (Build `27459479`), plus direct x64 disassembly of the binary.

---

## 1. Core `CNm*` RTTI VTable Map & Inheritance Hierarchy

### 1.1 Graph Nodes (`CNmGraphNode` → `CNmPoseNode` family)

| Class | VTable RVA | VTable VA | Slots | Inheritance |
| :--- | :---: | :---: | :---: | :--- |
| `CNmGraphNode` | `0x00696278` | `0x180696278` | 8 | Base |
| `CNmClipNode` | `0x006A1DC0` | `0x1806A1DC0` | 16 | `CNmClipReferenceNode` → `CNmPoseNode` → `CNmGraphNode` |
| `CNmStateNode` | `0x006A3128` | `0x1806A3128` | 12 | `CNmPoseNode` → `CNmGraphNode` |
| `CNmTransitionNode` | `0x006A35F0` | `0x1806A35F0` | 12 | `CNmPoseNode` → `CNmGraphNode` |
| `CNmParameterizedBlendNode` | `0x006A3930` | `0x1806A3930` | 12 | `CNmPoseNode` → `CNmGraphNode` |
| `CNmAnimationPoseNode` | `0x006A4A18` | `0x1806A4A18` | 12 | `CNmPoseNode` → `CNmGraphNode` |
| `CNmStateMachineNode` | `0x006A50B0` | `0x1806A50B0` | 12 | `CNmPoseNode` → `CNmGraphNode` |
| `CNmTwoBoneIKNode` | `0x006A54A0` | `0x1806A54A0` | 12 | `CNmPassthroughNode` → `CNmPoseNode` → `CNmGraphNode` |

*(Note: `CNmPoseNode` is abstract / unreferenced as a standalone RTTI VTable in `animationsystem.json`, but all concrete pose nodes share the 12-slot layout below.)*

### 1.2 Pose Tasks (`CNmPoseTask` family — all 16 concrete/base RTTI VTables)

Every `CNmPoseTask` subclass has **exactly 12 VTable slots** (`[0..11]`). Slot `[4]` returns the task's required input pose count (`0` = source, `1` = in-place modifier, `2` = binary blend), slot `[7]` returns the ASCII task name, and slot `[9]` returns the ABGR debug color.

| Class | VTable RVA | VTable VA | Inputs (`[4]`) | Name (`[7]`) | Color (`[9]`) | Inheritance |
| :--- | :---: | :---: | :---: | :--- | :---: | :--- |
| `CNmPoseTask` | `0x00696488` | `0x180696488` | `0` | `""` | `0xFFFFFFFF` | Base (`0x70` bytes) |
| `CNmReferencePoseTask` | `0x006964F0` | `0x1806964F0` | `0` | `"Reference Pose Task"` | `0xFF00FFFF` | `CNmPoseTask` |
| `CNmZeroPoseTask` | `0x00696C60` | `0x180696C60` | `0` | `"Zero Pose Task"` | `0xFFD3D3D3` | `CNmPoseTask` |
| `CNmSampleTask` | `0x0069E3E0` | `0x18069E3E0` | `0` | `"Sample"` | `0xFF00FFFF` | `CNmPoseTask` (`0x80` bytes) |
| `CNmCachedPoseReadTask` | `0x0069E108` | `0x18069E108` | `0` | `"Read Cached Pose"` | `0xFFB469FF` | `CNmPoseTask` |
| `CNmCachedPoseWriteTask` | `0x0069E088` | `0x18069E088` | `1` | `"Write Cached Pose"` | `0xFFB469FF` | `CNmPoseTask` |
| `CNmFollowBoneTask` | `0x00697720` | `0x180697720` | `1` | `"Follow Bone"` | `0xFF00FFFF` | `CNmPoseTask` |
| `CNmFootIKTask` | `0x0069E360` | `0x18069E360` | `1` | `"Foot IK"` | `0xFF0045FF` | `CNmPoseTask` |
| `CNmChainLookatTask` | `0x0069E1A0` | `0x18069E1A0` | `1` | `"Chain Lookat"` | `0xFF0080FF` | `CNmPoseTask` |
| `CNmScaleTask` | `0x0069E460` | `0x18069E460` | `1` | `"Masked Scale"` | `0xFFED9564` | `CNmPoseTask` |
| `CNmTwoBoneIKTask` | `0x0069E540` | `0x18069E540` | `1` | `"Two Bone IK"` | `0xFF0045FF` | `CNmPoseTask` (`0xF0` bytes) |
| `CNmBlendTaskBase` | `0x0069DE18` | `0x18069DE18` | `2` | `""` | `0xFF00FF00` | `CNmPoseTask` (`0x100` bytes) |
| `CNmBlendTask` | `0x0069DE80` | `0x18069DE80` | `2` | `"Blend"` | `0xFF00FF00` | `CNmBlendTaskBase` (`0x100` bytes) |
| `CNmOverlayBlendTask` | `0x0069DEE8` | `0x18069DEE8` | `2` | `"Overlay Blend"` | `0xFF00FF00` | `CNmBlendTaskBase` |
| `CNmAdditiveBlendTask` | `0x0069DF60` | `0x18069DF60` | `2` | `"Additive Blend"` | `0xFF00FF00` | `CNmBlendTaskBase` |
| `CNmModelSpaceBlendTask` | `0x0069DFD8` | `0x18069DFD8` | `2` | `"Model Space Blend"` | `0xFF00FF00` | `CNmBlendTaskBase` |

### 1.3 Key Schema Class Sizes & Layouts (`animationsystem.json`)

- **`CNmGraphInstance`** (`0x3B0` / 944 bytes): runtime graph state instance (no reflected fields; key offsets proven from disassembly below).
- **`CNmGraphDefinition`** (`0x1B8` / 440 bytes): `+0x00` `m_variationID`, `+0x08` `m_skeleton`, `+0x30` `m_persistentNodeIndices`, `+0x48` `m_nRootNodeIdx`, `+0x50` `m_controlParameterIDs`, `+0x68` `m_virtualParameterIDs`, `+0x80` `m_virtualParameterNodeIndices`, `+0x98` `m_referencedGraphSlots`, `+0xB0` `m_externalGraphSlots`, `+0xC8` `m_externalPoseSlots`, `+0x150` `m_nodePaths`, `+0x168` `m_resources`.
- **`CNmStateMachineNode::CDefinition`** (`0x138` / 312 bytes): `+0x10` `m_stateDefinitions` (`CUtlLeanVectorFixedGrowable<StateDefinition_t>`, stride `0x38`), `+0x130` `m_nDefaultStateIndex` (`int16`).
- **`CNmStateMachineNode::StateDefinition_t`** (`0x38` / 56 bytes): `+0x00` `m_nStateNodeIdx`, `+0x02` `m_nEntryConditionNodeIdx`, `+0x08` `m_transitionDefinitions` (stride `0x08`).
- **`CNmStateMachineNode::TransitionDefinition_t`** (`0x08` / 8 bytes): `+0x00` `m_nTargetStateIdx`, `+0x02` `m_nConditionNodeIdx`, `+0x04` `m_nTransitionNodeIdx`, `+0x06` `m_bCanBeForced`.
- **`CNmTwoBoneIKTask`** (`0xF0` / 240 bytes): `+0x70` `m_nEffectorBoneIdx`, `+0x74` `m_nEffectorTargetBoneIdx`, `+0x80` `m_targetTransform` (`CTransform`).

---

## 2. VTable Slot Layouts (Verified via Disassembly)

### 2.1 `CNmGraphNode` / `CNmPoseNode`

| Slot | Offset | `CNmGraphNode` | `CNmStateMachineNode` | Verified Role |
| :---: | :---: | :---: | :---: | :--- |
| `[0]` | `+0x00` | `0x1803A7650` | `0x180467490` | Scalar deleting destructor |
| `[1]` | `+0x08` | `0x180021AC0` (`ret 1`) | `0x180468510` | `IsValid()` |
| `[2]` | `+0x10` | `0x1805EF66C` (`_purecall`) | `0x18032AB40` (`mov al, 7; ret`) | `GetValueType()` (`7` = `Pose`) |
| `[3]` | `+0x18` | `0x1803A7680` | `0x1803AB8E0` | `MarkNodeActive()` (increments `[this+0x14]` refcount if `> 0`) |
| `[4]` | `+0x20` | `0x1803A7960` | `0x180468690` | `InitializeInternal(ctx)` (uses `ctx + 0x138`) |
| `[5]` | `+0x28` | `0x1803A7BD0` | `0x180468820` | `ShutdownInternal(ctx)` |
| `[6]` | `+0x30` | `0x1803A76C0` | `0x1803AB8E0` | `IncrementReferenceCount()` (`inc [this+0x14]`) |
| `[7]` | `+0x38` | `0x1803A7C70` | `0x180468B90` | `MarkAsInactive()` (`[this+0x10] = -1` on base) |
| `[8]` | `+0x40` | — | `0x1804680A0` | `GetSyncTrack()` (returns `[m_pActiveTransition + 0x58]` or state) |
| `[9]` | `+0x48` | — | `0x1804680F0` | `Initialize(ctx)` / `StartSync` (selects entry state on state machine) |
| `[10]` | `+0x50` | — | `0x180468D70` | **`Update(result*, ctx*, syncRange*)`** (evaluates pose tree & transitions) |
| `[11]` | `+0x58` | — | `0x1800219E0` (`ret`) | `Reset()` / optional post-update hook |

### 2.2 `CNmPoseTask`

| Slot | Offset | Base (`CNmPoseTask`) | Verified Role |
| :---: | :---: | :---: | :--- |
| `[0]` | `+0x00` | `0x1803AE3D0` | Scalar deleting destructor |
| `[1]` | `+0x08` | `0x1803AD4F0` | `Reset` / teardown (called with `edx = 1` in `CNmTaskSystem::Reset @ 0x1803AE1E0`) |
| `[2]` | `+0x10` | `0x1805EF66C` (`_purecall`) | **`Execute(CNmTaskContext& ctx)`** — pure virtual on `CNmPoseTask` & `CNmBlendTaskBase` |
| `[3]` | `+0x18` | `0x180021AB0` (`xor eax, eax`) | `return 0` (secondary flag/override) |
| `[4]` | `+0x20` | `0x180021AB0` (`0`) | **`GetNumInputTasks()`**: `0` (source), `1` (`0x18015FD50` modifier), `2` (`0x1800843C0` blend) |
| `[5]` | `+0x28` | `0x1800219E0` (`ret`) | `Serialize` / debug hook (`0x18043CB20` on `CNmBlendTaskBase`, reads weight `[this+0xC8]`) |
| `[6]` | `+0x30` | `0x1800219E0` (`ret`) | `Deserialize` / debug hook (`0x18043AF30` on `CNmBlendTaskBase`) |
| `[7]` | `+0x38` | `0x180070500` (`""`) | **`GetTaskName()`** → returns ASCII `const char*` |
| `[8]` | `+0x40` | `0x1803AE1C0` | `GetDebugInfo()` → writes `{0, 0xC0000100, 0}` into `rdx` |
| `[9]` | `+0x48` | `0x1803AE190` | **`GetDebugColor()`** → writes `uint32` ABGR color into `rdx` |
| `[10]` | `+0x50` | `0x180070550` (`0.0f`) | `GetProgressOrWeight()` → `[this+0xC8]` on `CNmBlendTaskBase`, `[this+0x78]` on `CNmSampleTask` |
| `[11]` | `+0x58` | `0x180440330` | `DrawDebug(CNmTaskDebugDrawingContext&)` (calls `[rax+0x48]` for color, scales `1.0f/2.0f/0.65f`) |

---

## 3. Execution Pipeline Disassembly

```mermaid
flowchart TD
    A["Caller @ 0x1803B00BE<br/>(pushes node index)"] --> B["CNmGraphInstance::Evaluate<br/>0x180392D30"]
    B --> C["Prepare Graph Context<br/>0x18039F8B0 (this + 0x40)"]
    B --> D["CNmGraphInstance::Update<br/>0x180392920"]
    D --> E["ProcessSampledEvents<br/>0x18039DFD0 (stride 0x40)"]
    D --> F["PrepareContext / Init Root<br/>0x180394740 (inc frame [this+0x58])"]
    F --> G["m_pRootNode->Update (slot [10] +0x50)<br/>@ 0x180392CC8"]
    G --> H{"CNmStateMachineNode::Update<br/>0x180468D70"}
    H -->|m_pActiveTransition != null| I["CNmTransitionNode::IsComplete<br/>0x1804514B0 / Update 0x180452360"]
    H -->|m_pActiveTransition == null| J["CNmStateNode::Update<br/>0x18044CEB0"]
    I --> K{"ctx+0x1C == 0?"}
    J --> K
    K -->|Yes| L["CNmStateMachineNode::EvaluateTransitions<br/>0x180467B00"]
    G --> M["Finalize Sampled Events<br/>0x18039E330 (stride 0x40)"]
    D --> N["PostUpdate1 (0x1803940E0) &<br/>PostUpdate2 (0x180393A10)"]
    N --> O["CNmTaskSystem::Reset<br/>0x1803AE1E0 (next frame teardown)"]
```

### 3.1 `CNmGraphInstance` Entrypoints & Runtime Offsets

- **`CNmGraphInstance::CNmGraphInstance`** (`0x180390786..0x18039092B`, asserts `m_hGraphDefinition->m_instanceRequiredMemory > 0` via string `@ 0x180695030`).
- **`CNmGraphInstance::Evaluate`** (`0x180392D30..0x180392DA0`):
  1. Calls `0x18039F8B0(this + 0x40, ctx)` to initialize the per-update context.
  2. Extracts `flDeltaTime` (`xmm2 = [rdi + 0x68]`), `syncTrackTimeRange` (`r9 = rdi + 0x20`), and flags (`[rdi + 0x1C]`).
  3. Calls **`CNmGraphInstance::Update` (`0x180392920`)**.
  4. Clears `[this + 0xA0] = 0` and returns `result*` (`rbp`).
- **`CNmGraphInstance::Update`** (`0x180392920..0x180392D2A`):
  - Checks `m_bInitialized` (`byte [this + 0x3E]`) and `m_pGraphContext` (`[this + 0x3A8]`).
  - Increments recursive/nested update counter (`[m_pGraphContext + 0x328]`, hard cap `0xC8` = 200).
  - Calls `0x18039DFD0` (sampled events pre-pass, element stride `0x40`).
  - Calls `0x180394740` (resets `[this + 0x390] = 0`, shuts down root node if refcount `> 0`, clears `[this + 0x370..0x38F]` sync range, increments update frame `[this + 0x58]`, initializes root node via `0x1803A76A0`).
  - Calls **`m_pRootNode->Update(result, this + 0x40, ...)`** via VTable slot **`[10]` (`+0x50`)** at `0x180392CC8`, copying the 32-byte sync time range (`[result + 0x10..0x2F]`) back to `this + 0x370..0x38F`.
  - Calls `0x18039E330` (sampled events finalize, stride `0x40`), `0x1803940E0`, and `0x180393A10`.
- **`CNmGraphInstance::EvaluateVirtualParameters`** (`0x180391819..0x180391AE3`): loops over `m_virtualParameterIDs` (`word [def + 0x50]`), grows the `0x30`-byte output vector, dispatches `pNode->GetValueType()` (`[rax + 0x10]`), and switches on value types `1..5` invoking slot `[9]` (`[rax + 0x48]`).
- **`CNmGraphInstance::RecordPreGraphEvaluateState`** (`0x180394523..0x18039464C`, string `@ 0x180695128`).

### 3.2 `CNmStateMachineNode` Transition Evaluation

Runtime fields proven from `0x1804680F0`, `0x180468D70`, and `0x180467B00`:
- `+0x2C`: `m_states` count/flags (`CUtlLeanVectorFixedGrowable<StateRuntime_t>`, **inline capacity 10**, **stride `0x98`**; `+0x30` inline/heap ptr).
- `+0x620` / `+0x628`: 128-bit **force-transition / condition bitmask** (`uint64[2]`), tested per transition bit index (`byte [transition + 0x10]`).
- `+0x630`: `CNmTransitionNode* m_pActiveTransition`.
- `+0x638`: `int16 m_nActiveStateIndex`.
- `+0x63A`: `int16 m_nPendingTransitionIndex` (`-1` / `0xFFFF` when none).

Execution flow:
1. **`Initialize` / Entry Selection** (`0x1804680F0`): calls `0x1804689D0` (`EvaluateEntryConditions`) to select `m_nActiveStateIndex` (`+0x638`), initializes the state node (`0x1803A76A0`), copies duration/prev/cur time (`+0x18`, `+0x1C`, `+0x20`), and iterates its outgoing transitions (**inline capacity 5**, **stride `0x18`**).
2. **`Update`** (`0x180468D70`):
   - Calls `0x1803A7820` (`CNmGraphNode::Update` base).
   - If `m_nPendingTransitionIndex != -1`, shuts down outgoing transition condition nodes (`0x1803A7C60`) and clears `+0x63A = -1`.
   - If `m_pActiveTransition != nullptr`, checks completion via `CNmTransitionNode::IsComplete` (`0x1804514B0`); if complete, shuts it down (`0x1803A7C60`) and sets `+0x630 = nullptr`.
   - Updates either `m_states[m_nActiveStateIndex].m_pStateNode` (`CNmStateNode::Update @ 0x18044CEB0`) or `m_pActiveTransition` (`CNmTransitionNode::Update @ 0x180452360`), copying the result (`m_nTaskIdx` at `+0x00`, sync range at `+0x10..0x2F`, `int16` fields at `+0x30..+0x32`).
   - If `dword [ctx + 0x1C] == 0` (primary/non-follower pass), calls **`EvaluateTransitions` (`0x180467B00`)**.
3. **`EvaluateTransitions`** (`0x180467B00`): iterates `m_states[m_nActiveStateIndex].m_transitions` (stride `0x18`, inline cap `5`), skips disabled transitions (`byte [t + 0x12] != 0`), and tests the 128-bit mask at `this + 0x620 / 0x628` against bit `byte [t + 0x10]`.

### 3.3 `CNmPoseTask` Execution & Pose Buffer Reuse

From disassembly of `CNmBlendTask::Execute` (`0x18043BAA0`), `CNmSampleTask::Execute` (`0x1804378F0`), `CNmTwoBoneIKTask::Execute` (`0x180458960`), and `CNmTaskSystem::Reset` (`0x1803AE1E0`):

- **`CNmTaskSystem` Task List**:
  - `+0x00`: `int32 m_numTasks`
  - `+0x08`: `CNmPoseTask** m_pTasks`
  - `+0x18`: `CNmTaskDataBuffer` (reset via `0x18043FAD0` inside `CNmTaskSystem::Reset @ 0x1803AE1E0`, which invokes slot `[1]` with `edx = 1` on every registered task).
- **`CNmPoseTask` Result Slot**:
  - `+0x11` (`int8`): **`m_resultBufferIdx`** (`0xFF` = released/invalid).
- **`CNmTaskContext` (`rdx` passed to `Execute`)**:
  - `+0x40`: `CUtlLeanVectorFixedGrowable<CNmPoseTask*, 2> m_dependencies` (`+0x44` count/flags, `+0x48` inline 2-element ptr array or heap ptr).
  - `+0x58`: `CNmPoseBufferPool* m_pPosePool` (**pose buffer stride = `0x380` bytes**).
- **Zero-Copy Buffer Ownership Rules**:
  - **Source (`0` inputs, e.g. `CNmSampleTask @ 0x1804378F0`)**: allocates a fresh pose buffer slot via `0x18043F7F0`, writes its index to `this->m_resultBufferIdx` (`+0x11`), and samples clip frames into `pool[idx * 0x380]`.
  - **In-Place Modifier (`1` input, e.g. `CNmTwoBoneIKTask @ 0x180458960`)**: steals `dep[0]->m_resultBufferIdx` into `this->m_resultBufferIdx` and immediately invalidates `dep[0]->m_resultBufferIdx = 0xFF`.
  - **Binary Blend (`2` inputs, e.g. `CNmBlendTask @ 0x18043BAA0`)**: reuses `dep[0]->m_resultBufferIdx` as `this->m_resultBufferIdx`, blends `dep[1]` into `dep[0]`'s buffer in place, and frees `dep[1]`.
- **Verified Task Factory/VTable Reference Pairs** (first = serializer/clone ctor, second = node-registered runtime ctor):
  - `CNmBlendTask`: `0x1803FDFF0`, `0x18043ABAF`
  - `CNmAdditiveBlendTask`: `0x1803FDF30`, `0x18043AA1F`
  - `CNmOverlayBlendTask`: `0x1803FE170`, `0x18043AE9F`
  - `CNmModelSpaceBlendTask`: `0x1803FE0B0`, `0x18043AD3E`
  - `CNmSampleTask`: `0x1803FF340`, `0x180437730`
  - `CNmCachedPoseReadTask`: `0x1803FE640`, `0x18043CBB0`
  - `CNmCachedPoseWriteTask`: `0x1803FE6D0`, `0x18043CD19`
  - `CNmTwoBoneIKTask`: `0x1803FF730`, `0x1804583C8`
  - `CNmReferencePoseTask`: `0x1803B2D2F`, `0x1803FEDE0`, `0x1804590B0`, `0x180463690`
  - `CNmZeroPoseTask`: `0x1803B2D2F`, `0x1803FEC90`, `0x1804591A0`, `0x180463880`
