#pragma once

// ============================================================================
// Source 2 Navigation System Implementation Header (navsystem.dll)
// Provenance:
//   NavAreaBuildPath:              navsystem.dll @ 0x18003BDF0
//   CNavArea::CollectAdjacentAreas: navsystem.dll @ 0x18003ED50
//   CNavArea::GetClosestPointOnArea: navsystem.dll @ 0x1800332E0
//   CNavArea::GetZ:                navsystem.dll @ 0x180033990
//   NavOpenList::PushOrUpdate:     navsystem.dll @ 0x18003BC90
// ============================================================================

#include "../../sdk/include/navsystem/inavsystem.hpp"
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace cs2::navsystem {

struct NavConnection {
    std::uint32_t target_area_id{0};
    std::uint8_t direction{0};
    float portal_width{0.0f};
};

struct NavAreaRecord {
    std::uint32_t area_id{0};
    std::uint32_t attribute_flags{0};
    NavBounds bounds{};
    NavVec3 center{};
    std::vector<NavConnection> connections;
};

class NavMeshInstance final {
public:
    explicit NavMeshInstance(std::string map_name) noexcept;

    [[nodiscard]] const std::string& MapName() const noexcept { return map_name_; }
    void AddArea(NavAreaRecord area);
    [[nodiscard]] const NavAreaRecord* FindAreaById(std::uint32_t area_id) const noexcept;
    [[nodiscard]] const NavAreaRecord* FindNearestArea(const NavVec3& pos, float max_dist) const noexcept;
    [[nodiscard]] float GetZ(const NavAreaRecord& area, float x, float y) const noexcept;
    [[nodiscard]] NavVec3 GetClosestPointOnArea(const NavAreaRecord& area, const NavVec3& pos) const noexcept;
    [[nodiscard]] std::size_t AreaCount() const noexcept { return areas_.size(); }

private:
    std::string map_name_;
    std::vector<NavAreaRecord> areas_;
    std::unordered_map<std::uint32_t, std::size_t> id_to_index_;
};

class CNavSystem final : public INavSystem {
public:
    CNavSystem() noexcept = default;
    ~CNavSystem() override = default;

    bool Init() override;
    void Shutdown() override;
    INavMesh* LoadNavMesh(const char* map_name) override;
    void UnloadNavMesh(INavMesh* mesh) override;
    INavMesh* GetActiveNavMesh() const override;
    INavArea* GetNearestNavArea(const NavVec3& pos, float max_dist) const override;
    bool BuildPath(
        const NavVec3& start_pos,
        const NavVec3& goal_pos,
        const NavQueryFilter& filter,
        std::uint32_t* out_area_ids,
        std::uint32_t max_areas,
        std::uint32_t* out_area_count) const override;

    [[nodiscard]] NavMeshInstance* GetActiveMeshInstance() const noexcept { return active_mesh_.get(); }

private:
    bool initialized_{false};
    std::unique_ptr<NavMeshInstance> active_mesh_;
};

} // namespace cs2::navsystem
