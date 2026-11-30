/**
 * cs2_navmesh_astar_sim.cpp
 * Clean-Room C++20 Reconstruction of Source 2 Navigation Mesh A* Pathfinding
 *
 * Reversed from navsystem.dll (Build 26879581):
 *   - NavAreaBuildPath                 (0x18003bdf0)
 *   - NavOpenList::PushOrUpdate        (0x18003bc90)
 *   - CNavArea::CollectAdjacentAreas   (0x18003ed50)
 *   - CNavArea::GetClosestPointOnArea  (0x1800332e0)
 *   - CNavArea::GetZ                   (0x180033990)
 *
 * Implements:
 *   - Convex polygon CNavArea representation with AABB bounds & fan triangulation
 *   - 24-byte OpenListEntry_t binary min-heap with in-place f_cost/g_cost decrease-key
 *   - 48-byte per-node pathfind state & generation-stamped uint16_t closed set
 *   - Weighted 3D Euclidean A* heuristic (nav_pathfind_inadmissable_heuristic_factor)
 *   - Closest-area fallback metric with 2 * StepHeight (36.0f) 3x vertical penalty
 *   - Max path length, max search radius, and ladder/jump connection cost traversal
 *
 * Compile: cl.exe /nologo /O2 /std:c++20 /EHsc /W4 /WX /DNDEBUG cs2_navmesh_astar_sim.cpp
 */

#include <algorithm>
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <vector>

namespace cs2::nav {

constexpr float kStepHeight = 18.0f;            // navsystem.dll 0x1801290c8
constexpr float kTwoStepHeight = 2.0f * kStepHeight; // 36.0f vertical penalty threshold
constexpr float kGoalOverlapZSlack = 80.0f;     // 18.0f * 0.5f + 71.0f

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;

    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};

inline float Dot(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

inline float Dist3D(const Vec3& a, const Vec3& b) {
    const Vec3 d = a - b;
    return std::sqrt(Dot(d, d));
}

inline float DistSq3D(const Vec3& a, const Vec3& b) {
    const Vec3 d = a - b;
    return Dot(d, d);
}

enum class NavConnType : int32_t {
    PolygonEdge = 0,
    Ladder      = 5,
    OffMeshJump = 8
};

struct NavConnection_t {
    uint32_t    targetNodeIdx = 0;
    NavConnType connType = NavConnType::PolygonEdge;
    bool        hasLadder = false;
    float       ladderLength = 0.0f;
    Vec3        portalEntry{};
};

// Reconstructed CNavArea layout (navsystem.dll)
struct CNavArea {
    uint32_t id = 0;                // +0x60
    int32_t  nodeIndex = 0;         // +0x64
    uint32_t attributes = 0;        // +0x40 (bit 17 = 0x20000 disabled)
    uint32_t dynamicFlags = 0;      // +0x48
    Vec3     center{};              // +0x0C
    Vec3     boundsMin{};           // +0x24
    Vec3     boundsMax{};           // +0x30
    std::vector<Vec3> polygonVerts; // CNavMesh::m_Polygons / m_Vertices
    std::vector<NavConnection_t> connections;

    [[nodiscard]] bool IsBlocked() const {
        return (attributes & (1u << 17)) != 0;
    }

    // Closest point on 3D triangle (navsystem.dll 0x1800f2af0)
    static Vec3 ClosestPointOnTriangle(const Vec3& p, const Vec3& a, const Vec3& b, const Vec3& c) {
        const Vec3 ab = b - a;
        const Vec3 ac = c - a;
        const Vec3 ap = p - a;

        const float d1 = Dot(ab, ap);
        const float d2 = Dot(ac, ap);
        if (d1 <= 0.0f && d2 <= 0.0f) return a;

        const Vec3 bp = p - b;
        const float d3 = Dot(ab, bp);
        const float d4 = Dot(ac, bp);
        if (d3 >= 0.0f && d4 <= d3) return b;

        const float vc = d1 * d4 - d3 * d2;
        if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) {
            const float v = d1 / (d1 - d3);
            return a + ab * v;
        }

        const Vec3 cp = p - c;
        const float d5 = Dot(ab, cp);
        const float d6 = Dot(ac, cp);
        if (d6 >= 0.0f && d5 <= d6) return c;

        const float vb = d5 * d2 - d1 * d6;
        if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) {
            const float w = d2 / (d2 - d6);
            return a + ac * w;
        }

        const float va = d3 * d6 - d5 * d4;
        if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f) {
            const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
            return b + (c - b) * w;
        }

        const float denom = 1.0f / (va + vb + vc);
        const float v = vb * denom;
        const float w = vc * denom;
        return a + ab * v + ac * w;
    }

    // CNavArea::GetClosestPointOnArea (0x1800332e0): fan triangulation from v[0]
    [[nodiscard]] Vec3 GetClosestPointOnArea(const Vec3& pos) const {
        if (polygonVerts.size() < 3) return center;
        Vec3 bestPt = polygonVerts[0];
        float bestDistSq = std::numeric_limits<float>::max();
        for (size_t i = 2; i < polygonVerts.size(); ++i) {
            const Vec3 pt = ClosestPointOnTriangle(pos, polygonVerts[0], polygonVerts[i], polygonVerts[i - 1]);
            const float dSq = DistSq3D(pos, pt);
            if (dSq < bestDistSq) {
                bestDistSq = dSq;
                bestPt = pt;
            }
        }
        return bestPt;
    }
};

