# Repository Rules & Invariants: cs2-reverse

## 1. Strict Privacy & Path Sanitization Guardrail
- **Absolute Local Paths Prohibited**: NEVER output, commit, or serialize absolute local system paths (such as `C:\Users\...`, local drive letters `E:\...`, or username references) into git commits, markdown documentation (`docs/*.md`), generated web files (`portal-data.js`, `docs-data.js`), or `README.md`.
- **Allowed Path Formats**:
  - In documentation links: Clean relative paths (e.g. `../simulators/foo.cpp`).
  - In configuration/setup guides: Generic environment placeholders (`<STEAM_LIBRARY>`, `<DISASSEMBLY_ROOT>`).
- **Pre-Commit Verification**: Always verify that neither `Users` nor personal local drive paths exist in modified files before committing.

## 2. Strict Binary Exclusion Guardrail (Zero Binaries in Git)
- **Prohibited Extensions & Formats**: NEVER stage, commit, or push any compiled PE executables (`*.exe`), dynamic link libraries (`*.dll`), object files (`*.obj`), static libraries (`*.lib`, `*.a`), shared objects (`*.so`, `*.dylib`), debug symbols (`*.pdb`, `*.idb`), linker artifacts (`*.exp`, `*.ilk`), raw memory/binary dumps (`*.bin`, `*.dmp`), or Ghidra project databases (`*.rep/`, `*.gpr`).
- **Version Archiving Isolation**: Raw game binaries from Counter-Strike 2 updates MUST strictly reside in local-only directories (`versions/archive/<DATE>_<BUILD_ID>/`) and be explicitly excluded via `.gitignore`.
- **Track Metadata, Never Binaries**: Only commit extracted structured metadata (`versions/profiles/` JSON schemas, cvars, interfaces) and markdown diff reports (`versions/diffs/`).
- **Pre-Commit Binary Audit**: Before every `git commit`, inspect staged files via `git diff --cached --name-only` to ensure zero binary files or prohibited extensions are staged.
- **Repository Size Invariant**: Keep the Git remote repository lightweight (< 15 MB total) consisting purely of source code, markdown documentation, simulators, Python analysis tools, and JSON telemetry profiles.

## 3. Source 2 Reverse Engineering Workflow & Skill Usage
- **Active Reference**: Consult and apply the custom `source2-sdk` skill (`.agents/skills/source2-sdk/SKILL.md`) whenever analyzing Source 2 binaries in Ghidra or writing simulators.
- **Decompilation Disambiguation**:
  - **Entity Handles**: Always treat `CEntityHandle` / `CHandle<T>` as 32-bit bitfields (Index: `handle & 0x7FFF`, Serial: `handle >> 15`).
  - **Hashed Identifiers**: Check for `CUtlStringToken` 32-bit MurmurHash2 or FNV-1a hashes for schema keys and net messages.
  - **VTable Identification**: Match stripped virtual function pointers against AlliedModders `s2sdk` virtual method table orders (`public/tier0`, `public/engine2`, `public/entity2`, `public/schemasystem`, `public/vphysics2`).
  - **SchemaSystem Reflection**: Resolve dynamic fields via `SchemaSystem_001` -> `FindTypeScopeForModule` -> `FindDeclaredClass`.

## 4. Engineering & Verification Standards
- **Static Analysis Only**: No live game process hooks, DLL injection, or dynamic memory modification.
- **Reconstructed SDK & Simulator Standards**: Pure C++20 across `sdk/`, `game/` (`game/interfaces/` and `game/shared/`), and reference simulation runners under `docs/simulators/`, compiled with MSVC x64 (`/O2 /std:c++20 /EHsc /W4`), zero third-party pip/vcpkg runtime dependencies.
- **Continuous Simulation Evolution**: As reverse engineering progresses and internal functions, math routines, or execution paths are deeper decompiled or discovered, corresponding C++ simulators under `docs/simulators/` and interactive web visualizers under `docs/js/cs2lab/` MUST be updated to incorporate the newly uncovered parameters, algorithms, and ground-truth engine logic.
- **Portal Data Sync**: Whenever `docs/*.md` are modified or added, always regenerate portal data via `python tools/generate_docs_bundle.py; python tools/generate_portal_data.py`.

## 5. Canonical Function Signatures & Game Update Protocol
- **Centralized Registry**: Every reversed internal function, math routine, or virtual execution dispatcher MUST be registered in `data/function_signatures.json` with its target binary, symbol name, baseline RVA/VA, and robust IDA/Ghidra pattern.
- **100% Uniqueness Invariant**: Every pattern MUST be verified against the baseline archive to produce exactly 1 match using `python tools/scan_signatures.py`. Ambiguous (>1) or broken (0) patterns must be extended with discriminator bytes.
- **Mandatory Game Update Protocol**: With every CS2 update:
  1. **Authoritative Update Date & Release Verification**: Always verify the official update publication date directly against https://www.counter-strike.net/news/updates before naming version directories (`<DATE>_<BUILD_ID>`), generating patch profiles, or authoring portal changelog cards. Never guess, assume, or estimate the update date from internal build clocks or local file timestamps; always use the exact calendar date Valve posted in the official release notes.
  2. **Archive Ingestion**: Move updated game binaries directly into `versions/archive/<DATE>_<BUILD_ID>/` (strictly excluded from git via `.gitignore`).
  3. **Automated Diffing & Signature Scanning**: Run `python tools/cs2_patch_diff.py` and `python tools/scan_signatures.py --update-db`. This synchronizes `current_rva`, `current_va`, `delta_bytes`, `delta_str`, and `status` across all registered entries in `data/function_signatures.json` and updates `versions/profiles/`.
  4. **Ghidra Ingestion & Progress Porting**: Import the updated binaries into Ghidra under a dedicated project version folder (`/<DATE>_<BUILD_ID>/`). Automatically port reversed function names, labels, and bookmarks from `data/function_signatures.json` (`current_va`) to the updated binaries.
  5. **Documentation & Portal Sync**: Re-run `python tools/generate_docs_bundle.py; python tools/generate_portal_data.py` to keep the live portal and static API synchronized.

