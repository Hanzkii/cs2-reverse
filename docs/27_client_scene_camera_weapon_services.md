# 27. Client Scene Nodes, Camera Services & Weapon Services (`client.dll`)

> **Binary Target:** `client.dll` (Build `26879581` / `27045800`)  
> **C++20 SDK Modules:** [scene_node.h](../game/client/scene_node.h) | [camera_services.h](../game/client/camera_services.h) | [weapon_services.h](../game/client/weapon_services.h)

---

## 1. `CGameSceneNode` Transform Hierarchy (`VTable 0x181c2ebf8`)

`CGameSceneNode` manages world-space transforms (`m_nodeToWorld` at `+0x10..+0x30`), parent/child/sibling links (`+0x38/+0x40/+0x48`), and thread-safe invalidation (`SceneAtomicMutex_t` at `+0x114`, dirty flags at `+0x110`, `+0x111`, `+0x128`):

| Function | RVA / VA | Role |
| :--- | :--- | :--- |
| `CGameSceneNode::CalcWorldTransform` | `0x1809d0310` | Evaluates local-to-world `CTransform` |
| `CGameSceneNode::CalcWorldTransformParented` | `0x1809f93d0` | Concatenates parent `m_nodeToWorld` (`+0x38`) and updates `m_vecAbsOrigin` (`+0xc8`) |
| `CGameSceneNode::Invalidate` | `0x1809f0990` | VTable[15] dirty-flag propagation across child hierarchy |
| `CGameSceneNode::AttachToParent` | `0x180a16c80` | Links parent/child with `HierarchyAttachType_t` (`+0x108`) |
| `CGameSceneNode::DetachFromParent` | `0x1809d8650` | Unlinks sibling chain and frees attachment caches (`+0x50/+0x58`) |

---

## 2. `CCSPlayer_CameraServices` FOV, Fog & Post-Processing (`VTable 0x181c0def8`)

| Function | RVA / VA | Role |
| :--- | :--- | :--- |
| `CCSPlayer_CameraServices::GetFOV` | `0x180a67e20` | VTable[36] delegates to spectator target (`OBS_MODE_IN_EYE == 2`) or pawn/default FOV ConVar |
| `CCSPlayer_CameraServices::OnPostDataUpdate` | `0x180a713d0` | VTable[21] syncs soundscape (`+0x140`), color correction (`+0xa8`), and tonemap (`+0x200`) |
| `CCSPlayer_CameraServices::UpdateFogController` | `0x180a76d30` | Syncs `m_PlayerFog` (`+0x148`) against `m_hFogCtrl` (`+0x68`) and overrides |
| `CCSPlayer_CameraServices::LerpFogParams` | `0x180a76a10` | Interpolates `m_OldFog` (`+0x70`) → `m_NewFog` (`+0x88`) over `blendDuration` (`+0x19c`) |
| `CCSPlayer_CameraServices::GetActivePostProcessingVolume` | `0x180a68180` | VTable[32] reverse-iterates `m_PostProcessingVolumes` (`+0x128/+0x130`) |

---

## 3. `CCSPlayer_WeaponServices` Selection & Timing (`VTable 0x181c15658`)

| Function | RVA / VA | Role |
| :--- | :--- | :--- |
| `CPlayer_WeaponServices::GetActiveWeapon` | `0x180a7f1c0` | Resolves `m_hActiveWeapon` (`+0x60`) via `g_pEntitySystem` with `OBS_MODE_IN_EYE` forwarding |
| `CCSPlayer_WeaponServices::SelectItem` | `0x180914ae0` | VTable[36] holster/deploy/inspect state machine + `weaponhud_selection` event |
| `CCSPlayer_WeaponServices::SwitchToNextBestWeapon` | `0x1809148f0` | Scores `m_hMyWeapons` (`+0x48/+0x50`) by VData weight (`+0x700/+0x704`) & ammo |
| `CCSPlayer_WeaponServices::SetActiveWeapon` | `0x180914370` | Encodes `m_hActiveWeapon` (`+0x60`) `CHandle` bitfield |
| `CCSPlayer_WeaponServices::SyncNextAttackTime` | `0x180914850` | VTable[9] syncs `m_flNextAttack` (`+0xd0`) with pawn simulation time |
