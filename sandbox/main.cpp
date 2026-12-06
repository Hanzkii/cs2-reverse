// ============================================================================
// CS2 Clean-Room Playable 3D Sandbox (Win32 + RawInput + DirectX 11)
// Reuses reversed Source 2 physics constants, 64-tick loop, ViewMatrix, and
// swept AABB movement/ballistics from game/ and sdk/.
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../game/client/movement.h"
#include "../game/client/viewmatrix.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")

namespace cs2::sandbox {

using cs2::client::CPlayerMovement;
using cs2::client::QAngle;
using cs2::client::Vector3;

struct AABB {
    Vector3 min;
    Vector3 max;
    float r = 0.25f;
    float g = 0.28f;
    float b = 0.34f;
    bool isTarget = false;
};

struct Tracer {
    Vector3 start;
    Vector3 end;
    float life = 0.45f;
    bool hitTarget = false;
};

struct Vertex {
    float x, y, z;
    float nx, ny, nz;
    float r, g, b, a;
};

struct ConstantBufferData {
    float mvp[16];
    float lightDir[4];
};

static constexpr float kPi = 3.14159265358979323846f;
static constexpr float kDeg2Rad = kPi / 180.0f;
static constexpr float kPlayerHalfW = 16.0f;
static constexpr float kStandHeight = 72.0f;
static constexpr float kDuckHeight = 54.0f;
static constexpr float kStandEye = 64.0f;
static constexpr float kDuckEye = 46.0f;

// ============================================================================
// Arena Geometry (CS2 unit scale: 1 unit ~= 1 inch, 64u eye height)
// ============================================================================
std::vector<AABB> BuildArena() {
    std::vector<AABB> boxes;
    // Main floor
    boxes.push_back({{-2048.0f, -2048.0f, -64.0f}, {2048.0f, 2048.0f, 0.0f}, 0.16f, 0.18f, 0.22f, false});

    // Outer perimeter walls
    boxes.push_back({{-1024.0f, -1040.0f, 0.0f}, {1024.0f, -1024.0f, 256.0f}, 0.22f, 0.25f, 0.30f, false});
    boxes.push_back({{-1024.0f, 1024.0f, 0.0f}, {1024.0f, 1040.0f, 256.0f}, 0.22f, 0.25f, 0.30f, false});
    boxes.push_back({{-1040.0f, -1024.0f, 0.0f}, {-1024.0f, 1024.0f, 256.0f}, 0.22f, 0.25f, 0.30f, false});
    boxes.push_back({{1024.0f, -1024.0f, 0.0f}, {1040.0f, 1024.0f, 256.0f}, 0.22f, 0.25f, 0.30f, false});

    // Step-up test stairs (16u increments, sv_stepsize = 18u)
    for (int i = 0; i < 6; ++i) {
        float x0 = 180.0f + i * 48.0f;
        float h = 16.0f * (i + 1);
        boxes.push_back({{x0, -160.0f, 0.0f}, {x0 + 48.0f, -40.0f, h}, 0.34f, 0.42f, 0.52f, false});
    }

    // Jump & Crouch-Jump crates (56u standard jump, 64u crouch-jump)
    boxes.push_back({{220.0f, 140.0f, 0.0f}, {310.0f, 230.0f, 52.0f}, 0.65f, 0.48f, 0.25f, false});
    boxes.push_back({{350.0f, 140.0f, 0.0f}, {440.0f, 230.0f, 64.0f}, 0.72f, 0.38f, 0.22f, false});

    // Bhop / strafe platforms
    for (int i = 0; i < 5; ++i) {
        float x0 = -120.0f - i * 150.0f;
        float y0 = 260.0f + ((i % 2) ? 70.0f : -20.0f);
        boxes.push_back({{x0 - 48.0f, y0, 0.0f}, {x0 + 48.0f, y0 + 96.0f, 32.0f}, 0.24f, 0.55f, 0.65f, false});
    }

    // Wallbang / shooting range targets
    boxes.push_back({{560.0f, -180.0f, 0.0f}, {584.0f, -120.0f, 72.0f}, 0.85f, 0.24f, 0.24f, true});
    boxes.push_back({{640.0f, -40.0f, 0.0f}, {664.0f, 20.0f, 72.0f}, 0.85f, 0.24f, 0.24f, true});
    boxes.push_back({{720.0f, 100.0f, 0.0f}, {744.0f, 160.0f, 72.0f}, 0.85f, 0.24f, 0.24f, true});

    return boxes;
}

// ============================================================================
// Swept AABB vs World AABB Collision (Source 2 TracePlayerBBox approximation)
// ============================================================================
struct SweepResult {
    float fraction = 1.0f;
    Vector3 endPos;
    Vector3 normal{0.0f, 0.0f, 0.0f};
    bool startSolid = false;
    bool hit = false;
    bool hitTarget = false;
};

SweepResult SweepAABB(const Vector3& start, const Vector3& end, float halfW, float height, const std::vector<AABB>& world) {
    SweepResult res;
    res.endPos = end;
    Vector3 delta = end - start;

    for (const auto& box : world) {
        // Minkowski-expanded box for player AABB [(-halfW,-halfW,0) .. (+halfW,+halfW,height)]
        Vector3 bmin{box.min.x - halfW, box.min.y - halfW, box.min.z - height};
        Vector3 bmax{box.max.x + halfW, box.max.y + halfW, box.max.z};

        // Check if already overlapping at start
        if (start.x > bmin.x + 1e-4f && start.x < bmax.x - 1e-4f &&
            start.y > bmin.y + 1e-4f && start.y < bmax.y - 1e-4f &&
            start.z > bmin.z + 1e-4f && start.z < bmax.z - 1e-4f) {
            res.startSolid = true;
            res.fraction = 0.0f;
            res.endPos = start;
            return res;
        }

        float tEnter = 0.0f;
        float tExit = 1.0f;
        Vector3 enterNormal{0.0f, 0.0f, 0.0f};
        bool miss = false;

        const float sArr[3] = {start.x, start.y, start.z};
        const float dArr[3] = {delta.x, delta.y, delta.z};
        const float minArr[3] = {bmin.x, bmin.y, bmin.z};
        const float maxArr[3] = {bmax.x, bmax.y, bmax.z};

        for (int axis = 0; axis < 3; ++axis) {
            if (std::abs(dArr[axis]) < 1e-8f) {
                if (sArr[axis] <= minArr[axis] || sArr[axis] >= maxArr[axis]) {
                    miss = true;
                    break;
                }
            } else {
                float invD = 1.0f / dArr[axis];
                float t1 = (minArr[axis] - sArr[axis]) * invD;
                float t2 = (maxArr[axis] - sArr[axis]) * invD;
                float nSign = -1.0f;
                if (t1 > t2) {
                    std::swap(t1, t2);
                    nSign = 1.0f;
                }
                if (t1 > tEnter) {
                    tEnter = t1;
                    enterNormal = {0.0f, 0.0f, 0.0f};
                    if (axis == 0) enterNormal.x = nSign;
                    if (axis == 1) enterNormal.y = nSign;
                    if (axis == 2) enterNormal.z = nSign;
                }
                tExit = std::min(tExit, t2);
                if (tEnter > tExit) {
                    miss = true;
                    break;
                }
            }
        }

        if (!miss && tEnter >= 0.0f && tEnter < res.fraction && tEnter < 1.0f) {
            // Pull back slightly by epsilon to avoid sticking
            float safeT = std::max(0.0f, tEnter - 0.001f);
            res.fraction = safeT;
            res.normal = enterNormal;
            res.hit = true;
            res.hitTarget = box.isTarget;
        }
    }

    res.endPos = start + delta * res.fraction;
    return res;
}

SweepResult RaycastWorld(const Vector3& start, const Vector3& dir, float maxDist, const std::vector<AABB>& world) {
    return SweepAABB(start, start + dir * maxDist, 0.0f, 0.0f, world);
}

// ============================================================================
// Source 2 64-Tick Movement Simulation
// ============================================================================
struct PlayerState {
    Vector3 origin{0.0f, 0.0f, 4.0f};
    Vector3 velocity{0.0f, 0.0f, 0.0f};
    QAngle angles{0.0f, 0.0f, 0.0f};
    QAngle aimPunch{0.0f, 0.0f, 0.0f};
    bool onGround = false;
    bool ducking = false;
    bool noclip = false;
    uint32_t hits = 0;
    uint64_t ticks = 0;
};

static void ClipVelocity(const Vector3& in, const Vector3& normal, Vector3& out) {
    float backoff = in.Dot(normal);
    if (backoff < 0.0f) {
        out = in - normal * backoff;
    } else {
        out = in;
    }
}

static void AngleVectors(const QAngle& ang, Vector3* fwd, Vector3* right, Vector3* up) {
    float sp = std::sin(ang.pitch * kDeg2Rad), cp = std::cos(ang.pitch * kDeg2Rad);
    float sy = std::sin(ang.yaw * kDeg2Rad), cy = std::cos(ang.yaw * kDeg2Rad);
    if (fwd) *fwd = {cp * cy, cp * sy, -sp};
    if (right) *right = {sy, -cy, 0.0f};
    if (up) *up = {sp * cy, sp * sy, cp};
}

static void Accelerate(Vector3& vel, const Vector3& wishdir, float wishspeed, float accel, float dt) {
    float currentspeed = vel.Dot(wishdir);
    float addspeed = wishspeed - currentspeed;
    if (addspeed <= 0.0f) return;
    float accelspeed = accel * wishspeed * dt;
    if (accelspeed > addspeed) accelspeed = addspeed;
    vel = vel + wishdir * accelspeed;
}

static void AirAccelerate(Vector3& vel, const Vector3& wishdir, float wishspeed, float accel, float dt) {
    float wishspd = std::min(wishspeed, CPlayerMovement::SV_AIR_MAX_WISHSPEED);
    float currentspeed = vel.Dot(wishdir);
    float addspeed = wishspd - currentspeed;
    if (addspeed <= 0.0f) return;
    float accelspeed = accel * wishspeed * dt;
    if (accelspeed > addspeed) accelspeed = addspeed;
    vel = vel + wishdir * accelspeed;
}

static void TryPlayerMove(PlayerState& p, float height, const std::vector<AABB>& world, float dt) {
    float timeLeft = dt;
    Vector3 planes[4];
    int numPlanes = 0;

    for (int bump = 0; bump < 4; ++bump) {
        if (p.velocity.LengthSqr() < 1e-6f) break;
        Vector3 end = p.origin + p.velocity * timeLeft;
        SweepResult tr = SweepAABB(p.origin, end, kPlayerHalfW, height, world);
        p.origin = tr.endPos;
        if (!tr.hit) break;

        timeLeft -= timeLeft * tr.fraction;
        if (numPlanes < 4) planes[numPlanes++] = tr.normal;

        // Step-up check for low obstacles <= SV_STEPSIZE (18u)
        if (p.onGround && std::abs(tr.normal.z) < 0.1f) {
            Vector3 upStart{p.origin.x, p.origin.y, p.origin.z + CPlayerMovement::SV_STEPSIZE};
            SweepResult upTr = SweepAABB(p.origin, upStart, kPlayerHalfW, height, world);
            Vector3 fwdEnd = upTr.endPos + Vector3{p.velocity.x * timeLeft, p.velocity.y * timeLeft, 0.0f};
            SweepResult fwdTr = SweepAABB(upTr.endPos, fwdEnd, kPlayerHalfW, height, world);
            Vector3 downEnd{fwdTr.endPos.x, fwdTr.endPos.y, p.origin.z};
            SweepResult downTr = SweepAABB(fwdTr.endPos, downEnd, kPlayerHalfW, height, world);
            if (!fwdTr.startSolid && downTr.fraction < 1.0f && downTr.normal.z >= CPlayerMovement::SV_STANDABLE_NORMAL_Z &&
                (fwdTr.endPos - upTr.endPos).LengthSqr() > 1e-4f) {
                p.origin = downTr.endPos;
                continue;
            }
        }

        ClipVelocity(p.velocity, tr.normal, p.velocity);
        for (int j = 0; j < numPlanes; ++j) {
            if (p.velocity.Dot(planes[j]) < -0.01f) {
                ClipVelocity(p.velocity, planes[j], p.velocity);
            }
        }
    }
}

void StepPlayerTick(PlayerState& p, uint64_t buttons, const std::vector<AABB>& world) {
    constexpr float dt = CPlayerMovement::TICK_INTERVAL;
    ++p.ticks;

    // Decay aim punch (simple exponential damping)
    p.aimPunch.pitch *= 0.85f;
    p.aimPunch.yaw *= 0.85f;

    p.ducking = (buttons & cs2::client::IN_DUCK) != 0;
    float height = p.ducking ? kDuckHeight : kStandHeight;

    Vector3 fwd, right;
    AngleVectors({0.0f, p.angles.yaw, 0.0f}, &fwd, &right, nullptr);

    float fmove = 0.0f, smove = 0.0f;
    if (buttons & cs2::client::IN_FORWARD) fmove += 250.0f;
    if (buttons & cs2::client::IN_BACK) fmove -= 250.0f;
    if (buttons & cs2::client::IN_MOVERIGHT) smove += 250.0f;
    if (buttons & cs2::client::IN_MOVELEFT) smove -= 250.0f;

    if (p.noclip) {
        Vector3 viewFwd;
        AngleVectors(p.angles, &viewFwd, &right, nullptr);
        p.velocity = (viewFwd * fmove + right * smove) * 2.0f;
        p.origin = p.origin + p.velocity * dt;
        return;
    }

    Vector3 wishvel = fwd * fmove + right * smove;
    wishvel.z = 0.0f;
    float wishspeed = wishvel.Length();
    float maxSpd = 250.0f;
    if (p.ducking) maxSpd *= CPlayerMovement::CS_DUCK_SPEED_MULTIPLIER;
    else if (buttons & cs2::client::IN_WALK) maxSpd *= CPlayerMovement::CS_WALK_SPEED_MULTIPLIER;
    if (wishspeed > maxSpd) wishspeed = maxSpd;
    Vector3 wishdir = wishvel.Normalized();

    // Ground probe (2u downward)
    SweepResult gnd = SweepAABB(p.origin, {p.origin.x, p.origin.y, p.origin.z - 2.0f}, kPlayerHalfW, height, world);
    p.onGround = (gnd.hit && gnd.normal.z >= CPlayerMovement::SV_STANDABLE_NORMAL_Z && p.velocity.z <= 140.0f);

    if (p.onGround) {
        p.velocity.z = 0.0f;
        // Friction
        float speed = std::sqrt(p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y);
        if (speed > 0.1f) {
            float control = std::max(speed, CPlayerMovement::SV_STOPSPEED);
            float drop = control * CPlayerMovement::SV_FRICTION * dt;
            float newspeed = std::max(0.0f, speed - drop);
            float scale = newspeed / speed;
            p.velocity.x *= scale;
            p.velocity.y *= scale;
        }
        // Jump
        if (buttons & cs2::client::IN_JUMP) {
            p.velocity.z = CPlayerMovement::SV_JUMP_IMPULSE;
            p.onGround = false;
        } else {
            Accelerate(p.velocity, wishdir, wishspeed, CPlayerMovement::SV_ACCELERATE, dt);
        }
    }

    if (!p.onGround) {
        p.velocity.z -= CPlayerMovement::SV_GRAVITY * 0.5f * dt;
        AirAccelerate(p.velocity, wishdir, wishspeed, CPlayerMovement::SV_AIRACCELERATE, dt);
        TryPlayerMove(p, height, world, dt);
        p.velocity.z -= CPlayerMovement::SV_GRAVITY * 0.5f * dt;
    } else {
        TryPlayerMove(p, height, world, dt);
    }

    // Re-categorize ground
    SweepResult postGnd = SweepAABB(p.origin, {p.origin.x, p.origin.y, p.origin.z - 2.0f}, kPlayerHalfW, height, world);
    if (postGnd.hit && postGnd.normal.z >= CPlayerMovement::SV_STANDABLE_NORMAL_Z && p.velocity.z <= 0.0f) {
        p.onGround = true;
        p.velocity.z = 0.0f;
    } else {
        p.onGround = false;
    }
}

// ============================================================================
// DirectX 11 Renderer & Shader Pipeline
// ============================================================================
static const char* kShaderSrc = R"(
cbuffer FrameCB : register(b0) {
    matrix mvp;
    float4 lightDir;
};

struct VSIn {
    float3 pos : POSITION;
    float3 norm : NORMAL;
    float4 col : COLOR;
};

struct PSIn {
    float4 pos : SV_POSITION;
    float4 col : COLOR;
};

PSIn VSMain(VSIn input) {
    PSIn o;
    o.pos = mul(float4(input.pos, 1.0f), mvp);
    float ndotl = saturate(dot(normalize(input.norm), normalize(lightDir.xyz)));
    float shade = 0.35f + 0.65f * ndotl;
    o.col = float4(input.col.rgb * shade, input.col.a);
    return o;
}

float4 PSMain(PSIn input) : SV_TARGET {
    return input.col;
}
)";