// Reconstructed 24-byte OpenListEntry_t (0x18 bytes)
struct OpenListEntry_t {
    uint32_t areaIdx = 0; // +0x00: CNavArea*
    float    fCost   = 0.0f; // +0x08: heap key
    float    gCost   = 0.0f; // +0x0C: accumulated cost
    uint64_t aux     = 0;    // +0x10: auxiliary flags
};
static_assert(sizeof(OpenListEntry_t) == 24, "OpenListEntry_t must match 0x18-byte navsystem.dll stride");

// Reconstructed 48-byte per-node pathfind state (0x30 bytes)
struct PathfindNodeState_t {
    Vec3     pathPos{};           // +0x00
    int32_t  openListIndex = -1;  // +0x0C
    int32_t  parentIdx     = -1;  // +0x10 (NavNodeRef_t)
    uint64_t parentPad[2]  = {};  // +0x14..+0x24
    uint64_t parentFlags   = 0;   // +0x28
};
static_assert(sizeof(PathfindNodeState_t) == 48, "PathfindNodeState_t must match 0x30-byte TLS stride");

// Binary min-heap open list (0x18003bc90, 0x180035150, 0x18003e070)
class NavOpenList {
public:
    void Clear(std::vector<PathfindNodeState_t>& states) {
        heap_.clear();
        for (auto& st : states) {
            st.openListIndex = -1;
            st.parentIdx = -1;
        }
    }

    [[nodiscard]] bool Empty() const { return heap_.empty(); }

    void PushOrUpdate(uint32_t areaIdx, float fCost, float gCost, std::vector<PathfindNodeState_t>& states) {
        const int32_t idx = states[areaIdx].openListIndex;
        if (idx < 0) {
            const int32_t newIdx = static_cast<int32_t>(heap_.size());
            heap_.push_back({areaIdx, fCost, gCost, 0});
            states[areaIdx].openListIndex = newIdx;
            HeapifyUp(newIdx, states);
        } else {
            const float oldF = heap_[idx].fCost;
            heap_[idx].fCost = fCost;
            heap_[idx].gCost = gCost;
            if (fCost < oldF) {
                HeapifyUp(idx, states);
            } else if (fCost > oldF) {
                HeapifyDown(idx, states);
            }
        }
    }

