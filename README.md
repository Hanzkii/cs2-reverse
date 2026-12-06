# Counter-Strike 2 (Source 2) Reverse Engineering

[![License](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey.svg)](#)
[![C++20](https://img.shields.io/badge/standard-C%2B%2B20-blue.svg?logo=c%2B%2B)](#)
[![Documentation](https://img.shields.io/badge/docs-GitHub%20Pages-brightgreen.svg)](https://hanzkii.github.io/cs2-reverse/docs/)
[![Static API](https://img.shields.io/badge/API-Static%20JSON%20v1-blueviolet.svg)](https://hanzkii.github.io/cs2-reverse/docs/api/v1/sdk.json)

Static binary analysis, clean-room **C++20** engine reconstructions, canonical byte signatures, and interactive visualizers for Valve's **Source 2** engine in Counter-Strike 2.

- **Portal & Visualizers**: https://hanzkii.github.io/cs2-reverse/docs/
- **Static JSON API**: [docs/api/v1/sdk.json](https://hanzkii.github.io/cs2-reverse/docs/api/v1/sdk.json) ([`llms.txt`](https://hanzkii.github.io/cs2-reverse/docs/llms.txt))

---

## Progress

<!-- PROGRESS_MATRIX_START -->
```
+---------------------------------------------------------------------------------------------+
|  CS2 REVERSE ARCHITECTURAL COMPLETION MATRIX                                                |
+---------------------------------------------------------------------------------------------+
| 1. Engine Reflection & Interface Mapping     | [████████████████████] 100%                  |
| 2. Competitive Mechanics & Math Foundations  | [███████████████████░]  13,824 sig / 14 sims |
| 3. Networking, Sub-Tick & Entity Topology    | [█████████████████░░░] 262,575 sig /  8 sims |
| 4. Rendering, Audio & Panorama UI Pipelines  | [██████████████░░░░░░]      73 sig /  4 sims |
| 5. Auxiliary Subsystems (Pulse, Nav, V8)     | [████████████░░░░░░░░]      20 sig /  1 sim  |
+---------------------------------------------------------------------------------------------+
| FULL BINARY FUNCTION COVERAGE (.pdata)       | [████████████████████] 100.00%               |
+---------------------------------------------------------------------------------------------+
```

> **Note on Reversal Scope**: **504,589 canonical signatures covering 504,573 `.pdata` functions (100.00%)** across all 34 core CS2 binaries, backed by C++20 SDK & module reconstructions (70,265 lines across `game/` & `sdk/` + 32 standalone simulators). **100% Reflection** tracks full SchemaSystem tables, `CreateInterface` factories, and ConVars across all 34 DLLs.

| Architectural Subsystem | Ground-Truth Coverage | Reconstructed Inventory |
| :--- | :---: | :--- |
| **Full Binary Function Coverage** | `504,573 / 504,573` (`100.00%`) | 504,589 verified signatures, 70,265 lines of C++20 (`game/` & `sdk/`) + 32 standalone simulators |
| **Engine Reflection & Interfaces** | `100%` | 2,276 Schema classes, 15,409 field offsets, 4,802 ConVars, 4,059 `CreateInterface` tokens across 34 DLLs, 13,365 VTables |
| **Competitive Mechanics & Math** | `13,824 sigs · 14 sims` | Sub-tick UserCmds, edgebug/jumpbug physics, bullet penetration ODEs, 64-tick lag compensation rewind |
| **Networking & Sub-Tick Protocol** | `262,575 sigs · 8 sims` | Protobuf UserCmd wire codec, packet entities merge (`cl_packetentities_merge_before_decode`), tick pacing |
| **Rendering, Audio & Panorama UI** | `73 sigs · 4 sims` | 4x4 ViewMatrix projection, SOS spatial audio math, Source 2 debug draw, KV3 binary resource decompiler |
| **Auxiliary Subsystems (Pulse, Nav, V8)** | `20 sigs · 1 sim` | Pulse visual scripting chunk interpreter, NavMesh polygon geometry, VScript reflection |
<!-- PROGRESS_MATRIX_END -->

---

## Repository Layout

| Directory | Purpose |
| :--- | :--- |
| `sdk/` | Clean-room C++20 SDK headers (`cs2_sdk.hpp`, `game_bridge.hpp`, module interfaces) |
| `game/` | Modular C++20 engine reconstructions grouped by DLL (`client/`, `server/`, `input/`, `v8system/`, ...) |
| `data/` | Canonical function signatures (`function_signatures.json`), ConVars, interfaces, VTables |
| `docs/` | Architecture reports, C++20 simulators (`docs/simulators/`), and static web portal |
| `versions/` | Patch profiles (`profiles/`) and diff reports (`diffs/`) |
| `tools/` | Signature scanner (`scan_signatures.py`), patch differ (`cs2_patch_diff.py`), portal builders |

## Verification

```powershell
# Verify all registered function signatures against archived binaries
python tools/scan_signatures.py

# Regenerate documentation & portal data bundles
python tools/generate_docs_bundle.py
python tools/generate_portal_data.py
```

*Static analysis only — zero process injection, hooking, or binaries tracked in Git.*
