//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Player Equipment & Weapon Services (CCSPlayer_WeaponServices)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace cs2::client {

inline constexpr uint32_t kInvalidEntityHandle = 0xFFFFFFFFu;
inline constexpr uint32_t kPendingEntityHandle = 0xFFFFFFFEu;
inline constexpr uint32_t kEntityIndexMask     = 0x7FFFu;
inline constexpr uint32_t kEntitySerialShift   = 15u;
inline constexpr int32_t  kObserverModeInEye   = 2;
inline constexpr int32_t  kSelectSubTypeInspect = 4;
inline constexpr std::size_t kClientWeaponServicesSize = 0x1608;

// Decoded client.dll field offsets for CPlayer_WeaponServices / CCSPlayer_WeaponServices
namespace weapon_services_offsets {
inline constexpr std::size_t kOuterPawn              = 0x0038;
inline constexpr std::size_t kMyWeaponsSize          = 0x0048;
inline constexpr std::size_t kMyWeaponsData          = 0x0050;
inline constexpr std::size_t kActiveWeapon           = 0x0060;
inline constexpr std::size_t kLastWeapon             = 0x0064;
inline constexpr std::size_t kAmmoArray              = 0x0068;
inline constexpr std::size_t kPreventWeaponPickup    = 0x00A8;
inline constexpr std::size_t kNextAttackClient       = 0x00D0;
inline constexpr std::size_t kPawnObserverServices   = 0x1308;
inline constexpr std::size_t kPawnWeaponServices     = 0x12F0;
inline constexpr std::size_t kNetworkAnimTiming      = 0x15E0;
} // namespace weapon_services_offsets

struct EntityHandle_t {
    uint32_t value = kInvalidEntityHandle;

    [[nodiscard]] constexpr bool IsValid() const noexcept {
        return value != kInvalidEntityHandle && value != kPendingEntityHandle;
    }

    [[nodiscard]] constexpr uint32_t Index() const noexcept {
        return value & kEntityIndexMask;
    }

    [[nodiscard]] constexpr uint32_t Serial() const noexcept {
        return value >> kEntitySerialShift;
    }

    [[nodiscard]] static constexpr EntityHandle_t FromRaw(uint32_t rawHandle, uint32_t entityFlags) noexcept {
        if (rawHandle == kInvalidEntityHandle) {
            return {kInvalidEntityHandle};
        }
        const uint32_t index = rawHandle & kEntityIndexMask;
        const uint32_t serial = (rawHandle >> kEntitySerialShift) - (entityFlags & 1u);
        return {(serial << kEntitySerialShift) | index};
    }
};

struct WeaponCycleState_t {
    EntityHandle_t handle{};
    int32_t        entityIndex = -1;
    int32_t        weight = 0;       // VData +0x700
    int32_t        subPriority = 0;  // VData +0x704
    int32_t        ammoCount = 0;
    bool           canSelect = true;
    bool           canHolster = true;
    bool           canDeploy = true;
    bool           isInspectable = false;
    bool           deployed = false;
};

struct WeaponHudSelectionEvent_t {
    int32_t userId = 0;
    int32_t mode = 0;
    int32_t entIndex = -1;
};

struct WeaponSelectCallbacks_t {
    void (*onHolster)(WeaponCycleState_t& weapon, int32_t subType, void* userCtx) = nullptr;
    void (*onDeploy)(WeaponCycleState_t& weapon, void* userCtx) = nullptr;
    void (*onHudSelection)(const WeaponHudSelectionEvent_t& ev, void* userCtx) = nullptr;
    void* userCtx = nullptr;
};

class CCSPlayer_WeaponServices {
public:
    [[nodiscard]] WeaponCycleState_t* GetActiveWeapon(
        const CCSPlayer_WeaponServices* observedTarget = nullptr,
        int32_t observerMode = 0) noexcept;

    [[nodiscard]] const WeaponCycleState_t* GetActiveWeapon(
        const CCSPlayer_WeaponServices* observedTarget = nullptr,
        int32_t observerMode = 0) const noexcept;

    void SetActiveWeapon(const WeaponCycleState_t* weapon, uint32_t entityFlags = 0) noexcept;

    bool SelectItem(
        WeaponCycleState_t* target,
        int32_t subType,
        int32_t playerUserId,
        bool canUseWeapons,
        const WeaponSelectCallbacks_t* callbacks = nullptr) noexcept;

    bool SwitchToNextBestWeapon(
        WeaponCycleState_t* currentWeapon,
        int32_t subType,
        int32_t playerUserId,
        int32_t pawnLifeState,
        const WeaponSelectCallbacks_t* callbacks = nullptr) noexcept;

    void SyncNextAttackTime(float simTime) noexcept;

    [[nodiscard]] bool CanAttack(float curTime) const noexcept {
        return curTime >= m_flNextAttack;
    }

    std::vector<WeaponCycleState_t> m_hMyWeapons{};
    EntityHandle_t                  m_hActiveWeapon{};
    EntityHandle_t                  m_hLastWeapon{};
    float                           m_flNextAttack = 0.0f;
    bool                            m_bPreventWeaponPickup = false;
};

/**
 * @brief Official CS2 weapon magazine capacities (m_iMaxClip1) and reserve pools
 * from scripts/weapons.vdata_c (AK-47, M4A1-S, AWP, Desert Eagle).
 */
[[nodiscard]] constexpr int GetWeaponClipSize(int slot) noexcept {
    switch (slot) {
        case 0: return 30; // weapon_ak47
        case 1: return 20; // weapon_m4a1_silencer
        case 2: return 5;  // weapon_awp
        case 3: return 7;  // weapon_deagle
        default: return 30;
    }
}

[[nodiscard]] constexpr int GetWeaponReserveMax(int slot) noexcept {
    switch (slot) {
        case 0: return 90; // weapon_ak47
        case 1: return 80; // weapon_m4a1_silencer
        case 2: return 30; // weapon_awp
        case 3: return 35; // weapon_deagle
        default: return 90;
    }
}

} // namespace cs2::client
