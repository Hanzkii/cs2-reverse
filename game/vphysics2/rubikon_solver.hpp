#pragma once

// ============================================================================
// Source 2 Rubikon Physics (vphysics2.dll) Clean-Room Solver & Schema Header
// Target Build: CS2 Build 27459479 (2026-12-16)
//
// Provenance (Zero-Hallucination / Verified Sources):
//   Schema metadata:  docs/api/v1/schemas/vphysics2.json (build_id: 27459479)
//                     docs/api/v1/schemas/client.json (AABB_t)
//                     sdk/generated/vphysics2.hpp
//
// Notes on Build 27459479 schema coverage:
//   - `RnQueryShapeAttr_t` is not emitted as a top-level class in
//     docs/api/v1/schemas/vphysics2.json for Build 27459479.
//   - `RnSphere_t` is referenced by `RnSphereDesc_t::m_Sphere` at offset +0x18.
//     Since `sizeof(RnSphereDesc_t) == 40` and base `sizeof(RnShapeDesc_t) == 24`,
//     the inline `RnSphere_t` payload is exactly 16 bytes (Vector + float32).
//   - All contact solver parameters (restitution, friction, slop, Baumgarte
//     bias factor, numerical epsilon) are explicit function arguments; no
//     unverified magic constants are hardcoded.
// ============================================================================

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

namespace cs2::vphysics2::rubikon {

// ----------------------------------------------------------------------------
// Fundamental Math & Schema Layout Helpers
// ----------------------------------------------------------------------------

struct Vec3 {
    float x{0.0f};
    float y{0.0f};
    float z{0.0f};

    constexpr Vec3() noexcept = default;
    constexpr Vec3(float x_, float y_, float z_) noexcept : x(x_), y(y_), z(z_) {}

    [[nodiscard]] constexpr Vec3 operator+(const Vec3& o) const noexcept { return {x + o.x, y + o.y, z + o.z}; }
    [[nodiscard]] constexpr Vec3 operator-(const Vec3& o) const noexcept { return {x - o.x, y - o.y, z - o.z}; }
    [[nodiscard]] constexpr Vec3 operator-() const noexcept { return {-x, -y, -z}; }
    [[nodiscard]] constexpr Vec3 operator*(float s) const noexcept { return {x * s, y * s, z * s}; }

    constexpr Vec3& operator+=(const Vec3& o) noexcept { x += o.x; y += o.y; z += o.z; return *this; }
    constexpr Vec3& operator-=(const Vec3& o) noexcept { x -= o.x; y -= o.y; z -= o.z; return *this; }

    [[nodiscard]] constexpr float Dot(const Vec3& o) const noexcept { return x * o.x + y * o.y + z * o.z; }
    [[nodiscard]] constexpr Vec3 Cross(const Vec3& o) const noexcept {
        return {
            y * o.z - z * o.y,
            z * o.x - x * o.z,
            x * o.y - y * o.x
        };
    }

    [[nodiscard]] constexpr float LengthSqr() const noexcept { return Dot(*this); }
    [[nodiscard]] float Length() const noexcept { return std::sqrt(LengthSqr()); }