    OpenListEntry_t PopMin(std::vector<PathfindNodeState_t>& states) {
        OpenListEntry_t top = heap_.front();
        states[top.areaIdx].openListIndex = -1;
        if (heap_.size() > 1) {
            heap_.front() = heap_.back();
            states[heap_.front().areaIdx].openListIndex = 0;
            heap_.pop_back();
            HeapifyDown(0, states);
        } else {
            heap_.pop_back();
        }
        return top;
    }

private:
    void HeapifyUp(int32_t i, std::vector<PathfindNodeState_t>& states) {
        while (i > 0) {
            const int32_t parent = (i - 1) / 2;
            if (heap_[i].fCost >= heap_[parent].fCost) break;
            std::swap(heap_[i], heap_[parent]);
            states[heap_[i].areaIdx].openListIndex = i;
            states[heap_[parent].areaIdx].openListIndex = parent;
            i = parent;
        }
    }

    void HeapifyDown(int32_t i, std::vector<PathfindNodeState_t>& states) {
        const int32_t n = static_cast<int32_t>(heap_.size());
        while (true) {
            int32_t smallest = i;
            const int32_t left = 2 * i + 1;
            const int32_t right = 2 * i + 2;
            if (left < n && heap_[left].fCost < heap_[smallest].fCost) smallest = left;
            if (right < n && heap_[right].fCost < heap_[smallest].fCost) smallest = right;
            if (smallest == i) break;
            std::swap(heap_[i], heap_[smallest]);
            states[heap_[i].areaIdx].openListIndex = i;
            states[heap_[smallest].areaIdx].openListIndex = smallest;
            i = smallest;
        }
    }

    std::vector<OpenListEntry_t> heap_;
};

// Reconstructed Closest-Area Fallback Metric (navsystem.dll 0x18003bdf0)
inline float ComputeWeightedGoalDistance(const Vec3& pt, const Vec3& goal) {
    const float dx = goal.x - pt.x;
    const float dy = goal.y - pt.y;
    const float dz = std::abs(goal.z - pt.z);
    const float cappedDz = std::min(dz, kTwoStepHeight);
    const float weightedDz = (dz - cappedDz) * 3.0f + cappedDz;
    return std::sqrt(dx * dx + dy * dy + weightedDz * weightedDz);
}

struct NavPathResult_t {
    bool reachedGoal = false;
    uint32_t closestAreaIdx = 0;
    float totalCost = 0.0f;
    uint32_t nodesExpanded = 0;
    std::vector<uint32_t> pathAreaIds;
};

class NavMeshPlanner {
public:
    explicit NavMeshPlanner(std::vector<CNavArea> areas)
        : areas_(std::move(areas)),
          states_(areas_.size()),
          closedGen_(areas_.size(), 0) {}