static void AppendBox(std::vector<Vertex>& verts, const AABB& b) {
    const float x0 = b.min.x, y0 = b.min.y, z0 = b.min.z;
    const float x1 = b.max.x, y1 = b.max.y, z1 = b.max.z;
    const float r = b.r, g = b.g, bl = b.b;

    auto quad = [&](float ax, float ay, float az, float bx, float by, float bz,
                    float cx, float cy, float cz, float dx, float dy, float dz,
                    float nx, float ny, float nz) {
        verts.push_back({ax, ay, az, nx, ny, nz, r, g, bl, 1.0f});
        verts.push_back({bx, by, bz, nx, ny, nz, r, g, bl, 1.0f});
        verts.push_back({cx, cy, cz, nx, ny, nz, r, g, bl, 1.0f});
        verts.push_back({ax, ay, az, nx, ny, nz, r, g, bl, 1.0f});
        verts.push_back({cx, cy, cz, nx, ny, nz, r, g, bl, 1.0f});
        verts.push_back({dx, dy, dz, nx, ny, nz, r, g, bl, 1.0f});
    };

    quad(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, 0, 0, 1);  // Top
    quad(x0, y1, z0, x1, y1, z0, x1, y0, z0, x0, y0, z0, 0, 0, -1); // Bottom
    quad(x0, y0, z0, x1, y0, z0, x1, y0, z1, x0, y0, z1, 0, -1, 0); // Front
    quad(x1, y1, z0, x0, y1, z0, x0, y1, z1, x1, y1, z1, 0, 1, 0);  // Back
    quad(x0, y1, z0, x0, y0, z0, x0, y0, z1, x0, y1, z1, -1, 0, 0); // Left
    quad(x1, y0, z0, x1, y1, z0, x1, y1, z1, x1, y0, z1, 1, 0, 0);  // Right
}

