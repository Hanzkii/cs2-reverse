//===========================================================================//
// Valve Source 2 Engine - Clean-Room SDK
// Subsystem: Player Equipment & Weapon Services (CCSPlayer_WeaponServices)
// Target Binary: client.dll (CS2 Build 2026-11-23_26879581 / 2026-12-03_27045800)
//===========================================================================//

#include "weapon_services.h"

namespace cs2::client {

namespace {

[[nodiscard]] bool IsBetterCandidate(
    const WeaponCycleState_t& candidate,
    const WeaponCycleState_t* best) noexcept {
    if (best == nullptr) {
        return true;
    }
    if (candidate.weight > best->weight) {
        return candidate.ammoCount > 0;
    }
    if (candidate.weight == best->weight && candidate.subPriority < best->subPriority) {
        return true;
    }
    return false;
}

} // namespace

// Reconstructed from client.dll @ 0x180a7f1c0 (CPlayer_WeaponServices::GetActiveWeapon)
WeaponCycleState_t* CCSPlayer_WeaponServices::GetActiveWeapon(
    const CCSPlayer_WeaponServices* observedTarget,
    int32_t observerMode) noexcept {
    const CCSPlayer_WeaponServices* activeServices = this;
    if (observerMode == kObserverModeInEye && observedTarget != nullptr) {
        activeServices = observedTarget;
    }
    if (!activeServices->m_hActiveWeapon.IsValid()) {
        return nullptr;
    }
    for (auto& weapon : m_hMyWeapons) {
        if (weapon.handle.value == activeServices->m_hActiveWeapon.value) {
            return &weapon;
        }
    }
    return nullptr;
}

const WeaponCycleState_t* CCSPlayer_WeaponServices::GetActiveWeapon(
    const CCSPlayer_WeaponServices* observedTarget,
    int32_t observerMode) const noexcept {
    const CCSPlayer_WeaponServices* activeServices = this;
    if (observerMode == kObserverModeInEye && observedTarget != nullptr) {
        activeServices = observedTarget;
    }
    if (!activeServices->m_hActiveWeapon.IsValid()) {
        return nullptr;
    }
    for (const auto& weapon : m_hMyWeapons) {
        if (weapon.handle.value == activeServices->m_hActiveWeapon.value) {
            return &weapon;
        }
    }
    return nullptr;
}

// Reconstructed from client.dll @ 0x180914370 (CCSPlayer_WeaponServices::SetActiveWeapon)
void CCSPlayer_WeaponServices::SetActiveWeapon(
    const WeaponCycleState_t* weapon,
    uint32_t entityFlags) noexcept {
    if (weapon == nullptr || !weapon->handle.IsValid()) {
        m_hActiveWeapon.value = kInvalidEntityHandle;
        return;
    }
    const EntityHandle_t nextHandle = EntityHandle_t::FromRaw(weapon->handle.value, entityFlags);
    if (m_hActiveWeapon.value != nextHandle.value) {
        m_hActiveWeapon = nextHandle;
    }
}

// Reconstructed from client.dll @ 0x180914ae0 (CCSPlayer_WeaponServices::SelectItem)
bool CCSPlayer_WeaponServices::SelectItem(
    WeaponCycleState_t* target,
    int32_t subType,
    int32_t playerUserId,
    bool canUseWeapons,
    const WeaponSelectCallbacks_t* callbacks) noexcept {
    if (!canUseWeapons || target == nullptr) {
        return false;
    }

    WeaponCycleState_t* current = GetActiveWeapon();
    if (current != nullptr) {
        if (!current->canHolster) {
            return false;
        }
        if (current == target) {
            if (target->isInspectable && subType == kSelectSubTypeInspect) {
                current->deployed = false;
                if (callbacks != nullptr && callbacks->onHolster != nullptr) {
                    callbacks->onHolster(*current, 0, callbacks->userCtx);
                }
                target->deployed = true;
                if (callbacks != nullptr && callbacks->onDeploy != nullptr) {
                    callbacks->onDeploy(*target, callbacks->userCtx);
                }
                return true;
            }
            if (!target->canDeploy) {
                return false;
            }
            target->deployed = true;
            if (callbacks != nullptr && callbacks->onDeploy != nullptr) {
                callbacks->onDeploy(*target, callbacks->userCtx);
            }
            return true;
        }
    }

    if (!target->canSelect) {
        return false;
    }

    if (current != nullptr) {
        m_hLastWeapon = current->handle;
        current->deployed = false;
        if (callbacks != nullptr && callbacks->onHolster != nullptr) {
            callbacks->onHolster(*current, 0, callbacks->userCtx);
        }
    }

    SetActiveWeapon(target);
    target->deployed = true;
    if (callbacks != nullptr && callbacks->onDeploy != nullptr) {
        callbacks->onDeploy(*target, callbacks->userCtx);
    }

    if (callbacks != nullptr && callbacks->onHudSelection != nullptr) {
        const WeaponHudSelectionEvent_t ev{
            playerUserId,
            0,
            target->entityIndex,
        };
        callbacks->onHudSelection(ev, callbacks->userCtx);
    }

    return true;
}

// Reconstructed from client.dll @ 0x1809148f0 (CCSPlayer_WeaponServices::SwitchToNextBestWeapon)
bool CCSPlayer_WeaponServices::SwitchToNextBestWeapon(
    WeaponCycleState_t* currentWeapon,
    int32_t subType,
    int32_t playerUserId,
    int32_t pawnLifeState,
    const WeaponSelectCallbacks_t* callbacks) noexcept {
    if (pawnLifeState == 1 || pawnLifeState == 2) {
        return false;
    }
    if (currentWeapon != nullptr && !currentWeapon->canHolster) {
        return false;
    }

    WeaponCycleState_t* best = nullptr;
    for (auto& candidate : m_hMyWeapons) {
        if (!candidate.canSelect || &candidate == currentWeapon) {
            continue;
        }
        if (IsBetterCandidate(candidate, best)) {
            best = &candidate;
        }
    }

    if (best == nullptr || best == currentWeapon) {
        return false;
    }
    return SelectItem(best, subType, playerUserId, true, callbacks);
}

// Reconstructed from client.dll @ 0x180914850 (CCSPlayer_WeaponServices::SyncNextAttackTime)
void CCSPlayer_WeaponServices::SyncNextAttackTime(float simTime) noexcept {
    if (m_flNextAttack != simTime) {
        m_flNextAttack = simTime;
    }
}

} // namespace cs2::client
