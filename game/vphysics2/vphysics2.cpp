#include "vphysics2.hpp"

#include <algorithm>
#include <cmath>

namespace cs2::vphysics2 {

bool CVPhysics2Interface::Startup() {
    started_ = true;
    return true;
}

void CVPhysics2Interface::Shutdown() {
    worlds_.clear();
    started_ = false;
}

IVPhysics2World* CVPhysics2Interface::CreateWorld() {
    if (!started_) {
        return nullptr;
    }
    auto world = std::make_unique<RubikonWorldState>();
    world->world_id = next_world_id_++;
    RubikonWorldState* raw = world.get();
    worlds_.push_back(std::move(world));
    return reinterpret_cast<IVPhysics2World*>(raw);
}

void CVPhysics2Interface::DestroyWorld(IVPhysics2World* world) {
    worlds_.erase(
        std::remove_if(worlds_.begin(), worlds_.end(),
            [world](const std::unique_ptr<RubikonWorldState>& w) {
                return reinterpret_cast<IVPhysics2World*>(w.get()) == world;
            }),
        worlds_.end());
}

RayTraceResult CVPhysics2Interface::TraceRayAABB(
    const PhysVec3& start,
    const PhysVec3& end,
    const PhysAABB& box) const {
    RayTraceResult out{};
    const float dir[3] = {end.x - start.x, end.y - start.y, end.z - start.z};
    const float orig[3] = {start.x, start.y, start.z};
    const float bmin[3] = {box.mins.x - RUBIKON_SKIN_MARGIN, box.mins.y - RUBIKON_SKIN_MARGIN, box.mins.z - RUBIKON_SKIN_MARGIN};
    const float bmax[3] = {box.maxs.x + RUBIKON_SKIN_MARGIN, box.maxs.y + RUBIKON_SKIN_MARGIN, box.maxs.z + RUBIKON_SKIN_MARGIN};

    float tmin = 0.0f;
    float tmax = 1.0f;
    int hit_axis = -1;
    float hit_sign = 0.0f;

    for (int i = 0; i < 3; ++i) {
        if (std::fabs(dir[i]) < 1e-8f) {
            if (orig[i] < bmin[i] || orig[i] > bmax[i]) {
                return out;
            }
        } else {
            const float inv = 1.0f / dir[i];
            float t1 = (bmin[i] - orig[i]) * inv;
            float t2 = (bmax[i] - orig[i]) * inv;
            float sign = -1.0f;
            if (t1 > t2) {
                std::swap(t1, t2);
                sign = 1.0f;
            }
            if (t1 > tmin) {
                tmin = t1;
                hit_axis = i;
                hit_sign = sign;
            }
            tmax = std::min(tmax, t2);
            if (tmin > tmax) {
                return out;
            }
        }
    }

    out.hit = true;
    out.fraction = tmin;
    out.hit_pos = {
        start.x + dir[0] * tmin,
        start.y + dir[1] * tmin,
        start.z + dir[2] * tmin
    };
    if (hit_axis == 0) out.normal = {hit_sign, 0.0f, 0.0f};
    if (hit_axis == 1) out.normal = {0.0f, hit_sign, 0.0f};
    if (hit_axis == 2) out.normal = {0.0f, 0.0f, hit_sign};
    return out;
}

} // namespace cs2::vphysics2
