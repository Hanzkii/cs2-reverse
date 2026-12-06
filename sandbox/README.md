# CS2 Playable 3D Sandbox

A standalone C++20 Win32 + DirectX 11 first-person sandbox built directly on top of the reversed Source 2 physics constants (`64`-tick `15.625 ms` fixed timestep, `sv_gravity = 800`, `sv_accelerate = 5.5`, `sv_airaccelerate = 12.0`, `sv_air_max_wishspeed = 30.0`, `sv_jump_impulse = 301.993`, `sv_stepsize = 18.0`), RawInput mouse look, swept AABB collision, and raycast ballistics.

## Controls
- **Left Click**: Capture mouse / Fire raycast shot (with aim-punch recoil & 3D impact markers)
- **WASD**: Move / Air-strafe
- **Space**: Jump
- **Ctrl**: Crouch (`72u` -> `54u` height, `64u` -> `46u` eye)
- **Shift**: Walk (`0.52x` speed)
- **F1**: Toggle Noclip
- **R**: Reset position & tracers
- **Esc**: Release mouse cursor

## Build & Run
```bat
cd sandbox
build_sandbox.bat
cs2_sandbox.exe
```
Or with CMake:
```bash
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```
For a non-GUI physics & collision smoke test:
```bat
cs2_sandbox.exe --headless-test
```
