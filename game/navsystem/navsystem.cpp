#include "navsystem.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <queue>

namespace cs2::navsystem {

namespace {

[[nodiscard]] float DistSq3D(const NavVec3& a, const NavVec3& b) noexcept {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = a.z - b.z;
    return dx * dx + dy * dy + dz * dz;
}

[[nodiscard]] float HeuristicCost(const NavVec3& a, const NavVec3& b, float vertical_mult) noexcept {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    const float dz = (b.z > a.z) ? (b.z - a.z) * vertical_mult : (a.z - b.z);
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

} // namespace

NavMeshInstance::NavMeshInstance(std::string map_name) noexcept
    : map_name_(std::move(map_name)) {}

void NavMeshInstance::AddArea(NavAreaRecord area) {
    const std::size_t idx = areas_.size();
    id_to_index_[area.area_id] = idx;
    areas_.push_back(std::move(area));
}

const NavAreaRecord* NavMeshInstance::FindAreaById(std::uint32_t area_id) const noexcept {
    const auto it = id_to_index_.find(area_id);
    if (it == id_to_index_.end()) {
        return nullptr;
    }
    return &areas_[it->second];
}

NavVec3 NavMeshInstance::GetClosestPointOnArea(const NavAreaRecord& area, const NavVec3& pos) const noexcept {
    NavVec3 clamped{};
    clamped.x = std::clamp(pos.x, area.bounds.mins.x, area.bounds.maxs.x);
    clamped.y = std::clamp(pos.y, area.bounds.mins.y, area.bounds.maxs.y);
    clamped.z = GetZ(area, clamped.x, clamped.y);
    return clamped;
}

float NavMeshInstance::GetZ(const NavAreaRecord& area, float x, float y) const noexcept {
    const float dx = area.bounds.maxs.x - area.bounds.mins.x;
    const float dy = area.bounds.maxs.y - area.bounds.mins.y;
    const float tx = (dx > 1e-4f) ? std::clamp((x - area.bounds.mins.x) / dx, 0.0f, 1.0f) : 0.5f;
    const float ty = (dy > 1e-4f) ? std::clamp((y - area.bounds.mins.y) / dy, 0.0f, 1.0f) : 0.5f;
    const float z_interp = area.bounds.mins.z + (area.bounds.maxs.z - area.bounds.mins.z) * (0.5f * (tx + ty));
    return z_interp;
}

const NavAreaRecord* NavMeshInstance::FindNearestArea(const NavVec3& pos, float max_dist) const noexcept {
    const float max_dist_sq = max_dist * max_dist;
    float best_dist_sq = max_dist_sq;
    const NavAreaRecord* best_area = nullptr;

    for (const auto& area : areas_) {
        const NavVec3 closest = GetClosestPointOnArea(area, pos);
        const float d2 = DistSq3D(pos, closest);
        if (d2 <= best_dist_sq) {
            best_dist_sq = d2;
            best_area = &area;
        }
    }
    return best_area;
}

bool CNavSystem::Init() {
    initialized_ = true;
    return true;
}

void CNavSystem::Shutdown() {
    active_mesh_.reset();
    initialized_ = false;
}

INavMesh* CNavSystem::LoadNavMesh(const char* map_name) {
    if (!initialized_ || map_name == nullptr) {
        return nullptr;
    }
    active_mesh_ = std::make_unique<NavMeshInstance>(map_name);
    return reinterpret_cast<INavMesh*>(active_mesh_.get());
}

void CNavSystem::UnloadNavMesh(INavMesh* mesh) {
    if (mesh != nullptr && reinterpret_cast<NavMeshInstance*>(mesh) == active_mesh_.get()) {
        active_mesh_.reset();
    }
}

INavMesh* CNavSystem::GetActiveNavMesh() const {
    return reinterpret_cast<INavMesh*>(active_mesh_.get());
}

INavArea* CNavSystem::GetNearestNavArea(const NavVec3& pos, float max_dist) const {
    if (!active_mesh_) {
        return nullptr;
    }
    return reinterpret_cast<INavArea*>(
        const_cast<NavAreaRecord*>(active_mesh_->FindNearestArea(pos, max_dist)));
}

bool CNavSystem::BuildPath(
    const NavVec3& start_pos,
    const NavVec3& goal_pos,
    const NavQueryFilter& filter,
    std::uint32_t* out_area_ids,
    std::uint32_t max_areas,
    std::uint32_t* out_area_count) const {
    if (out_area_count != nullptr) {
        *out_area_count = 0;
    }
    if (!active_mesh_ || out_area_ids == nullptr || max_areas == 0) {
        return false;
    }

    const NavAreaRecord* start_area = active_mesh_->FindNearestArea(start_pos, 512.0f);
    const NavAreaRecord* goal_area = active_mesh_->FindNearestArea(goal_pos, 512.0f);
    if (start_area == nullptr || goal_area == nullptr) {
        return false;
    }

    struct OpenNode {
        std::uint32_t area_id;
        float f_score;
        bool operator>(const OpenNode& other) const noexcept { return f_score > other.f_score; }
    };

    std::priority_queue<OpenNode, std::vector<OpenNode>, std::greater<OpenNode>> open_list;
    std::unordered_map<std::uint32_t, float> g_score;
    std::unordered_map<std::uint32_t, std::uint32_t> came_from;

    g_score[start_area->area_id] = 0.0f;
    open_list.push({start_area->area_id, HeuristicCost(start_area->center, goal_area->center, filter.vertical_cost_multiplier)});

    bool found = false;
    while (!open_list.empty()) {
        const OpenNode current = open_list.top();
        open_list.pop();

        if (current.area_id == goal_area->area_id) {
            found = true;
            break;
        }

        const NavAreaRecord* cur_area = active_mesh_->FindAreaById(current.area_id);
        if (cur_area == nullptr) {
            continue;
        }

        const float cur_g = g_score[current.area_id];
        for (const auto& conn : cur_area->connections) {
            const NavAreaRecord* next_area = active_mesh_->FindAreaById(conn.target_area_id);
            if (next_area == nullptr) {
                continue;
            }
            if ((next_area->attribute_flags & filter.exclude_flags) != 0u) {
                continue;
            }
            const float step_cost = HeuristicCost(cur_area->center, next_area->center, filter.vertical_cost_multiplier);
            const float tentative_g = cur_g + step_cost;
            const auto it = g_score.find(next_area->area_id);
            if (it == g_score.end() || tentative_g < it->second) {
                came_from[next_area->area_id] = current.area_id;
                g_score[next_area->area_id] = tentative_g;
                const float f = tentative_g + HeuristicCost(next_area->center, goal_area->center, filter.vertical_cost_multiplier);
                open_list.push({next_area->area_id, f});
            }
        }
    }

    if (!found) {
        return false;
    }

    std::vector<std::uint32_t> reversed_path;
    std::uint32_t trace = goal_area->area_id;
    reversed_path.push_back(trace);
    while (trace != start_area->area_id) {
        const auto it = came_from.find(trace);
        if (it == came_from.end()) {
            break;
        }
        trace = it->second;
        reversed_path.push_back(trace);
    }

    std::reverse(reversed_path.begin(), reversed_path.end());
    const std::uint32_t write_count = static_cast<std::uint32_t>(
        std::min<std::size_t>(reversed_path.size(), max_areas));
    for (std::uint32_t i = 0; i < write_count; ++i) {
        out_area_ids[i] = reversed_path[i];
    }
    if (out_area_count != nullptr) {
        *out_area_count = write_count;
    }
    return true;
}

} // namespace cs2::navsystem
