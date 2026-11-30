# 22. Timed Objective Lifecycle & Volumetric Shockwave Attenuation (`server.dll`)

> **Binary Target:** `server.dll` (Build `26879581`)  
> **Primary Entry Points:** `CPlantedC4::ActivateSetTimerLength` (`0x1809f4100`), `CPlantedC4::C4Think` (`0x1809f4e40`), `CPlantedC4::ShockwaveUpdate` (`0x1809fbf50`), `CMapBombBlastData::SampleKDTree` (`0x180a3de10`)  
> **C++20 Simulator:** [cs2_objective_radial_sim.cpp](simulators/cs2_objective_radial_sim.cpp)

---

## 1. `CPlantedC4` Schema & Tick Lifecycle

Reversed from `weapon_c4.cpp` (`CPlantedC4::ActivateSetTimerLength` and `CPlantedC4::C4Think`):

| Offset | Type | Field | Description |
| :--- | :--- | :--- | :--- |
| `+0xa98` | `bool` | `m_bBombTicking` | Active countdown flag |
| `+0xa9c` | `float` | `m_flC4Blow` | Expiration timestamp (`curtime + m_flTimerLength`) |
| `+0xf54` | `bool` | `m_bHasExploded` | Triggers `ShockwaveUpdate` inside `C4Think` |
| `+0xf55` | `bool` | `m_bBombDefused` | Resolution completion flag |
| `+0xf58` | `float` | `m_flTimerLength` | Configured countdown duration (default `40.0f`) |
| `+0xf5c` | `bool` | `m_bBeingDefused` | Active resolution hold flag |
| `+0xf64` | `float` | `m_fLastDefuseTime` | Last `+use` hold timestamp (`0.05f`s auto-abort timeout) |
| `+0xf6c` | `float` | `m_flDefuseLength` | `5.0f`s with kit, `10.0f`s without kit |
| `+0xf70` | `float` | `m_flDefuseCountDown` | Target resolution completion timestamp |
| `+0xf74` | `CHandle` | `m_hBombDefuser` | 32-bit handle to resolving pawn |
| `+0xf84` | `float` | `m_flNextBeep` | `0.5f`s `bomb_beep` event cadence |

---

## 2. 3,000 u/s Shockwave Shell & `CVertexKDTree` Volumetric Field

Unlike Source 1's analytical Gaussian falloff ($D_0 \cdot e^{-d^2 / 2\sigma^2}$), Source 2 evaluates bomb blast attenuation in two stages:

1. **Expanding Dual-Shell Shockwave (`CPlantedC4::ShockwaveUpdate`)**:
   - Over $t \in [0, 10.0]$ seconds starting at `m_flC4Blow + 1.0f`:
     - **Inner Damage Shell**: $R_{\text{inner}}(t) = 3000.0 \cdot t$
     - **Acoustic Preview Shell**: $R_{\text{outer}}(t) = 3000.0 \cdot (t + 0.2)$, emitting `"c4.shockwave.hit"`
     - Throttles non-player physics props to a maximum of **4** per tick.
2. **Pre-Baked `CVertexKDTree` Field Lookup (`CMapBombBlastData::SampleKDTree`)**:
   - Queries `_Nearest_CVertexKDTree` for the nearest pre-baked spatial vertex to the target.
   - Extracts a 4-byte packed record: `uint16_t` raw damage (clamped `[0, 1800]`) and 8-bit quantized pitch/yaw (`(byte / 255.0f) * 360.0f`) converted to a unit 3D impulse vector via `AngleVectors`.
3. **Directional Facing & Aim Punch Attenuation**:
   - For non-lethal samples (`dmg < 100`), applies optional protection flag scaling (`0.45f`) and directional facing attenuation:
     $$M_{\text{facing}} = 0.53 - \text{clamp}\left(\frac{\vec{d}_{\text{blast}} \cdot \vec{d}_{\text{view}} + 1.0}{2.0},\; 0,\; 1\right) \times 0.06$$
   - Applies pitch aim punch $-10.0^\circ - \text{clamp}(\text{dmg} / 100.0, 0, 1) \times 10.0^\circ$ and impulse $\vec{d}_{\text{blast}} \cdot (\text{dmg} \times 50.0)$.