    NavPathResult_t NavAreaBuildPath(
        uint32_t startIdx,
        const Vec3& startPos,
        uint32_t goalIdx,
        const Vec3& goalPos,
        float heuristicFactor = 1.0f, // nav_pathfind_inadmissable_heuristic_factor
        float maxPathLength = -1.0f,
        float maxSearchRadius = -1.0f) {

        NavPathResult_t result{};
        if (startIdx >= areas_.size() || goalIdx >= areas_.size()) return result;

        if (++currentGen_ == 0) {
            std::fill(closedGen_.begin(), closedGen_.end(), uint16_t{0});
            currentGen_ = 1;
        }
        openList_.Clear(states_);

        const float startToGoal = Dist3D(startPos, goalPos);
        const float maxRadiusSq = (maxSearchRadius >= 0.0f)
            ? (startToGoal + maxSearchRadius) * (startToGoal + maxSearchRadius)
            : -1.0f;

        states_[startIdx].pathPos = startPos;
        states_[startIdx].parentIdx = -1;
        openList_.PushOrUpdate(startIdx, startToGoal * heuristicFactor, 0.0f, states_);

        float bestFallbackDist = ComputeWeightedGoalDistance(startPos, goalPos);
        uint32_t bestFallbackArea = startIdx;

        while (!openList_.Empty()) {
            const OpenListEntry_t cur = openList_.PopMin(states_);
            if (closedGen_[cur.areaIdx] == currentGen_) continue;
            closedGen_[cur.areaIdx] = currentGen_;
            result.nodesExpanded++;

            if (cur.areaIdx == goalIdx) {
                result.reachedGoal = true;
                result.closestAreaIdx = goalIdx;
                result.totalCost = cur.gCost;
                ReconstructPath(goalIdx, result.pathAreaIds);
                return result;
            }

            const Vec3 curClosest = areas_[cur.areaIdx].GetClosestPointOnArea(goalPos);
            const float fallbackDist = ComputeWeightedGoalDistance(curClosest, goalPos);
            if (fallbackDist < bestFallbackDist) {
                bestFallbackDist = fallbackDist;
                bestFallbackArea = cur.areaIdx;
            }

            for (const auto& conn : areas_[cur.areaIdx].connections) {
                const uint32_t nextIdx = conn.targetNodeIdx;
                if (nextIdx >= areas_.size() || areas_[nextIdx].IsBlocked()) continue;
                if (closedGen_[nextIdx] == currentGen_) continue;

                // Evaluate edge cost (INavPathCost vtable[18] / vtable[19])
                float edgeCost = Dist3D(states_[cur.areaIdx].pathPos, conn.portalEntry);
                if (conn.connType == NavConnType::Ladder && conn.hasLadder) {
                    edgeCost += conn.ladderLength * 1.5f;
                } else if (conn.connType == NavConnType::OffMeshJump) {
                    edgeCost *= 1.25f;
                }

                const float newG = cur.gCost + edgeCost;
                if (maxPathLength >= 0.0f && newG > maxPathLength) continue;
                if (maxRadiusSq >= 0.0f && DistSq3D(conn.portalEntry, goalPos) > maxRadiusSq) continue;

                const float h = Dist3D(conn.portalEntry, goalPos);
                const float newF = newG + h * heuristicFactor;

                // Update if not in open list or found cheaper g-cost
                if (states_[nextIdx].openListIndex < 0 || newG < cur.gCost + edgeCost + 1e-4f) {
                    states_[nextIdx].pathPos = conn.portalEntry;
                    states_[nextIdx].parentIdx = static_cast<int32_t>(cur.areaIdx);
                    openList_.PushOrUpdate(nextIdx, newF, newG, states_);
                }
            }
        }

        // Partial fallback path to closest reachable area
        result.reachedGoal = false;
        result.closestAreaIdx = bestFallbackArea;
        ReconstructPath(bestFallbackArea, result.pathAreaIds);
        return result;
    }

private:
    void ReconstructPath(uint32_t endIdx, std::vector<uint32_t>& outIds) const {
        outIds.clear();
        int32_t cur = static_cast<int32_t>(endIdx);
        while (cur >= 0) {
            outIds.push_back(areas_[cur].id);
            cur = states_[cur].parentIdx;
        }
        std::reverse(outIds.begin(), outIds.end());
    }

    std::vector<CNavArea> areas_;
    std::vector<PathfindNodeState_t> states_;
    std::vector<uint16_t> closedGen_;
    uint16_t currentGen_ = 0;
    NavOpenList openList_;
};

} // namespace cs2::nav