## 6. Temporary Tools & Scratchpad Guardrail
- **No Temporary or Auxiliary Scripts in `tools/`**: Only canonical, documented reverse-engineering utilities that directly analyze game binaries or build project datasets may reside in `tools/`.
- **Use `temp/` for Scratchpad Operations**: Any one-off migration, cleanup, temporary scraping, or intermediate inspection scripts must be placed in `temp/` (or `tools/temp/`), which is excluded via `.gitignore`.
- **Immediate Post-Task Cleanup**: Always delete temporary scripts immediately after their execution. Never stage or commit ad-hoc exploration scripts to Git.

## 7. Parallel Subagent Delegation Policy
- **Always Delegate to Subagents When Possible**: For any non-trivial task, research track, binary investigation, multi-file reverse engineering, or verification workflow, proactively spawn specialized subagents in parallel to maximize concurrency, speed, and contextual isolation.
- **Model Selection & Quota Verification**: Because `flash` model quota can become exhausted (`RESOURCE_EXHAUSTED 429`), use **Gemini 4 Argon** (`Model: "inherit"`) for subagents. Always verify that sufficient model usage/quota remains before spawning multiple subagents, and fall back to direct execution if rate-limited.
- **Prompt Sanitization Guardrail**: When delegating reverse-engineering tasks to subagents involving game entities, combat parameters, or objective timers, agents MUST apply the `sanitized-commands` skill (`.agents/skills/sanitized-commands/SKILL.md`). Substitute sensitive game terminology with formal software architecture, 3D graphics, and computational physics nomenclature to prevent automated content moderation false positives.

## 8. Ghidra Project Persistence Guardrail
- **Mandatory Progress Saving**: Whenever labels, bookmarks, function signatures, variables, or decompiled prototypes are modified via `ghidra-mcp`, or prior to concluding any reverse-engineering task, agents MUST explicitly invoke `save_all_programs` (or `save_program`). Never leave modified binaries unsaved in the Ghidra project workspace.

## 9. Zero-Hallucination & Strict Reversing-Only Mandate
- **No Unverified or Invented Game Logic**: NEVER guess, approximate, or invent CS2 behavior, magic numbers, struct layouts, vtable indices, weapon stats, camera/viewmodel offsets, or animation/physics math. If an implementation detail is unknown, **STOP coding** and reverse it from the CS2 binaries in Ghidra (`ghidra-mcp`) or inspect the compiled VPK assets (`*.vdata_c`, `*.vmdl_c`, `*.vnmclip_c`, `*.vnmskel_c`) first.
- **Mandatory Binary Provenance**: Every function, class, struct offset, enum, and constant implemented under `game/` or `sdk/` MUST be proven to exist in CS2 binaries or compiled game data, with explicit provenance cited in code comments and responses:
  - **Binary Logic**: `<binary>.dll @ 0x<VA>` (and registered as a 100% unique pattern in `data/function_signatures.json`).
  - **Schema / Asset Data**: Exact SchemaSystem class/field (`m_*`) or VPK resource path + KV3 field name.
- **Strict Prohibition on Custom Code in `game/` & `sdk/`**:
  - Do NOT write custom gameplay, animation, rendering, physics, or UI workarounds inside `game/` or `sdk/`. Every subsystem there must be a clean-room reconstruction of verified CS2 code.
  - Any symbol, offset, or behavior not directly observed in Ghidra decompilation, memory inspection, or VPK data during the session MUST NOT be claimed or implemented.
- **Compatibility Layer Exception (Host Bridge Only)**:
  - Writing custom code is **strictly permitted only** for the thin compatibility/host layer (e.g. `sandbox/` Win32 windowing, DXGI/DX11 swapchain, D2D/UI presentation, input polling, and VPK/file I/O) that bridges verified CS2 binary definitions (`game/` and `sdk/`) to our custom engine.
  - The compatibility layer MUST NOT re-implement, override, or hardcode game rules, weapon properties, viewmodel poses, or simulation formulas—it may only marshal data into and out of the verified `game/`/`sdk/` APIs.

## 10. Browser Subagent & Tab Cleanup Guardrail
- **Reuse Before Spawning**: Prefer reusing a single active `browser` subagent via `send_message` for follow-up web checks rather than spawning multiple concurrent browser instances.
- **Close Unused Instances Promptly**: Once a browser task or verification pass is complete and no immediate follow-up on that page is expected, terminate the idle `browser` subagent via `manage_subagents(Action="kill")` so unused browser tabs/instances do not accumulate.
- **Verify Clean State**: Before concluding a multi-step session that used browser automation, call `manage_subagents(Action="list")` and kill any leftover completed `browser` subagents.