// Build row-major transpose-ready MVP for HLSL `mul(float4(pos,1), mvp)`
static void BuildViewProjMatrix(const Vector3& eye, const QAngle& ang, float aspect, float fovDeg, float outM[16]) {
    Vector3 fwd, right, up;
    AngleVectors(ang, &fwd, &right, &up);
    // Source 2 camera axes: X = right, Y = up, Z = forward
    float rDotE = right.Dot(eye);
    float uDotE = up.Dot(eye);
    float fDotE = fwd.Dot(eye);

    float view[16] = {
        right.x, right.y, right.z, -rDotE,
        up.x,    up.y,    up.z,    -uDotE,
        fwd.x,   fwd.y,   fwd.z,   -fDotE,
        0.0f,    0.0f,    0.0f,     1.0f
    };

    float fovRad = fovDeg * kDeg2Rad;
    float yScale = 1.0f / std::tan(fovRad * 0.5f);
    float xScale = yScale / aspect;
    float zn = 4.0f, zf = 8192.0f;
    float q = zf / (zf - zn);

    float proj[16] = {
        xScale, 0.0f,   0.0f, 0.0f,
        0.0f,   yScale, 0.0f, 0.0f,
        0.0f,   0.0f,   q,    -zn * q,
        0.0f,   0.0f,   1.0f, 0.0f
    };

    // outM = proj * view (row-major -> uploaded directly for mul(v, mvp) if transposed)
    float m[16]{};
    for (int r = 0; r < 4; ++r) {
        for (int c = 0; c < 4; ++c) {
            float sum = 0.0f;
            for (int k = 0; k < 4; ++k) sum += proj[r * 4 + k] * view[k * 4 + c];
            m[r * 4 + c] = sum;
        }
    }
    // Transpose for HLSL default column-major matrix packing
    for (int r = 0; r < 4; ++r)
        for (int c = 0; c < 4; ++c)
            outM[c * 4 + r] = m[r * 4 + c];
}

