# 23. Client Damage Prediction & `CTakeDamageSummaryScopeGuard` (`client.dll`)

> **Binary Target:** `client.dll` (Build `26879581`)  
> **Primary Entry Points:** `C_CSPlayerPawn::IsDamagePredictionAllowed` (`0x180882fa0`), `FX_EvaluateDamagePredictionFlags` (`0x180d00020`)  
> **C++20 Simulator:** [cs2_damage_prediction_sim.cpp](simulators/cs2_damage_prediction_sim.cpp)

---

## 1. Prediction Gating & Shot Flag Packing (`0x180d00020`)

`FX_EvaluateDamagePredictionFlags` invokes `C_CSPlayerPawn::IsDamagePredictionAllowed` (`0x180882fa0`, checking pawn predictability flag `+0x569` and server `sv_damage_prediction_allowed`), then packs the three client FX ConVars into the predicted shot record (`r13`):

| Offset | Type | Field | Bit / ConVar |
| :--- | :--- | :--- | :--- |
| `+0x20` | `uint32_t` | `m_nPredictionFlags` | `0x04` (body) \| `0x08` (head) \| `0x10` (ragdoll) |
| `+0x49` | `bool` | `m_bPredictBodyShotFx` | `cl_predict_body_shot_fx` (`+0x58`) |
| `+0x4a` | `bool` | `m_bPredictHeadShotFx` | `cl_predict_head_shot_fx` (`+0x58`) |
| `+0x4b` | `bool` | `m_bPredictKillRagdolls` | `cl_predict_kill_ragdolls` (`+0x58`) |

---

## 2. `CTakeDamageSummaryScopeGuard` & `SummaryTakeDamageInfo_t`

Introduced in Build `26772654` to resolve mid-spray view-angle prediction desyncs, `CTakeDamageSummaryScopeGuard` (`32` bytes, `m_vecSummaries` at `+0x08`) batches multiple predicted hits per target handle into `SummaryTakeDamageInfo_t` (`392` bytes) and flushes totalled damage/health loss upon scope exit:

- `SummaryTakeDamageInfo_t` (`0x188` bytes):
  - `+0x00`: `int32_t nSummarisedCount`
  - `+0x08`: `CTakeDamageInfo info` (`280` bytes: `m_flDamage` at `+0x44`, `m_flTotalledDamage` at `+0x48`, `m_iHitGroupId` at `+0x78`)
  - `+0x120`: `CTakeDamageResult result` (`96` bytes: `m_nHealthLost` at `+0x18`, `m_nTotalledHealthLost` at `+0x34`, `m_flTotalledDamageDealt` at `+0x38`)
  - `+0x180`: `CHandle<C_BaseEntity> hTarget`
