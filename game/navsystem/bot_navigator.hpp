#pragma once

// ============================================================================
// Source 2 Tactical Agent Pathfinding & State Controller (server.dll)
// Clean-Room C++20 Reconstruction (MSVC x64, /std:c++20 /W4)
// Provenance (Build 27215354):
//   CCSBot::Update:               server.dll @ 0x1802e6000
//   CCSBot::Upkeep:               server.dll @ 0x1802ea8e0
//   CCSBot::ComputePath:          server.dll @ 0x1802bed70
//   CCSBot::UpdatePathMovement:   server.dll @ 0x1802e90a0
//   Path::Compute:                server.dll @ 0x1810b2e40
//   Path::ComputeInternal:        server.dll @ 0x1810b2f90
// ============================================================================

#include "navmesh.h"
#include <cstdint>
#include <vector>

namespace cs2::navsystem {

// Verified constants from CCSBot::ComputePath & CCSBot::UpdatePathMovement
constexpr float BOT_PATH_MAX_SEARCH_DIST     = 10000.0f; // 0x461C4000 (0x1802bed70)
constexpr float BOT_PATH_GOAL_Z_SLACK        = 80.0f;    // HalfHumanHeight(9.0f) + 71.0f (0x1802bed70)
constexpr float BOT_PATH_AGENT_RADIUS        = 16.0f;    // 0x41800000 (0x1802bed70)
constexpr float BOT_GOAL_APPROACH_DIST_SQ    = 40000.0f; // 200^2 units (0x1802e90a0)
constexpr float BOT_GOAL_NEAR_DIST_SQ        = 2500.0f;  // 50^2 units (0x1802e90a0)
constexpr float BOT_GOAL_DEFAULT_ARRIVE_DIST = 20.0f;    // default param_3 (0x1802e90a0)
constexpr float BOT_ENEMY_CLOSE_DIST_SQ      = 62500.0f; // 250^2 units (0x1802e6000)
constexpr float BOT_ENEMY_MED_DIST_SQ        = 250000.0f;// 500^2 units (0x1802e6000)
constexpr float BOT_ENEMY_FAR_DIST_SQ        = 4000000.0f;// 2000^2 units (0x1802e6000)
constexpr float BOT_ENEMY_MEMORY_TIMEOUT     = 20.0f;    // seconds (0x1802e6000)

// Tactical state identifiers corresponding to CCSBot::m_state (+0x5C0)
enum class BotTacticalState : std::uint32_t {
    Idle   = 0, // m_idleState (+0x300)
    Attack = 1, // m_attackState (+0x420)
    Hunt   = 2,
    MoveTo = 3
};

// Path segment entry (0x48 bytes in CCSBot::m_path at +0x688)
struct BotPathSegment {
    Vector3     m_pos{};
    CNavArea*   m_area{nullptr};
    std::uint32_t m_how{0}; // 0=ground, 1=jump, 2=ladder_up, 3=ladder_down
};

// Clean-room tactical bot navigation controller
class CCSBotNavigator {
public:
    BotTacticalState            m_state{BotTacticalState::Idle};
    std::uint32_t               m_enemyHandle{0xFFFFFFFFu}; // CHandle<CCSPlayerPawn> (+0x5A00)
    float                       m_lastEnemySawTime{0.0f};   // +0x5A14
    float                       m_repathCooldown{0.0f};     // +0x4F08
    std::vector<BotPathSegment> m_segments;                 // +0x688, count at +0x4E88
    std::size_t                 m_segmentIndex{0};          // +0x4E88 / +0x4F00
    bool                        m_hasGoal{false};
    Vector3                     m_goalPos{};

    // Evaluates tactical state transition from enemy visibility & distance (0x1802e6000)
    BotTacticalState EvaluateStateTransition(
        float currentTime,
        const Vector3& botPos,
        bool hasVisibleEnemy,
        const Vector3& enemyPos) noexcept
    {
        if (hasVisibleEnemy) {
            m_lastEnemySawTime = currentTime;
            const float distSq = (enemyPos - botPos).LengthSqr();
            if (distSq <= BOT_ENEMY_MED_DIST_SQ) {
                m_state = BotTacticalState::Attack;
                return m_state;
            }
            m_state = BotTacticalState::Hunt;
            return m_state;
        }

        if (m_enemyHandle != 0xFFFFFFFFu &&
            (currentTime - m_lastEnemySawTime) > BOT_ENEMY_MEMORY_TIMEOUT) {
            m_enemyHandle = 0xFFFFFFFFu;
        }

        m_state = m_hasGoal ? BotTacticalState::MoveTo : BotTacticalState::Idle;
        return m_state;
    }

    // Computes a path using CNavMesh::FindPath (0x1802bed70 -> 0x1810b2e40)
    bool ComputePath(
        CNavMesh& mesh,
        const Vector3& startPos,
        const Vector3& goalPos,
        const INavPathCost& costFunc)
    {
        m_segments.clear();
        m_segmentIndex = 0;
        m_goalPos = goalPos;

        CNavArea* startArea = mesh.GetNearestNavArea(startPos, BOT_PATH_MAX_SEARCH_DIST, NAV_MESH_INVALID);
        CNavArea* goalArea  = mesh.GetNearestNavArea(goalPos,  BOT_PATH_MAX_SEARCH_DIST, NAV_MESH_INVALID);
        if (!startArea || !goalArea) {
            m_hasGoal = false;
            return false;
        }

        std::vector<Vector3> waypoints;
        if (!mesh.FindPath(startPos, goalPos, startArea, goalArea, costFunc, waypoints, BOT_PATH_MAX_SEARCH_DIST, 1.0f)) {
            m_hasGoal = false;
            return false;
        }

        m_segments.reserve(waypoints.size());
        for (const auto& wp : waypoints) {
            BotPathSegment seg;
            seg.m_pos = wp;
            seg.m_area = mesh.GetNearestNavArea(wp, BOT_PATH_GOAL_Z_SLACK, NAV_MESH_INVALID);
            m_segments.push_back(seg);
        }
        m_hasGoal = !m_segments.empty();
        return m_hasGoal;
    }

    // Advances path movement and checks arrival (0x1802e90a0)
    // Returns true if the bot has arrived at the final goal within arriveRadius.
    bool UpdatePathMovement(const Vector3& botPos, float arriveRadius = BOT_GOAL_DEFAULT_ARRIVE_DIST) noexcept {
        if (m_segments.empty() || m_segmentIndex >= m_segments.size()) {
            m_hasGoal = false;
            return true;
        }

        const float arriveDist = (arriveRadius < 0.0f) ? BOT_GOAL_DEFAULT_ARRIVE_DIST : arriveRadius;
        const float arriveSq = arriveDist * arriveDist;

        while (m_segmentIndex < m_segments.size()) {
            const float distSq = (m_segments[m_segmentIndex].m_pos - botPos).LengthSqr();
            const bool isLast = (m_segmentIndex + 1 == m_segments.size());
            const float threshSq = isLast ? arriveSq : BOT_GOAL_NEAR_DIST_SQ;

            if (distSq < threshSq) {
                ++m_segmentIndex;
                if (isLast) {
                    m_hasGoal = false;
                    return true;
                }
            } else {
                break;
            }
        }
        return false;
    }
};

} // namespace cs2::navsystem