// ============================================================================
// Win32 Application State & Window Procedure
// ============================================================================
struct AppState {
    bool mouseCaptured = false;
    bool running = true;
    int width = 1280;
    int height = 720;
    float deltaYaw = 0.0f;
    float deltaPitch = 0.0f;
    bool firePressed = false;
    bool resetPressed = false;
    bool noclipToggled = false;
};

static AppState g_app;

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_DESTROY:
        g_app.running = false;
        PostQuitMessage(0);
        return 0;
    case WM_SIZE:
        g_app.width = std::max(1, static_cast<int>(LOWORD(lParam)));
        g_app.height = std::max(1, static_cast<int>(HIWORD(lParam)));
        return 0;
    case WM_LBUTTONDOWN:
        if (!g_app.mouseCaptured) {
            g_app.mouseCaptured = true;
            ShowCursor(FALSE);
            RECT rc;
            GetClientRect(hwnd, &rc);
            POINT tl{rc.left, rc.top}, br{rc.right, rc.bottom};
            ClientToScreen(hwnd, &tl);
            ClientToScreen(hwnd, &br);
            RECT clip{tl.x, tl.y, br.x, br.y};
            ClipCursor(&clip);
        } else {
            g_app.firePressed = true;
        }
        return 0;
    case WM_KEYDOWN:
        if (wParam == VK_ESCAPE && g_app.mouseCaptured) {
            g_app.mouseCaptured = false;
            ShowCursor(TRUE);
            ClipCursor(nullptr);
        } else if (wParam == 'R') {
            g_app.resetPressed = true;
        } else if (wParam == VK_F1) {
            g_app.noclipToggled = true;
        }
        return 0;
    case WM_INPUT: {
        if (!g_app.mouseCaptured) break;
        UINT sz = sizeof(RAWINPUT);
        RAWINPUT raw{};
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lParam), RID_INPUT, &raw, &sz, sizeof(RAWINPUTHEADER)) != static_cast<UINT>(-1)) {
            if (raw.header.dwType == RIM_TYPEMOUSE) {
                constexpr float m_yaw = 0.022f;
                constexpr float sens = 2.0f;
                g_app.deltaYaw -= static_cast<float>(raw.data.mouse.lLastX) * m_yaw * sens;
                g_app.deltaPitch += static_cast<float>(raw.data.mouse.lLastY) * m_yaw * sens;
            }
        }
        return 0;
    }
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int RunHeadlessTest() {
    auto world = BuildArena();
    PlayerState p;
    // Simulate 64 ticks of forward + jump
    for (int i = 0; i < 64; ++i) {
        uint64_t btns = cs2::client::IN_FORWARD;
        if (i == 5) btns |= cs2::client::IN_JUMP;
        StepPlayerTick(p, btns, world);
    }
    Vector3 fwd;
    AngleVectors(p.angles, &fwd, nullptr, nullptr);
    SweepResult hit = RaycastWorld({0.0f, -150.0f, 36.0f}, {1.0f, 0.0f, 0.0f}, 1024.0f, world);
    std::printf("[Headless Sandbox Test] 64 ticks complete | pos=(%.2f, %.2f, %.2f) vel=(%.2f, %.2f, %.2f) targetHit=%s\n",
                p.origin.x, p.origin.y, p.origin.z, p.velocity.x, p.velocity.y, p.velocity.z,
                hit.hit ? "YES" : "NO");
    return (p.origin.x > 25.0f && hit.hit) ? 0 : 1;
}

} // namespace cs2::sandbox

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "--headless-test") == 0) {
        return cs2::sandbox::RunHeadlessTest();
    }

    using namespace cs2::sandbox;
    HINSTANCE hInst = GetModuleHandleW(nullptr);
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32515)); // IDC_CROSS
    wc.lpszClassName = L"CS2SandboxWnd";
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName,
        L"CS2 Playable Sandbox (Click to Capture Mouse | WASD + Space + Ctrl + Shift | LMB Fire | F1 Noclip | R Reset | ESC Release)",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE,
        CW_USEDEFAULT, CW_USEDEFAULT, 1280, 720, nullptr, nullptr, hInst, nullptr);

    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x02;
    rid.hwndTarget = hwnd;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));

    DXGI_SWAP_CHAIN_DESC scd{};
    scd.BufferCount = 2;
    scd.BufferDesc.Width = 1280;
    scd.BufferDesc.Height = 720;
    scd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.OutputWindow = hwnd;
    scd.SampleDesc.Count = 1;
    scd.Windowed = TRUE;
    scd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* sc = nullptr;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                             D3D11_SDK_VERSION, &scd, &sc, &dev, nullptr, &ctx))) {
        MessageBoxW(hwnd, L"Failed to initialize DirectX 11 device.", L"CS2 Sandbox", MB_ICONERROR);
        return 1;
    }

    ID3D11Texture2D* backBuf = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    sc->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&backBuf));
    dev->CreateRenderTargetView(backBuf, nullptr, &rtv);
    backBuf->Release();

    D3D11_TEXTURE2D_DESC dsd{};
    dsd.Width = 1280;
    dsd.Height = 720;
    dsd.MipLevels = 1;
    dsd.ArraySize = 1;
    dsd.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
    dsd.SampleDesc.Count = 1;
    dsd.BindFlags = D3D11_BIND_DEPTH_STENCIL;
    ID3D11Texture2D* depthTex = nullptr;
    ID3D11DepthStencilView* dsv = nullptr;
    dev->CreateTexture2D(&dsd, nullptr, &depthTex);
    dev->CreateDepthStencilView(depthTex, nullptr, &dsv);
    depthTex->Release();

    ID3DBlob* vsBlob = nullptr;
    ID3DBlob* psBlob = nullptr;
    D3DCompile(kShaderSrc, std::strlen(kShaderSrc), nullptr, nullptr, nullptr, "VSMain", "vs_5_0", 0, 0, &vsBlob, nullptr);
    D3DCompile(kShaderSrc, std::strlen(kShaderSrc), nullptr, nullptr, nullptr, "PSMain", "ps_5_0", 0, 0, &psBlob, nullptr);

    ID3D11VertexShader* vs = nullptr;
    ID3D11PixelShader* ps = nullptr;
    dev->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &vs);
    dev->CreatePixelShader(psBlob->GetBufferPointer(), psBlob->GetBufferSize(), nullptr, &ps);

    D3D11_INPUT_ELEMENT_DESC ied[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL",   0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR",    0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    ID3D11InputLayout* layout = nullptr;
    dev->CreateInputLayout(ied, 3, vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), &layout);
    vsBlob->Release();
    psBlob->Release();

    auto world = BuildArena();
    std::vector<Vertex> arenaVerts;
    for (const auto& box : world) AppendBox(arenaVerts, box);

    D3D11_BUFFER_DESC vbd{};
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.ByteWidth = static_cast<UINT>(arenaVerts.size() * sizeof(Vertex));
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA vsd{arenaVerts.data(), 0, 0};
    ID3D11Buffer* arenaVB = nullptr;
    dev->CreateBuffer(&vbd, &vsd, &arenaVB);

    D3D11_BUFFER_DESC dynDesc{};
    dynDesc.Usage = D3D11_USAGE_DYNAMIC;
    dynDesc.ByteWidth = 65536 * sizeof(Vertex);
    dynDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    dynDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    ID3D11Buffer* dynVB = nullptr;
    dev->CreateBuffer(&dynDesc, nullptr, &dynVB);

    D3D11_BUFFER_DESC cbd{};
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.ByteWidth = sizeof(ConstantBufferData);
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    ID3D11Buffer* cb = nullptr;
    dev->CreateBuffer(&cbd, nullptr, &cb);

    PlayerState player;
    std::vector<Tracer> tracers;
    auto prevTime = std::chrono::high_resolution_clock::now();
    double accumulator = 0.0;

    while (g_app.running) {
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }

        auto now = std::chrono::high_resolution_clock::now();
        double frameDt = std::chrono::duration<double>(now - prevTime).count();
        prevTime = now;
        frameDt = std::min(frameDt, 0.1);
        accumulator += frameDt;

        // Apply RawInput look deltas immediately
        player.angles.yaw += g_app.deltaYaw;
        player.angles.pitch = std::clamp(player.angles.pitch + g_app.deltaPitch, -89.0f, 89.0f);
        g_app.deltaYaw = 0.0f;
        g_app.deltaPitch = 0.0f;

        if (g_app.resetPressed) {
            player = PlayerState{};
            tracers.clear();
            g_app.resetPressed = false;
        }
        if (g_app.noclipToggled) {
            player.noclip = !player.noclip;
            g_app.noclipToggled = false;
        }

        uint64_t buttons = 0;
        if (GetAsyncKeyState('W') & 0x8000) buttons |= cs2::client::IN_FORWARD;
        if (GetAsyncKeyState('S') & 0x8000) buttons |= cs2::client::IN_BACK;
        if (GetAsyncKeyState('A') & 0x8000) buttons |= cs2::client::IN_MOVELEFT;
        if (GetAsyncKeyState('D') & 0x8000) buttons |= cs2::client::IN_MOVERIGHT;
        if (GetAsyncKeyState(VK_SPACE) & 0x8000) buttons |= cs2::client::IN_JUMP;
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) buttons |= cs2::client::IN_DUCK;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) buttons |= cs2::client::IN_WALK;

        if (g_app.firePressed) {
            g_app.firePressed = false;
            Vector3 eye = player.origin + Vector3{0.0f, 0.0f, player.ducking ? kDuckEye : kStandEye};
            QAngle shootAng{player.angles.pitch + player.aimPunch.pitch * 2.0f, player.angles.yaw + player.aimPunch.yaw * 2.0f, 0.0f};
            Vector3 dir;
            AngleVectors(shootAng, &dir, nullptr, nullptr);
            SweepResult hit = RaycastWorld(eye, dir, 4096.0f, world);
            tracers.push_back({eye + dir * 8.0f, hit.endPos, 0.5f, hit.hitTarget});
            if (hit.hitTarget) ++player.hits;
            player.aimPunch.pitch -= 1.8f;
            player.aimPunch.yaw += ((player.ticks % 2) ? 0.35f : -0.35f);
        }

        // Fixed 64-tick physics loop
        while (accumulator >= CPlayerMovement::TICK_INTERVAL) {
            StepPlayerTick(player, buttons, world);
            accumulator -= CPlayerMovement::TICK_INTERVAL;
        }

        // Update tracers
        for (auto& tr : tracers) tr.life -= static_cast<float>(frameDt);
        tracers.erase(std::remove_if(tracers.begin(), tracers.end(), [](const Tracer& t) { return t.life <= 0.0f; }), tracers.end());

        // Update title telemetry
        float speed2D = std::sqrt(player.velocity.x * player.velocity.x + player.velocity.y * player.velocity.y);
        wchar_t title[256];
        std::swprintf(title, 256,
                      L"CS2 Sandbox | 64-Tick | Speed: %.1f u/s | Pos: (%.0f, %.0f, %.0f) | %ls | Hits: %u | F1 Noclip | ESC Release",
                      speed2D, player.origin.x, player.origin.y, player.origin.z,
                      player.noclip ? L"NOCLIP" : (player.onGround ? (player.ducking ? L"GROUND+DUCK" : L"GROUND") : L"AIR"),
                      player.hits);
        SetWindowTextW(hwnd, title);

        // Render frame
        const float clearCol[4] = {0.06f, 0.08f, 0.11f, 1.0f};
        ctx->OMSetRenderTargets(1, &rtv, dsv);
        ctx->ClearRenderTargetView(rtv, clearCol);
        ctx->ClearDepthStencilView(dsv, D3D11_CLEAR_DEPTH, 1.0f, 0);

        D3D11_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(g_app.width), static_cast<float>(g_app.height), 0.0f, 1.0f};
        ctx->RSSetViewports(1, &vp);

        Vector3 eye = player.origin + Vector3{0.0f, 0.0f, player.ducking ? kDuckEye : kStandEye};
        QAngle renderAng{player.angles.pitch + player.aimPunch.pitch * 2.0f, player.angles.yaw + player.aimPunch.yaw * 2.0f, 0.0f};
        ConstantBufferData cbData{};
        BuildViewProjMatrix(eye, renderAng, static_cast<float>(g_app.width) / static_cast<float>(g_app.height), 90.0f, cbData.mvp);
        cbData.lightDir[0] = 0.4f;
        cbData.lightDir[1] = 0.5f;
        cbData.lightDir[2] = 0.8f;
        cbData.lightDir[3] = 0.0f;
        ctx->UpdateSubresource(cb, 0, nullptr, &cbData, 0, 0);

        ctx->IASetInputLayout(layout);
        ctx->VSSetShader(vs, nullptr, 0);
        ctx->PSSetShader(ps, nullptr, 0);
        ctx->VSSetConstantBuffers(0, 1, &cb);
        ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        UINT stride = sizeof(Vertex), offset = 0;
        ctx->IASetVertexBuffers(0, 1, &arenaVB, &stride, &offset);
        ctx->Draw(static_cast<UINT>(arenaVerts.size()), 0);

        // Draw bullet impact cubes & tracers
        std::vector<Vertex> dynVerts;
        for (const auto& tr : tracers) {
            float cr = tr.hitTarget ? 0.2f : 1.0f;
            float cg = tr.hitTarget ? 1.0f : 0.8f;
            float cbCol = tr.hitTarget ? 0.3f : 0.1f;
            AppendBox(dynVerts, {{tr.end.x - 3.0f, tr.end.y - 3.0f, tr.end.z - 3.0f},
                                 {tr.end.x + 3.0f, tr.end.y + 3.0f, tr.end.z + 3.0f}, cr, cg, cbCol, false});
        }
        // Small 3D crosshair marker 24u ahead of eye
        Vector3 viewDir;
        AngleVectors(renderAng, &viewDir, nullptr, nullptr);
        Vector3 ch = eye + viewDir * 24.0f;
        AppendBox(dynVerts, {{ch.x - 0.15f, ch.y - 0.15f, ch.z - 0.15f},
                             {ch.x + 0.15f, ch.y + 0.15f, ch.z + 0.15f}, 0.2f, 1.0f, 0.3f, false});

        if (!dynVerts.empty()) {
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (SUCCEEDED(ctx->Map(dynVB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
                std::memcpy(mapped.pData, dynVerts.data(), dynVerts.size() * sizeof(Vertex));
                ctx->Unmap(dynVB, 0);
                ctx->IASetVertexBuffers(0, 1, &dynVB, &stride, &offset);
                ctx->Draw(static_cast<UINT>(dynVerts.size()), 0);
            }
        }

        sc->Present(1, 0);
    }

    cb->Release();
    dynVB->Release();
    arenaVB->Release();
    layout->Release();
    ps->Release();
    vs->Release();
    dsv->Release();
    rtv->Release();
    sc->Release();
    ctx->Release();
    dev->Release();
    return 0;
}
