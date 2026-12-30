# Generated Clean-Room C++20 Schema SDK Headers

Auto-generated from `docs/api/v1/schemas/*.json` (CS2 Build `27459479`, Patch `1.42.0.2`)
by [`tools/generate_sdk_headers.py`](../../tools/generate_sdk_headers.py).

## Summary

- **Modules**: `25`
- **Classes**: `4,611` (`995` with exact `sizeof` + `offsetof`-verified `Layout` structs)
- **Enums**: `1,039` (`52` flag enums with `constexpr` bitwise operators & `has_flag`)
- **Fields**: `21,490` (`100%` typed with `kOffset_*` and `kType_*` metadata)
- **Total Module Lines**: `140,316`

## Design & Provenance

- Every class, enum, enumerator, field name, type string, byte offset, size, and alignment is emitted verbatim from the committed SchemaSystem JSON shards.
- No game logic or unverified struct sizes are guessed or invented.
- Classes whose fields are all strictly ABI-sized (primitives, pointers, same-module enums, and fixed arrays of those) include a standard-layout `Layout` struct verified with `static_assert(sizeof(Layout) == kSize)` and `static_assert(offsetof(Layout, <field>) == kOffset_<field>)`.
- All headers compile cleanly under MSVC x64 `/std:c++20 /EHsc /W4 /WX` with zero errors and zero warnings.

## Module Table

| Header | Binary | Classes | Verified Layouts | Enums | Flags | Fields | Lines |
| :--- | :--- | ---: | ---: | ---: | ---: | ---: | ---: |
| [`animationsystem.hpp`](./animationsystem.hpp) | `animationsystem.dll` | 714 | 161 | 158 | 3 | 2756 | 19175 |
| [`client.hpp`](./client.hpp) | `client.dll` | 988 | 213 | 265 | 14 | 4627 | 31312 |
| [`engine2.hpp`](./engine2.hpp) | `engine2.dll` | 67 | 19 | 5 | 0 | 122 | 1336 |
| [`host.hpp`](./host.hpp) | `host.dll` | 2 | 1 | 0 | 0 | 2 | 57 |
| [`materialsystem2.hpp`](./materialsystem2.hpp) | `materialsystem2.dll` | 15 | 6 | 8 | 0 | 90 | 646 |
| [`meshsystem.hpp`](./meshsystem.hpp) | `meshsystem.dll` | 114 | 24 | 26 | 1 | 599 | 3541 |
| [`navsystem.hpp`](./navsystem.hpp) | `navsystem.dll` | 2 | 1 | 0 | 0 | 13 | 124 |
| [`networksystem.hpp`](./networksystem.hpp) | `networksystem.dll` | 1 | 1 | 0 | 0 | 1 | 43 |
| [`panorama.hpp`](./panorama.hpp) | `panorama.dll` | 0 | 0 | 2 | 0 | 0 | 63 |
| [`particles.hpp`](./particles.hpp) | `particles.dll` | 555 | 97 | 103 | 3 | 3218 | 18637 |
| [`pulse_system.hpp`](./pulse_system.hpp) | `pulse_system.dll` | 131 | 31 | 15 | 4 | 268 | 2538 |
| [`rendersystemdx11.hpp`](./rendersystemdx11.hpp) | `rendersystemdx11.dll` | 8 | 4 | 9 | 0 | 46 | 430 |
| [`rendersystemempty.hpp`](./rendersystemempty.hpp) | `rendersystemempty.dll` | 8 | 4 | 9 | 0 | 46 | 430 |
| [`rendersystemvulkan.hpp`](./rendersystemvulkan.hpp) | `rendersystemvulkan.dll` | 8 | 4 | 9 | 0 | 46 | 430 |
| [`resourcesystem.hpp`](./resourcesystem.hpp) | `resourcesystem.dll` | 67 | 9 | 6 | 0 | 59 | 1032 |
| [`scenefilecache.hpp`](./scenefilecache.hpp) | `scenefilecache.dll` | 4 | 2 | 3 | 0 | 18 | 179 |
| [`scenesystem.hpp`](./scenesystem.hpp) | `scenesystem.dll` | 13 | 1 | 9 | 2 | 44 | 396 |
| [`schemasystem.hpp`](./schemasystem.hpp) | `schemasystem.dll` | 7 | 5 | 2 | 0 | 29 | 305 |
| [`server.hpp`](./server.hpp) | `server.dll` | 1267 | 241 | 308 | 20 | 6795 | 41639 |
| [`soundsystem.hpp`](./soundsystem.hpp) | `soundsystem.dll` | 200 | 55 | 35 | 0 | 736 | 5453 |
| [`steamaudio.hpp`](./steamaudio.hpp) | `steamaudio.dll` | 17 | 6 | 7 | 0 | 76 | 558 |
| [`vconsole2.hpp`](./vconsole2.hpp) | `vconsole2.exe` | 114 | 28 | 12 | 2 | 308 | 2469 |
| [`visbuilder.hpp`](./visbuilder.hpp) | `visbuilder.dll` | 24 | 3 | 6 | 1 | 160 | 849 |
| [`vphysics2.hpp`](./vphysics2.hpp) | `vphysics2.dll` | 231 | 72 | 31 | 1 | 1205 | 7229 |
| [`worldrenderer.hpp`](./worldrenderer.hpp) | `worldrenderer.dll` | 54 | 7 | 11 | 1 | 226 | 1445 |

## Regeneration

```powershell
python tools/generate_sdk_headers.py
```

## Compile Verification

```powershell
cl /nologo /std:c++20 /EHsc /W4 /WX /c <test_tu.cpp>
```