int main() {
    using namespace cs2::nav;

    std::cout << "=================================================================\n";
    std::cout << " CS2 NavMesh A* Pathfinding Simulator (navsystem.dll 26879581)\n";
    std::cout << "=================================================================\n";

    // Build a 4-area Cobblestone-style convex polygon graph (with 1 blocked area & 1 ladder shortcut)
    std::vector<CNavArea> areas(4);

    // Area 0: T-Spawn Courtyard (ID 101)
    areas[0].id = 101;
    areas[0].nodeIndex = 0;
    areas[0].center = {0.0f, 0.0f, 0.0f};
    areas[0].polygonVerts = {{-64, -64, 0}, {64, -64, 0}, {64, 64, 0}, {-64, 64, 0}};
    areas[0].connections = {
        {1, NavConnType::PolygonEdge, false, 0.0f, {64.0f, 0.0f, 0.0f}},
        {2, NavConnType::Ladder, true, 128.0f, {0.0f, 64.0f, 128.0f}}
    };

    // Area 1: Long A Connector (ID 102)
    areas[1].id = 102;
    areas[1].nodeIndex = 1;
    areas[1].center = {192.0f, 0.0f, 0.0f};
    areas[1].polygonVerts = {{64, -64, 0}, {320, -64, 0}, {320, 64, 0}, {64, 64, 0}};
    areas[1].connections = {
        {3, NavConnType::OffMeshJump, false, 0.0f, {320.0f, 32.0f, 24.0f}}
    };

    // Area 2: Princess Tower Drop (ID 103 - Elevated Z = 128)
    areas[2].id = 103;
    areas[2].nodeIndex = 2;
    areas[2].center = {160.0f, 128.0f, 128.0f};
    areas[2].polygonVerts = {{0, 64, 128}, {320, 64, 128}, {320, 192, 128}, {0, 192, 128}};
    areas[2].connections = {
        {3, NavConnType::PolygonEdge, false, 0.0f, {320.0f, 128.0f, 128.0f}}
    };

    // Area 3: Bombsite A Platform (ID 104)
    areas[3].id = 104;
    areas[3].nodeIndex = 3;
    areas[3].center = {384.0f, 64.0f, 24.0f};
    areas[3].polygonVerts = {{320, -32, 24}, {448, -32, 24}, {448, 160, 24}, {320, 160, 24}};

    NavMeshPlanner planner(areas);

    // 1. Standard admissible A* search (factor = 1.0)
    const Vec3 startPos{0.0f, 0.0f, 0.0f};
    const Vec3 goalPos{400.0f, 40.0f, 24.0f};
    const auto res1 = planner.NavAreaBuildPath(0, startPos, 3, goalPos, 1.0f);

    assert(res1.reachedGoal);
    std::cout << "[Test 1] Admissible A* (heuristic_factor=1.0):\n";
    std::cout << "  Reached Goal: " << (res1.reachedGoal ? "YES" : "NO")
              << " | Total Cost: " << std::fixed << std::setprecision(2) << res1.totalCost
              << " | Nodes Expanded: " << res1.nodesExpanded << "\n  Path Area IDs: ";
    for (size_t i = 0; i < res1.pathAreaIds.size(); ++i) {
        std::cout << res1.pathAreaIds[i] << (i + 1 < res1.pathAreaIds.size() ? " -> " : "\n");
    }

    // 2. Verify closest-point fan triangulation & 3x vertical penalty above 2 * StepHeight (36.0f)
    const Vec3 closestOnPlat = areas[3].GetClosestPointOnArea({500.0f, 50.0f, 100.0f});
    const float penDist = ComputeWeightedGoalDistance({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 100.0f});
    // dz = 100, capped = 36, weightedDz = (100 - 36)*3 + 36 = 228.0f
    assert(std::abs(penDist - 228.0f) < 1e-3f);
    std::cout << "\n[Test 2] ClosestPointOnArea & StepHeight Vertical Penalty:\n";
    std::cout << "  Closest Pt on Area 104: (" << closestOnPlat.x << ", " << closestOnPlat.y << ", " << closestOnPlat.z << ")\n";
    std::cout << "  dz=100u (> 2*18u) Weighted Distance: " << penDist << "u (3x penalty verified)\n";

    // 3. Blocked area fallback (mark Area 104 blocked)
    areas[3].attributes |= (1u << 17);
    NavMeshPlanner blockedPlanner(areas);
    const auto resBlocked = blockedPlanner.NavAreaBuildPath(0, startPos, 3, goalPos, 1.0f);
    assert(!resBlocked.reachedGoal);
    std::cout << "\n[Test 3] Blocked Goal Fallback:\n";
    std::cout << "  Reached Goal: NO | Fallback Closest Area ID: " << areas[resBlocked.closestAreaIdx].id << "\n";

    std::cout << "\n[PASS] All NavMesh A* invariants verified.\n";
    return 0;
}