    [[nodiscard]] Vec3 Normalized(float eps = 1e-8f) const noexcept {
        const float len = Length();
        if (len <= eps) {
            return {0.0f, 0.0f, 0.0f};
        }
        const float inv = 1.0f / len;
        return {x * inv, y * inv, z * inv};
    }
};

static_assert(sizeof(Vec3) == 12);
static_assert(alignof(Vec3) == 4);

// client.json :: AABB_t (size: 24)
struct AABB_t {
    Vec3 m_vMinBounds{}; // +0x00
    Vec3 m_vMaxBounds{}; // +0x0C
};
static_assert(sizeof(AABB_t) == 24);
static_assert(offsetof(AABB_t, m_vMinBounds) == 0);
static_assert(offsetof(AABB_t, m_vMaxBounds) == 12);

// Standard Source 2 row-major 3x4 transform matrix (48 bytes)
struct Matrix3x4_t {
    float m[3][4]{};
};
static_assert(sizeof(Matrix3x4_t) == 48);

// Layout-accurate 24-byte CUtlVector header (x64) matching schema field stride
template <typename T>
struct UtlVectorRaw_t {
    int32_t m_Size{0};
    int32_t m_Padding{0};
    T* m_pMemory{nullptr};
    int32_t m_nAllocationCount{0};
    int32_t m_nGrowSize{0};
};
static_assert(sizeof(UtlVectorRaw_t<void>) == 24);
static_assert(alignof(UtlVectorRaw_t<void>) == 8);

// ----------------------------------------------------------------------------
// Verified Build 27459479 Schema Enums (vphysics2.json)
// ----------------------------------------------------------------------------

// vphysics2.dll :: JointAxis_t (size: 4)
enum class JointAxis_t : uint32_t {
    JOINT_AXIS_X = 0,
    JOINT_AXIS_Y = 1,
    JOINT_AXIS_Z = 2,
    JOINT_AXIS_COUNT = 3,
};
static_assert(sizeof(JointAxis_t) == 4);

// vphysics2.dll :: JointMotion_t (size: 4)
enum class JointMotion_t : uint32_t {
    JOINT_MOTION_FREE = 0,
    JOINT_MOTION_LOCKED = 1,
    JOINT_MOTION_COUNT = 2,
};
static_assert(sizeof(JointMotion_t) == 4);

// vphysics2.dll :: PhysGenericShapeType_t (size: 1)
enum class PhysGenericShapeType_t : uint8_t {
    GENERIC_SHAPE_POINT = 0,
    GENERIC_SHAPE_SPHERE = 1,
    GENERIC_SHAPE_AABB = 2,
    GENERIC_SHAPE_CAPSULE = 3,
    GENERIC_SHAPE_HULL = 4,
};
static_assert(sizeof(PhysGenericShapeType_t) == 1);

// vphysics2.dll :: VPhysXJoint_t::Flags_t (size: 4)
enum class VPhysXJointFlags_t : uint32_t {
    JOINT_FLAGS_NONE = 0,
    JOINT_FLAGS_BODY1_FIXED = 1,
    JOINT_FLAGS_USE_BLOCK_SOLVER = 2,
};
static_assert(sizeof(VPhysXJointFlags_t) == 4);

// ----------------------------------------------------------------------------
// Verified Build 27459479 Rubikon Data Structures (vphysics2.json)
// ----------------------------------------------------------------------------

// vphysics2.dll :: RnHalfEdge_t (size: 4, align: 1)
struct RnHalfEdge_t {
    uint8_t m_nNext{0};   // +0x00
    uint8_t m_nTwin{0};   // +0x01
    uint8_t m_nOrigin{0}; // +0x02
    uint8_t m_nFace{0};   // +0x03
};
static_assert(sizeof(RnHalfEdge_t) == 4);
static_assert(alignof(RnHalfEdge_t) == 1);
static_assert(offsetof(RnHalfEdge_t, m_nNext) == 0);
static_assert(offsetof(RnHalfEdge_t, m_nTwin) == 1);
static_assert(offsetof(RnHalfEdge_t, m_nOrigin) == 2);
static_assert(offsetof(RnHalfEdge_t, m_nFace) == 3);

// vphysics2.dll :: RnFace_t (size: 1, align: 1)
struct RnFace_t {
    uint8_t m_nEdge{0}; // +0x00
};
static_assert(sizeof(RnFace_t) == 1);
static_assert(alignof(RnFace_t) == 1);
static_assert(offsetof(RnFace_t, m_nEdge) == 0);

// vphysics2.dll :: RnVertex_t (size: 1, align: 1)
struct RnVertex_t {
    uint8_t m_nEdge{0}; // +0x00
};
static_assert(sizeof(RnVertex_t) == 1);
static_assert(alignof(RnVertex_t) == 1);
static_assert(offsetof(RnVertex_t, m_nEdge) == 0);

// vphysics2.dll :: RnPlane_t (size: 16, align: 4)
struct RnPlane_t {
    Vec3 m_vNormal{};       // +0x00
    float m_flOffset{0.0f}; // +0x0C
};
static_assert(sizeof(RnPlane_t) == 16);
static_assert(alignof(RnPlane_t) == 4);
static_assert(offsetof(RnPlane_t, m_vNormal) == 0);
static_assert(offsetof(RnPlane_t, m_flOffset) == 12);

// vphysics2.dll :: RnTriangle_t (size: 12, align: 4)
struct RnTriangle_t {
    int32_t m_nIndex[3]{0, 0, 0}; // +0x00
};
static_assert(sizeof(RnTriangle_t) == 12);
static_assert(alignof(RnTriangle_t) == 4);
static_assert(offsetof(RnTriangle_t, m_nIndex) == 0);

// vphysics2.dll :: RnWing_t (size: 12, align: 4)
struct RnWing_t {
    int32_t m_nIndex[3]{0, 0, 0}; // +0x00
};
static_assert(sizeof(RnWing_t) == 12);
static_assert(alignof(RnWing_t) == 4);

// vphysics2.dll :: RnNode_t (size: 32, align: 16)
struct alignas(16) RnNode_t {
    Vec3 m_vMin{};                 // +0x00
    uint32_t m_nChildren{0};       // +0x0C
    Vec3 m_vMax{};                 // +0x10
    uint32_t m_nTriangleOffset{0}; // +0x1C
};
static_assert(sizeof(RnNode_t) == 32);
static_assert(alignof(RnNode_t) == 16);
static_assert(offsetof(RnNode_t, m_vMin) == 0);
static_assert(offsetof(RnNode_t, m_nChildren) == 12);
static_assert(offsetof(RnNode_t, m_vMax) == 16);
static_assert(offsetof(RnNode_t, m_nTriangleOffset) == 28);

// vphysics2.dll :: RnSphere_t (inferred 16 bytes from RnSphereDesc_t: 40 - 24 = 16)
struct RnSphere_t {
    Vec3 m_vCenter{};       // +0x00
    float m_flRadius{0.0f}; // +0x0C
};
static_assert(sizeof(RnSphere_t) == 16);
static_assert(alignof(RnSphere_t) == 4);
static_assert(offsetof(RnSphere_t, m_vCenter) == 0);
static_assert(offsetof(RnSphere_t, m_flRadius) == 12);

// vphysics2.dll :: RnCapsule_t (size: 28, align: 4)
struct RnCapsule_t {
    Vec3 m_vCenter[2]{};    // +0x00
    float m_flRadius{0.0f}; // +0x18
};
static_assert(sizeof(RnCapsule_t) == 28);
static_assert(alignof(RnCapsule_t) == 4);
static_assert(offsetof(RnCapsule_t, m_vCenter) == 0);
static_assert(offsetof(RnCapsule_t, m_flRadius) == 24);

// vphysics2.dll :: CRegionSVM (size: 48, align: 8)
struct CRegionSVM_t {
    UtlVectorRaw_t<RnPlane_t> m_Planes{}; // +0x00
    UtlVectorRaw_t<uint32_t> m_Nodes{};   // +0x18
};
static_assert(sizeof(CRegionSVM_t) == 48);
static_assert(alignof(CRegionSVM_t) == 8);
static_assert(offsetof(CRegionSVM_t, m_Planes) == 0);
static_assert(offsetof(CRegionSVM_t, m_Nodes) == 24);

// vphysics2.dll :: RnHull_t (size: 248, align: 8)
struct RnHull_t {
    Vec3 m_vCentroid{};                         // +0x00
    float m_flMaxAngularRadius{0.0f};           // +0x0C
    float m_flMinCentroidRadius{0.0f};          // +0x10
    AABB_t m_Bounds{};                          // +0x14
    Vec3 m_vOrthographicAreas{};                // +0x2C
    Matrix3x4_t m_MassProperties{};             // +0x38
    float m_flVolume{0.0f};                     // +0x68
    float m_flSurfaceArea{0.0f};                // +0x6C
    UtlVectorRaw_t<Vec3> m_VertexPositions{};   // +0x70
    UtlVectorRaw_t<RnPlane_t> m_FacePlanes{};   // +0x88
    uint32_t m_nFlags{0};                       // +0xA0
    uint32_t m_PadA4{0};                        // +0xA4 (alignment padding)
    CRegionSVM_t* m_pRegionSVM{nullptr};        // +0xA8
    UtlVectorRaw_t<RnVertex_t> m_Vertices{};    // +0xB0
    UtlVectorRaw_t<RnHalfEdge_t> m_Edges{};     // +0xC8
    UtlVectorRaw_t<RnFace_t> m_Faces{};         // +0xE0
};
static_assert(sizeof(RnHull_t) == 248);
static_assert(alignof(RnHull_t) == 8);
static_assert(offsetof(RnHull_t, m_vCentroid) == 0x00);
static_assert(offsetof(RnHull_t, m_flMaxAngularRadius) == 0x0C);
static_assert(offsetof(RnHull_t, m_flMinCentroidRadius) == 0x10);
static_assert(offsetof(RnHull_t, m_Bounds) == 0x14);
static_assert(offsetof(RnHull_t, m_vOrthographicAreas) == 0x2C);
static_assert(offsetof(RnHull_t, m_MassProperties) == 0x38);
static_assert(offsetof(RnHull_t, m_flVolume) == 0x68);
static_assert(offsetof(RnHull_t, m_flSurfaceArea) == 0x6C);
static_assert(offsetof(RnHull_t, m_VertexPositions) == 0x70);
static_assert(offsetof(RnHull_t, m_FacePlanes) == 0x88);
static_assert(offsetof(RnHull_t, m_nFlags) == 0xA0);
static_assert(offsetof(RnHull_t, m_pRegionSVM) == 0xA8);
static_assert(offsetof(RnHull_t, m_Vertices) == 0xB0);
static_assert(offsetof(RnHull_t, m_Edges) == 0xC8);
static_assert(offsetof(RnHull_t, m_Faces) == 0xE0);

// vphysics2.dll :: RnMesh_t (size: 192, align: 8)
struct RnMesh_t {
    Vec3 m_vMin{};                                  // +0x00
    Vec3 m_vMax{};                                  // +0x0C
    UtlVectorRaw_t<RnNode_t> m_Nodes{};             // +0x18
    UtlVectorRaw_t<void> m_Vertices{};              // +0x30 (CUtlVectorSIMDPaddedVector)
    UtlVectorRaw_t<RnTriangle_t> m_Triangles{};     // +0x48
    UtlVectorRaw_t<RnWing_t> m_Wings{};             // +0x60
    UtlVectorRaw_t<uint8_t> m_TriangleEdgeFlags{};  // +0x78
    UtlVectorRaw_t<uint8_t> m_Materials{};          // +0x90
    Vec3 m_vOrthographicAreas{};                    // +0xA8
    uint32_t m_nFlags{0};                           // +0xB4
    uint32_t m_nDebugFlags{0};                      // +0xB8
    float m_flSurfaceArea{0.0f};                    // +0xBC
};
static_assert(sizeof(RnMesh_t) == 192);
static_assert(alignof(RnMesh_t) == 8);
static_assert(offsetof(RnMesh_t, m_vMin) == 0x00);
static_assert(offsetof(RnMesh_t, m_vMax) == 0x0C);
static_assert(offsetof(RnMesh_t, m_Nodes) == 0x18);
static_assert(offsetof(RnMesh_t, m_Vertices) == 0x30);
static_assert(offsetof(RnMesh_t, m_Triangles) == 0x48);
static_assert(offsetof(RnMesh_t, m_Wings) == 0x60);
static_assert(offsetof(RnMesh_t, m_TriangleEdgeFlags) == 0x78);
static_assert(offsetof(RnMesh_t, m_Materials) == 0x90);
static_assert(offsetof(RnMesh_t, m_vOrthographicAreas) == 0xA8);
static_assert(offsetof(RnMesh_t, m_nFlags) == 0xB4);
static_assert(offsetof(RnMesh_t, m_nDebugFlags) == 0xB8);
static_assert(offsetof(RnMesh_t, m_flSurfaceArea) == 0xBC);

// vphysics2.dll :: RnShapeDesc_t (size: 24, align: 8)
struct RnShapeDesc_t {
    uint32_t m_nCollisionAttributeIndex{0}; // +0x00
    uint32_t m_nSurfacePropertyIndex{0};    // +0x04
    const char* m_UserFriendlyName{nullptr};// +0x08 (CUtlSymbolLarge)
    bool m_bUserFriendlyNameSealed{false};  // +0x10
    bool m_bUserFriendlyNameLong{false};    // +0x11
    uint8_t m_Pad12[2]{};                   // +0x12
    uint32_t m_nToolMaterialHash{0};        // +0x14
};
static_assert(sizeof(RnShapeDesc_t) == 24);
static_assert(alignof(RnShapeDesc_t) == 8);
static_assert(offsetof(RnShapeDesc_t, m_nToolMaterialHash) == 0x14);

// vphysics2.dll :: RnSphereDesc_t (size: 40, align: 8)
struct RnSphereDesc_t : RnShapeDesc_t {
    RnSphere_t m_Sphere{}; // +0x18
};
static_assert(sizeof(RnSphereDesc_t) == 40);
static_assert(offsetof(RnSphereDesc_t, m_Sphere) == 0x18);

// vphysics2.dll :: RnCapsuleDesc_t (size: 56, align: 8)
struct RnCapsuleDesc_t : RnShapeDesc_t {
    RnCapsule_t m_Capsule{}; // +0x18
    uint32_t m_Pad34{0};     // +0x34
};
static_assert(sizeof(RnCapsuleDesc_t) == 56);
static_assert(offsetof(RnCapsuleDesc_t, m_Capsule) == 0x18);

// vphysics2.dll :: RnHullDesc_t (size: 272, align: 8)
struct RnHullDesc_t : RnShapeDesc_t {
    RnHull_t m_Hull{}; // +0x18
};
static_assert(sizeof(RnHullDesc_t) == 272);
static_assert(offsetof(RnHullDesc_t, m_Hull) == 0x18);

// vphysics2.dll :: RnMeshDesc_t (size: 216, align: 8)
struct RnMeshDesc_t : RnShapeDesc_t {
    RnMesh_t m_Mesh{}; // +0x18
};
static_assert(sizeof(RnMeshDesc_t) == 216);
static_assert(offsetof(RnMeshDesc_t, m_Mesh) == 0x18);

// vphysics2.dll :: FeAxialEdgeBend_t (size: 40, align: 4)
struct FeAxialEdgeBend_t {
    float te{0.0f};            // +0x00
    float tv{0.0f};            // +0x04
    float flDist{0.0f};        // +0x08
    float flWeight[4]{};       // +0x0C
    uint16_t nNode[6]{};       // +0x1C
};
static_assert(sizeof(FeAxialEdgeBend_t) == 40);
static_assert(alignof(FeAxialEdgeBend_t) == 4);
static_assert(offsetof(FeAxialEdgeBend_t, te) == 0);
static_assert(offsetof(FeAxialEdgeBend_t, tv) == 4);
static_assert(offsetof(FeAxialEdgeBend_t, flDist) == 8);
static_assert(offsetof(FeAxialEdgeBend_t, flWeight) == 12);
static_assert(offsetof(FeAxialEdgeBend_t, nNode) == 28);

// vphysics2.dll :: FeRodConstraint_t (size: 20, align: 4)
struct FeRodConstraint_t {
    uint16_t nNode[2]{};            // +0x00
    float flMaxDist{0.0f};          // +0x04
    float flMinDist{0.0f};          // +0x08
    float flWeight0{0.0f};          // +0x0C
    float flRelaxationFactor{0.0f}; // +0x10
};
static_assert(sizeof(FeRodConstraint_t) == 20);
static_assert(offsetof(FeRodConstraint_t, flMaxDist) == 4);
static_assert(offsetof(FeRodConstraint_t, flMinDist) == 8);
static_assert(offsetof(FeRodConstraint_t, flWeight0) == 12);
static_assert(offsetof(FeRodConstraint_t, flRelaxationFactor) == 16);

// vphysics2.dll :: FeTwistConstraint_t (size: 12, align: 4)
struct FeTwistConstraint_t {
    uint16_t nNodeOrient{0};   // +0x00
    uint16_t nNodeEnd{0};      // +0x02
    float flTwistRelax{0.0f};  // +0x04
    float flSwingRelax{0.0f};  // +0x08
};
static_assert(sizeof(FeTwistConstraint_t) == 12);

// animationsystem.json / vphysics2 surface properties :: CPhysSurfacePropertiesPhysics (size: 24)
struct CPhysSurfacePropertiesPhysics {
    float m_friction{0.0f};                  // +0x00
    float m_elasticity{0.0f};                // +0x04
    float m_density{0.0f};                   // +0x08
    float m_thickness{0.0f};                 // +0x0C
    float m_softContactFrequency{0.0f};      // +0x10
    float m_softContactDampingRatio{0.0f};   // +0x14
};
static_assert(sizeof(CPhysSurfacePropertiesPhysics) == 24);

// ----------------------------------------------------------------------------
// Ray Query Types & Clean-Room Intersection Helpers
// ----------------------------------------------------------------------------

struct RayQuery_t {
    Vec3 origin{};
    Vec3 dir{};
    float tMin{0.0f};
    float tMax{std::numeric_limits<float>::infinity()};
};

struct RayHit_t {
    bool hit{false};
    float t{0.0f};
    Vec3 point{};
    Vec3 normal{};
};

// Slab-method ray vs. AABB intersection. Returns true if the ray segment
// [ray.tMin, ray.tMax] overlaps [mins, maxs].
[[nodiscard]] inline bool IntersectRayAABB(
    const RayQuery_t& ray,
    const Vec3& mins,
    const Vec3& maxs,
    float* outTMin = nullptr,
    float* outTMax = nullptr,
    float eps = 1e-8f) noexcept
{
    float tEnter = ray.tMin;
    float tExit = ray.tMax;

    const float orig[3]{ray.origin.x, ray.origin.y, ray.origin.z};
    const float dir[3]{ray.dir.x, ray.dir.y, ray.dir.z};
    const float bMin[3]{mins.x, mins.y, mins.z};
    const float bMax[3]{maxs.x, maxs.y, maxs.z};

    for (int axis = 0; axis < 3; ++axis) {
        if (std::fabs(dir[axis]) <= eps) {
            if (orig[axis] < bMin[axis] || orig[axis] > bMax[axis]) {
                return false;
            }
        } else {
            const float invD = 1.0f / dir[axis];
            float t0 = (bMin[axis] - orig[axis]) * invD;
            float t1 = (bMax[axis] - orig[axis]) * invD;
            if (t0 > t1) {
                std::swap(t0, t1);
            }
            if (t0 > tEnter) {
                tEnter = t0;
            }
            if (t1 < tExit) {
                tExit = t1;
            }
            if (tEnter > tExit) {
                return false;
            }
        }
    }

    if (outTMin != nullptr) {
        *outTMin = tEnter;
    }
    if (outTMax != nullptr) {
        *outTMax = tExit;
    }
    return true;
}

[[nodiscard]] inline bool IntersectRayAABB(
    const RayQuery_t& ray,
    const RnNode_t& node,
    float* outTMin = nullptr,
    float* outTMax = nullptr,
    float eps = 1e-8f) noexcept
{
    return IntersectRayAABB(ray, node.m_vMin, node.m_vMax, outTMin, outTMax, eps);
}

// Analytic ray vs. RnSphere_t intersection.
[[nodiscard]] inline RayHit_t IntersectRaySphere(
    const RayQuery_t& ray,
    const RnSphere_t& sphere,
    float eps = 1e-6f) noexcept
{
    RayHit_t result{};
    const float a = ray.dir.Dot(ray.dir);
    if (a <= eps || sphere.m_flRadius < 0.0f) {
        return result;
    }

    const Vec3 oc = ray.origin - sphere.m_vCenter;
    const float b = oc.Dot(ray.dir);
    const float c = oc.Dot(oc) - sphere.m_flRadius * sphere.m_flRadius;
    const float disc = b * b - a * c;
    if (disc < 0.0f) {
        return result;
    }

    const float sqrtDisc = std::sqrt(disc);
    const float invA = 1.0f / a;
    float t = (-b - sqrtDisc) * invA;
    if (t < ray.tMin || t > ray.tMax) {
        t = (-b + sqrtDisc) * invA;
        if (t < ray.tMin || t > ray.tMax) {
            return result;
        }
    }

    result.hit = true;
    result.t = t;
    result.point = ray.origin + ray.dir * t;
    result.normal = (result.point - sphere.m_vCenter).Normalized(eps);
    return result;
}

// Analytic ray vs. RnCapsule_t intersection (finite cylinder + two cap spheres).
[[nodiscard]] inline RayHit_t IntersectRayCapsule(
    const RayQuery_t& ray,
    const RnCapsule_t& capsule,
    float eps = 1e-6f) noexcept
{
    const Vec3 p0 = capsule.m_vCenter[0];
    const Vec3 p1 = capsule.m_vCenter[1];
    const float r = capsule.m_flRadius;
    const Vec3 axis = p1 - p0;
    const float axisLenSqr = axis.Dot(axis);

    if (axisLenSqr <= eps * eps) {
        return IntersectRaySphere(ray, RnSphere_t{p0, r}, eps);
    }

    RayHit_t best{};
    best.t = ray.tMax;

    auto considerHit = [&](const RayHit_t& candidate) noexcept {
        if (candidate.hit && candidate.t >= ray.tMin && candidate.t <= best.t) {
            best = candidate;
        }
    };

    // Finite open cylinder body between p0 and p1
    const Vec3 m = ray.origin - p0;
    const float md = m.Dot(axis);
    const float nd = ray.dir.Dot(axis);
    const float dd = ray.dir.Dot(ray.dir);

    const float a = axisLenSqr * dd - nd * nd;
    const float b = axisLenSqr * m.Dot(ray.dir) - nd * md;
    const float c = axisLenSqr * (m.Dot(m) - r * r) - md * md;

    if (std::fabs(a) > eps) {
        const float disc = b * b - a * c;
        if (disc >= 0.0f) {
            const float sqrtDisc = std::sqrt(disc);
            const float invA = 1.0f / a;
            const float roots[2]{(-b - sqrtDisc) * invA, (-b + sqrtDisc) * invA};
            for (float t : roots) {
                if (t < ray.tMin || t > best.t) {
                    continue;
                }
                const float s = md + t * nd;
                if (s >= 0.0f && s <= axisLenSqr) {
                    const Vec3 pt = ray.origin + ray.dir * t;
                    const Vec3 closest = p0 + axis * (s / axisLenSqr);
                    considerHit(RayHit_t{true, t, pt, (pt - closest).Normalized(eps)});
                }
            }
        }
    }

    // Hemispherical end-cap spheres at m_vCenter[0] and m_vCenter[1]
    considerHit(IntersectRaySphere(ray, RnSphere_t{p0, r}, eps));
    considerHit(IntersectRaySphere(ray, RnSphere_t{p1, r}, eps));

    return best;
}

// Möller–Trumbore ray vs. triangle intersection.
[[nodiscard]] inline RayHit_t IntersectRayTriangle(
    const RayQuery_t& ray,
    const Vec3& v0,
    const Vec3& v1,
    const Vec3& v2,
    bool backfaceCull = false,
    float eps = 1e-6f) noexcept
{
    RayHit_t result{};
    const Vec3 e1 = v1 - v0;
    const Vec3 e2 = v2 - v0;
    const Vec3 pvec = ray.dir.Cross(e2);
    const float det = e1.Dot(pvec);

    if (backfaceCull) {
        if (det <= eps) {
            return result;
        }
    } else if (std::fabs(det) <= eps) {
        return result;
    }

    const float invDet = 1.0f / det;
    const Vec3 tvec = ray.origin - v0;
    const float u = tvec.Dot(pvec) * invDet;
    if (u < 0.0f || u > 1.0f) {
        return result;
    }

    const Vec3 qvec = tvec.Cross(e1);
    const float v = ray.dir.Dot(qvec) * invDet;
    if (v < 0.0f || u + v > 1.0f) {
        return result;
    }

    const float t = e2.Dot(qvec) * invDet;
    if (t < ray.tMin || t > ray.tMax) {
        return result;
    }

    Vec3 n = e1.Cross(e2).Normalized(eps);
    if (!backfaceCull && n.Dot(ray.dir) > 0.0f) {
        n = -n;
    }

    result.hit = true;
    result.t = t;
    result.point = ray.origin + ray.dir * t;
    result.normal = n;
    return result;
}

[[nodiscard]] inline RayHit_t IntersectRayTriangle(
    const RayQuery_t& ray,
    const RnTriangle_t& tri,
    std::span<const Vec3> vertices,
    bool backfaceCull = false,
    float eps = 1e-6f) noexcept
{
    const int32_t i0 = tri.m_nIndex[0];
    const int32_t i1 = tri.m_nIndex[1];
    const int32_t i2 = tri.m_nIndex[2];
    const auto count = static_cast<int32_t>(vertices.size());
    if (i0 < 0 || i1 < 0 || i2 < 0 || i0 >= count || i1 >= count || i2 >= count) {
        return {};
    }
    return IntersectRayTriangle(ray, vertices[static_cast<size_t>(i0)], vertices[static_cast<size_t>(i1)], vertices[static_cast<size_t>(i2)], backfaceCull, eps);
}

// ----------------------------------------------------------------------------
// Convex Hull Half-Edge Topology & Plane Distance Helpers
// ----------------------------------------------------------------------------

[[nodiscard]] inline float SignedDistanceToPlane(const RnPlane_t& plane, const Vec3& point) noexcept {
    return plane.m_vNormal.Dot(point) - plane.m_flOffset;
}

[[nodiscard]] inline size_t HullSupportIndex(std::span<const Vec3> vertices, const Vec3& dir) noexcept {
    size_t bestIdx = 0;
    float bestDot = -std::numeric_limits<float>::infinity();
    for (size_t i = 0; i < vertices.size(); ++i) {
        const float d = vertices[i].Dot(dir);
        if (d > bestDot) {
            bestDot = d;
            bestIdx = i;
        }
    }
    return bestIdx;
}

[[nodiscard]] inline Vec3 HullSupportPoint(std::span<const Vec3> vertices, const Vec3& dir) noexcept {
    if (vertices.empty()) {
        return {};
    }
    return vertices[HullSupportIndex(vertices, dir)];
}

[[nodiscard]] inline float HullMaxPlaneDistance(std::span<const RnPlane_t> planes, const Vec3& point) noexcept {
    float maxDist = -std::numeric_limits<float>::infinity();
    for (const auto& plane : planes) {
        const float d = SignedDistanceToPlane(plane, point);
        if (d > maxDist) {
            maxDist = d;
        }
    }
    return maxDist;
}

// Collects ordered vertex indices around an RnFace_t by walking RnHalfEdge_t::m_nNext.
inline bool CollectFaceVertices(
    std::span<const RnHalfEdge_t> edges,
    const RnFace_t& face,
    std::vector<uint8_t>& outOriginVertices)
{
    outOriginVertices.clear();
    if (edges.empty() || face.m_nEdge >= edges.size()) {
        return false;
    }

    const uint8_t start = face.m_nEdge;
    uint8_t current = start;
    const size_t maxSteps = edges.size();
    for (size_t step = 0; step < maxSteps; ++step) {
        if (current >= edges.size()) {
            return false;
        }
        const RnHalfEdge_t& e = edges[current];
        outOriginVertices.push_back(e.m_nOrigin);
        current = e.m_nNext;
        if (current == start) {
            return true;
        }
    }
    return false;
}

// ----------------------------------------------------------------------------
// Sequential-Impulse Contact Solve & Rod Constraint Helpers
// ----------------------------------------------------------------------------

struct ContactBodyState_t {
    Vec3 position{};
    Vec3 velocity{};
    float invMass{0.0f}; // 0.0f = static / infinite mass
};

struct ContactManifold_t {
    Vec3 normal{0.0f, 0.0f, 1.0f}; // Unit normal pointing from body A toward body B
    float penetration{0.0f};       // Positive when overlapping
    float restitution{0.0f};       // Explicit parameter in [0, 1]
    float friction{0.0f};          // Explicit Coulomb friction coefficient >= 0
    float slop{0.0f};              // Explicit penetration allowance >= 0
    float baumgarteFactor{0.0f};   // Explicit positional bias factor in [0, 1]
};

struct ContactImpulseResult_t {
    float normalImpulse{0.0f};
    float tangentImpulse{0.0f};
    Vec3 appliedNormal{};
    Vec3 appliedTangent{};
};

// Solves a single two-body normal + Coulomb tangent velocity impulse along
// manifold.normal (pointing from A to B). Conserves linear momentum:
//   delta(mA * vA + mB * vB) == 0
inline ContactImpulseResult_t SolveContactImpulse(
    ContactBodyState_t& bodyA,
    ContactBodyState_t& bodyB,
    const ContactManifold_t& manifold,
    float invDt = 0.0f,
    float eps = 1e-8f) noexcept
{
    ContactImpulseResult_t out{};
    const float invMassSum = bodyA.invMass + bodyB.invMass;
    if (invMassSum <= eps) {
        return out;
    }

    const Vec3 n = manifold.normal.Normalized(eps);
    if (n.LengthSqr() <= eps) {
        return out;
    }

    const Vec3 rv = bodyB.velocity - bodyA.velocity;
    const float velAlongNormal = rv.Dot(n);

    float bias = 0.0f;
    if (manifold.baumgarteFactor > 0.0f && invDt > 0.0f && manifold.penetration > manifold.slop) {
        bias = manifold.baumgarteFactor * invDt * (manifold.penetration - manifold.slop);
    }

    const float rawNormalImpulse = (-(1.0f + manifold.restitution) * velAlongNormal + bias) / invMassSum;
    const float jn = std::max(0.0f, rawNormalImpulse);
    const Vec3 normalVec = n * jn;

    bodyA.velocity -= normalVec * bodyA.invMass;
    bodyB.velocity += normalVec * bodyB.invMass;

    out.normalImpulse = jn;
    out.appliedNormal = normalVec;

    if (manifold.friction > 0.0f && jn > 0.0f) {
        const Vec3 rvAfter = bodyB.velocity - bodyA.velocity;
        const Vec3 tangentRaw = rvAfter - n * rvAfter.Dot(n);
        const float tLen = tangentRaw.Length();
        if (tLen > eps) {
            const Vec3 t = tangentRaw * (1.0f / tLen);
            const float jtUnclamped = -rvAfter.Dot(t) / invMassSum;
            const float maxFriction = manifold.friction * jn;
            const float jt = std::clamp(jtUnclamped, -maxFriction, maxFriction);
            const Vec3 tangentVec = t * jt;

            bodyA.velocity -= tangentVec * bodyA.invMass;
            bodyB.velocity += tangentVec * bodyB.invMass;

            out.tangentImpulse = jt;
            out.appliedTangent = tangentVec;
        }
    }

    return out;
}

// Position-based rod constraint projection using the verified FeRodConstraint_t layout.
inline void SolveRodConstraint(
    Vec3& pos0,
    float invMass0,
    Vec3& pos1,
    float invMass1,
    const FeRodConstraint_t& rod,
    float eps = 1e-8f) noexcept
{
    const float wSum = invMass0 + invMass1;
    if (wSum <= eps) {
        return;
    }

    const Vec3 delta = pos1 - pos0;
    const float dist = delta.Length();
    if (dist <= eps) {
        return;
    }

    float targetDist = dist;
    if (dist > rod.flMaxDist) {
        targetDist = rod.flMaxDist;
    } else if (dist < rod.flMinDist) {
        targetDist = rod.flMinDist;
    } else {
        return;
    }

    const float error = dist - targetDist;
    const Vec3 dir = delta * (1.0f / dist);
    const float relax = (rod.flRelaxationFactor > 0.0f) ? rod.flRelaxationFactor : 1.0f;
    const float w0Ratio = (rod.flWeight0 > 0.0f) ? rod.flWeight0 : (invMass0 / wSum);
    const float w1Ratio = 1.0f - w0Ratio;

    pos0 += dir * (error * relax * w0Ratio);
    pos1 -= dir * (error * relax * w1Ratio);
}

} // namespace cs2::vphysics2::rubikon
