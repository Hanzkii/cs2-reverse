import os
import sys
import json
import re
import subprocess

_native_exe = os.path.join(os.path.dirname(os.path.abspath(__file__)), "generate_docs_bundle.exe")
if __name__ == "__main__" and os.path.exists(_native_exe):
    sys.exit(subprocess.call([_native_exe] + sys.argv[1:]))

docs_dir = os.path.join(os.path.dirname(__file__), "..", "docs")
files = sorted([f for f in os.listdir(docs_dir) if f.endswith(".md")])

docs_catalog = []

metadata_map = {
    "00_tooling_and_methodology.md": {
        "id": "tooling",
        "title": "Tooling, Methodology & 34-Binary Ecosystem",
        "category": "Architecture & Tools",
        "badge": "Methodology",
        "order": 0
    },
    "01_network_framing.md": {
        "id": "network-framing",
        "title": "Network Framing & Protobuf Serialization",
        "category": "Networking",
        "badge": "Protobuf & Framing",
        "order": 1
    },
    "02_flattened_serializers.md": {
        "id": "flattened-serializers",
        "title": "Flattened Serializers & 40-Op Huffman FieldPaths",
        "category": "Networking",
        "badge": "FieldPath & Serializers",
        "order": 2
    },
    "03_subtick_usercmd_and_prediction.md": {
        "id": "subtick-prediction",
        "title": "Sub-Tick UserCmds & Multi-Slice Prediction",
        "category": "Gameplay & Physics",
        "badge": "Sub-Tick Input",
        "order": 3
    },
    "04_schemasystem_runtime_reflection.md": {
        "id": "schemasystem",
        "title": "Schema System & MurmurHash2 Type Reflection",
        "category": "Engine Core",
        "badge": "SchemaSystem Core",
        "order": 4
    },
    "05_controller_vs_pawn_architecture.md": {
        "id": "controller-pawn",
        "title": "Player Controller vs. Pawn Architecture",
        "category": "Gameplay & Entities",
        "badge": "Controller / Pawn",
        "order": 5
    },
    "06_convar_storage_and_replication.md": {
        "id": "convar-replication",
        "title": "ConVar Storage, Flags & Networked Replication",
        "category": "Engine Core",
        "badge": "ConVar Subsystem",
        "order": 6
    },
    "07_camera_and_view_matrix_pipeline.md": {
        "id": "camera-viewmatrix",
        "title": "Camera, View Matrix & Recoil Punch Pipeline",
        "category": "Rendering & Graphics",
        "badge": "Camera & Math",
        "order": 7
    },
    "08_game_events_pipeline.md": {
        "id": "game-events",
        "title": "Source 2 Game Event System & Protobuf Dispatch",
        "category": "Networking",
        "badge": "Game Events Wire",
        "order": 8
    },
    "09_skeleton_bone_hierarchy_and_animgraph.md": {
        "id": "skeleton-animgraph",
        "title": "Skeleton Bone Hierarchy, CTransform & Two-Bone IK",
        "category": "Animation & Audio",
        "badge": "Skeleton & IK",
        "order": 9
    },
    "10_vphysics2_rubikon_collision_engine.md": {
        "id": "rubikon-physics",
        "title": "Rubikon Physics Engine & Collision Detection",
        "category": "Physics & Collision",
        "badge": "Rubikon Physics",
        "order": 10
    },
    "11_volumetric_smoke_and_3d_voxel_grids.md": {
        "id": "volumetric-smoke",
        "title": "Volumetric Smoke Grenades & 3D Voxel Grid Simulation",
        "category": "Volumetric & Particles",
        "badge": "Volumetric Smoke",
        "order": 11
    },
    "12_binary_patch_diffing_and_version_archiving.md": {
        "id": "patch-diffing",
        "title": "Automated Patch Diffing & Multi-Version Archiving",
        "category": "Architecture & Tools",
        "badge": "Patch Diffing",
        "order": 12
    },
    "13_pulse_system_visual_scripting_engine.md": {
        "id": "pulse-system",
        "title": "Source 2 Pulse Node Engine & Bytecode Virtual Machine",
        "category": "Scripting & Graph Execution",
        "badge": "Pulse Scripting",
        "order": 13
    },
    "14_bullet_penetration_and_surface_physics.md": {
        "id": "bullet-penetration",
        "title": "Bullet Penetration, Wallbang Raymarching & Surface Physics",
        "category": "Weapons & Ballistics",
        "badge": "Bullet Penetration",
        "order": 14
    },
    "15_navigation_mesh_and_pathfinding.md": {
        "id": "navmesh-pathfinding",
        "title": "Navigation Mesh (CNavArea) & A* Bot Pathfinding",
        "category": "Navigation & AI",
        "badge": "NavMesh & A*",
        "order": 15
    },
    "16_weapon_inaccuracy_and_recoil_decay.md": {
        "id": "weapon-inaccuracy",
        "title": "Weapon Inaccuracy, Recoil Decay & Dual-Disk Spread RNG",
        "category": "Weapons & Ballistics",
        "badge": "Weapon Accuracy & Spread",
        "order": 16
    },
    "17_subtick_usercmd_wire_format.md": {
        "id": "subtick-wire-format",
        "title": "Sub-Tick UserCmd Protobuf Wire Serialization & Unpacking",
        "category": "Networking",
        "badge": "Sub-Tick Wire Codec",
        "order": 17
    },
    "18_lag_compensation_and_hitbox_backtracking.md": {
        "id": "lag-compensation",
        "title": "Lag Compensation & Sub-Tick Hitbox Backtracking",
        "category": "Gameplay & Physics",
        "badge": "Lag Compensation",
        "order": 18
    },
    "19_hit_registration_and_armor_damage.md": {
        "id": "hit-registration-damage",
        "title": "Hit Registration, HitGroup Multipliers & Kevlar/Helmet Damage",
        "category": "Weapons & Ballistics",
        "badge": "HitReg & Armor Math",
        "order": 19
    },
    "20_source2_reconstructed_sdk_architecture.md": {
        "id": "reconstructed-sdk-architecture",
        "title": "Reconstructed Pure C++20 SDK Architecture & Module Mapping",
        "category": "Architecture & Tools",
        "badge": "C++20 SDK",
        "order": 20
    },
    "21_panorama_ui_architecture_and_decompilation.md": {
        "id": "panorama-ui-architecture",
        "title": "Source 2 Panorama UI Architecture & Runtime Decompilation",
        "category": "Engine Core",
        "badge": "Panorama UI",
        "order": 21
    },
    "22_engine_clockdrift_and_packetentities_merge.md": {
        "id": "engine-clockdrift-packetentities-merge",
        "title": "Sub-Tick Clock Drift Sync & Packet Entities Pre-Decode Coalescer",
        "category": "Networking",
        "badge": "Sub-Tick Clock Drift",
        "order": 22
    },
    "ballistic_penetration_physics.md": {
        "id": "ballistic-penetration-physics",
        "title": "Ballistic Penetration & Kinetic Energy Dissipation",
        "category": "Weapons & Ballistics",
        "badge": "Ballistics",
        "order": 24
    },
    "inferno_combustion_physics.md": {
        "id": "inferno-combustion-physics",
        "title": "Surface Combustion Dynamics & Thermal Fire Spread",
        "category": "Physics & Collision",
        "badge": "Combustion",
        "order": 25
    },
    "kv3_resource_system.md": {
        "id": "kv3-resource-system",
        "title": "KeyValues3 (KV3) Resource System & Serialization",
        "category": "Engine Core",
        "badge": "KV3 System",
        "order": 26
    },
    "lag_compensation_rollback.md": {
        "id": "lag-compensation-rollback",
        "title": "Lag Compensation Rollback & Historical State Snapping",
        "category": "Gameplay & Physics",
        "badge": "Lag Rollback",
        "order": 27
    },
    "network_entity_delta_codec.md": {
        "id": "network-entity-delta-codec",
        "title": "Network Entity Delta Compression Codec",
        "category": "Networking",
        "badge": "Delta Codec",
        "order": 28
    },
    "net_packet_entities_pipeline.md": {
        "id": "packet-entities-merge",
        "title": "Network Packet Entities Pipeline & Delta Consolidation Architecture",
        "category": "Networking",
        "badge": "Packet Entities",
        "order": 29
    },
    "particle_system_architecture.md": {
        "id": "particle-system-architecture",
        "title": "Data-Driven Particle Architecture & Compute Operators",
        "category": "Volumetric & Particles",
        "badge": "Particle Dynamics",
        "order": 30
    },
    "rubikon_collision_physics.md": {
        "id": "rubikon-collision-physics",
        "title": "Rubikon Convex Polytope & Continuous Collision Physics",
        "category": "Physics & Collision",
        "badge": "Rubikon Polytope",
        "order": 31
    },
    "spatial_audio_acoustics.md": {
        "id": "spatial-audio-acoustics",
        "title": "Spatial Audio Acoustics & Steam Audio Propagation",
        "category": "Audio & Acoustics",
        "badge": "Spatial Audio",
        "order": 32
    },
    "subtick_wire_framing.md": {
        "id": "subtick-wire-framing",
        "title": "Sub-Tick UserCmd Wire Framing & Timing Architecture",
        "category": "Networking",
        "badge": "Wire Framing",
        "order": 33
    },
    "volumetric_smoke_voxel_grid.md": {
        "id": "volumetric-smoke-voxel-grid",
        "title": "Volumetric Smoke Voxel Grid & 3D Morton Carving",
        "category": "Volumetric & Particles",
        "badge": "Smoke Voxel",
        "order": 34
    },
    "vtable_resolution_pipeline.md": {
        "id": "vtable-resolution-pipeline",
        "title": "Virtual Table Resolution & RTTI Inspection Pipeline",
        "category": "Architecture & Tools",
        "badge": "VTable Pipeline",
        "order": 35
    },
    "weapon_spread_recoil_physics.md": {
        "id": "weapon-spread-recoil-physics",
        "title": "Weapon Spread, Recoil Springs & Accuracy Decay",
        "category": "Weapons & Ballistics",
        "badge": "Recoil & Spread",
        "order": 36
    },
    "ghidra_mcp_extensions.md": {
        "id": "ghidra-mcp-extensions",
        "title": "GhidraMCP Architecture Extensions & Source 2 Analysis Toolkit",
        "category": "Architecture & Tools",
        "badge": "Ghidra Toolkit",
        "order": 37
    },
    "29_v8system_architecture.md": {
        "id": "v8system-architecture",
        "title": "V8 JavaScript Runtime & Resource Loader (v8system.dll)",
        "category": "Engine Core",
        "badge": "V8 Scripting",
        "order": 38
    },
    "30_vconcomm_architecture.md": {
        "id": "vconcomm-architecture",
        "title": "VConsole2 Communications & Remote Telemetry (vconcomm.dll)",
        "category": "Engine Core",
        "badge": "VConComm TCP",
        "order": 39
    },
    "31_localize_architecture.md": {
        "id": "localize-architecture",
        "title": "Localization System, UTF-16LE/BOM & ICU MessageFormat (localize.dll)",
        "category": "Engine Core",
        "badge": "Localize ICU",
        "order": 40
    },
    "32_cs2_exe_architecture.md": {
        "id": "cs2-exe-architecture",
        "title": "CS2 Launcher & Module Trust Verification (cs2.exe)",
        "category": "Engine Core",
        "badge": "Launcher & Trust",
        "order": 41
    },
    "33_resourcesystem_architecture.md": {
        "id": "resourcesystem-architecture",
        "title": "Resource System, Sharded SwissTables & Async Streaming (resourcesystem.dll)",
        "category": "Engine Core",
        "badge": "ResourceSystem013",
        "order": 42
    },
    "34_vscript_architecture.md": {
        "id": "vscript-architecture",
        "title": "VScript & Embedded LuaJIT 2.x Runtime (vscript.dll)",
        "category": "Engine Core",
        "badge": "VScript / LuaJIT",
        "order": 43
    },
    "35_navsystem_architecture.md": {
        "id": "navsystem-architecture",
        "title": "Navigation System, CNavMesh & A* Solver (navsystem.dll)",
        "category": "Navigation & AI",
        "badge": "NavSystem_001",
        "order": 44
    },
    "36_scenefilecache_architecture.md": {
        "id": "scenefilecache-architecture",
        "title": "Scene File Cache & Choreography (.vcd_c) Pipeline (scenefilecache.dll)",
        "category": "Animation & Audio",
        "badge": "SceneFileCache002",
        "order": 45
    },
    "37_host_architecture.md": {
        "id": "host-architecture",
        "title": "Host Scheduling & Engine Handoff Bridge (host.dll)",
        "category": "Engine Core",
        "badge": "Host001",
        "order": 46
    },
    "38_materialsystem2_architecture.md": {
        "id": "materialsystem2-architecture",
        "title": "Material System 2, .vmat_c & HDR Tonemapping (materialsystem2.dll)",
        "category": "Rendering & Graphics",
        "badge": "VMaterialSystem2_001",
        "order": 47
    },
    "39_meshsystem_architecture.md": {
        "id": "meshsystem-architecture",
        "title": "Mesh System, Vertex Streaming & Morph Targets (meshsystem.dll)",
        "category": "Rendering & Graphics",
        "badge": "MeshSystem001",
        "order": 48
    },
    "40_filesystem_stdio_architecture.md": {
        "id": "filesystem-stdio-architecture",
        "title": "Virtual File System & VPK Mounts (filesystem_stdio.dll)",
        "category": "Engine Core",
        "badge": "VFileSystem017",
        "order": 49
    },
    "41_worldrenderer_architecture.md": {
        "id": "worldrenderer-architecture",
        "title": "World Renderer, PVS Culling & Batching (worldrenderer.dll)",
        "category": "Rendering & Graphics",
        "badge": "WorldRenderer001",
        "order": 50
    },
    "42_matchmaking_architecture.md": {
        "id": "matchmaking-architecture",
        "title": "Matchmaking & Lobby Reservation Framework (matchmaking.dll)",
        "category": "Networking",
        "badge": "Matchmaking001",
        "order": 51
    },
    "43_pulse_system_architecture.md": {
        "id": "pulse-system-architecture",
        "title": "Pulse Visual Scripting & Bytecode VM (pulse_system.dll)",
        "category": "Engine Core",
        "badge": "IPulseSystem_001",
        "order": 52
    },
    "44_rendersystemdx11_architecture.md": {
        "id": "rendersystemdx11-architecture",
        "title": "DirectX 11 Render System, FSR2 & NGX (rendersystemdx11.dll)",
        "category": "Rendering & Graphics",
        "badge": "RenderDeviceMgr001",
        "order": 53
    },
    "45_panorama_text_pango_architecture.md": {
        "id": "panorama-text-pango-architecture",
        "title": "Panorama Text Layout & Pango Shaping (panorama_text_pango.dll)",
        "category": "Panorama UI",
        "badge": "PanoramaTextServices001",
        "order": 54
    },
    "46_networksystem_architecture.md": {
        "id": "networksystem-architecture",
        "title": "Network System & Wire Codec Architecture (networksystem.dll)",
        "category": "Networking",
        "badge": "NetworkSystemVersion001",
        "order": 55
    },
    "47_steamaudio_architecture.md": {
        "id": "steamaudio-architecture",
        "title": "Steam Audio Spatial Acoustics & Occlusion (steamaudio.dll)",
        "category": "Audio & Acoustics",
        "badge": "SteamAudio001",
        "order": 56
    },
    "48_panoramauiclient_architecture.md": {
        "id": "panoramauiclient-architecture",
        "title": "Panorama UI Client Bridge & HUD Routing (panoramauiclient.dll)",
        "category": "Panorama UI",
        "badge": "PanoramaUIEngine001",
        "order": 57
    },
    "49_rendersystemvulkan_architecture.md": {
        "id": "rendersystemvulkan-architecture",
        "title": "Vulkan Render System, FSR2 & NGX (rendersystemvulkan.dll)",
        "category": "Rendering & Graphics",
        "badge": "RenderDeviceMgr001",
        "order": 58
    },
    "50_tier0_architecture.md": {
        "id": "tier0-architecture",
        "title": "Tier0 Core Runtime & Memory Foundation (tier0.dll)",
        "category": "Engine Core",
        "badge": "Tier0 / IMemAlloc",
        "order": 59
    },
    "51_steamnetworkingsockets_architecture.md": {
        "id": "steamnetworkingsockets-architecture",
        "title": "SteamNetworkingSockets & SDR Transport (steamnetworkingsockets.dll)",
        "category": "Networking",
        "badge": "SteamNetworkingSockets_LibV12",
        "order": 60
    },
    "52_particles_architecture.md": {
        "id": "particles-architecture",
        "title": "Particle System & Volumetric Simulation (particles.dll)",
        "category": "Volumetric & Particles",
        "badge": "ParticleSystemMgr003",
        "order": 61
    },
    "53_vphysics2_architecture.md": {
        "id": "vphysics2-architecture",
        "title": "VPhysics2 & Rubikon Collision Engine (vphysics2.dll)",
        "category": "Physics & Collision",
        "badge": "VPhysics2_Interface_001",
        "order": 62
    },
    "54_soundsystem_architecture.md": {
        "id": "soundsystem-architecture",
        "title": "Sound System & Opus Voice Mixer (soundsystem.dll)",
        "category": "Audio & Acoustics",
        "badge": "SoundSystem001",
        "order": 63
    },
    "55_panorama_architecture.md": {
        "id": "panorama-architecture",
        "title": "Panorama UI Core Runtime & DOM Engine (panorama.dll)",
        "category": "Panorama UI",
        "badge": "PanoramaUIEngine001",
        "order": 64
    },
    "56_scenesystem_architecture.md": {
        "id": "scenesystem-architecture",
        "title": "Scene System & Render Pass Orchestration (scenesystem.dll)",
        "category": "Rendering & Graphics",
        "badge": "SceneSystem_002",
        "order": 65
    },
    "57_engine2_architecture.md": {
        "id": "engine2-architecture",
        "title": "Engine2 Master Executive & Tick Loop (engine2.dll)",
        "category": "Engine Core",
        "badge": "Source2Main",
        "order": 66
    },
    "58_animationsystem_architecture.md": {
        "id": "animationsystem-architecture",
        "title": "Animation System & AnimGraph 2 Runtime (animationsystem.dll)",
        "category": "Animation & Audio",
        "badge": "AnimationSystem_001",
        "order": 67
    },
    "59_server_architecture.md": {
        "id": "server-architecture",
        "title": "Authoritative Server Simulation (server.dll)",
        "category": "Gameplay & Entities",
        "badge": "Source2Server001",
        "order": 68
    },
    "60_client_architecture.md": {
        "id": "client-architecture",
        "title": "Client Prediction & Rendering (client.dll)",
        "category": "Gameplay & Entities",
        "badge": "Source2Client002",
        "order": 69
    },
    "21_navmesh_astar_pathfinding.md": {
        "id": "navmesh-astar-pathfinding",
        "title": "NavMesh A* Pathfinding & Vertical Climb Heuristics",
        "category": "Navigation & AI",
        "badge": "NavMesh A*",
        "order": 70
    },
    "22_timed_objective_and_radial_attenuation.md": {
        "id": "timed-objective-radial-attenuation",
        "title": "Timed Objective Mechanics & Radial Blast Attenuation",
        "category": "Gameplay & Physics",
        "badge": "Objective Physics",
        "order": 71
    },
    "23_client_damage_prediction_scope_guard.md": {
        "id": "client-damage-prediction-scope-guard",
        "title": "Client Damage Prediction & Scope Guard Pipeline",
        "category": "Gameplay & Physics",
        "badge": "Damage Prediction",
        "order": 72
    },
    "23_server_parallel_snapshots.md": {
        "id": "server-parallel-snapshots",
        "title": "Authoritative Server Parallel Snapshot Generation",
        "category": "Networking",
        "badge": "Parallel Snapshots",
        "order": 73
    },
    "24_gpu_driven_occlusion_culling.md": {
        "id": "gpu-driven-occlusion-culling",
        "title": "GPU-Driven Hi-Z Depth Pyramid & Occlusion Culling",
        "category": "Rendering & Graphics",
        "badge": "GPU Occlusion",
        "order": 74
    },
    "25_entity_and_pawn_architecture.md": {
        "id": "entity-and-pawn-architecture",
        "title": "Entity Hierarchy, Scene Nodes & Pawn Architecture",
        "category": "Gameplay & Entities",
        "badge": "Entity & Pawn",
        "order": 75
    },
    "26_shadow_atlas_and_light_binner.md": {
        "id": "shadow-atlas-and-light-binner",
        "title": "Shadow Atlas Allocation & Clustered Light Binner",
        "category": "Rendering & Graphics",
        "badge": "Shadow Atlas",
        "order": 76
    },
    "27_client_scene_camera_weapon_services.md": {
        "id": "client-scene-camera-weapon-services",
        "title": "Client Scene, Camera & Weapon Services Deep-Dive",
        "category": "Gameplay & Entities",
        "badge": "Client Services",
        "order": 77
    },
    "inputsystem_architecture.md": {
        "id": "inputsystem-architecture",
        "title": "Raw Input & Sub-Tick Timestamping (inputsystem.dll)",
        "category": "Input & Transport",
        "badge": "InputSystemVersion001",
        "order": 78
    },
    "61_bugreporter_filequeue_architecture.md": {
        "id": "bugreporter-filequeue-architecture",
        "title": "BugReporter File Queue (bugreporter_filequeue.dll)",
        "category": "Engine Core",
        "badge": "BugReporter005",
        "order": 79
    },
    "62_valve_wmf_architecture.md": {
        "id": "valve-wmf-architecture",
        "title": "Valve Windows Media Foundation (valve_wmf.dll)",
        "category": "Animation & Audio",
        "badge": "WMF Decoder",
        "order": 80
    },
    "63_valve_avi_architecture.md": {
        "id": "valve-avi-architecture",
        "title": "Valve AVI Recorder (valve_avi.dll)",
        "category": "Animation & Audio",
        "badge": "AVI Capture",
        "order": 81
    },
    "64_imemanager_architecture.md": {
        "id": "imemanager-architecture",
        "title": "IME Input Method Manager (imemanager.dll)",
        "category": "Panorama UI",
        "badge": "IME / TSF",
        "order": 82
    },
    "65_helpsystem_architecture.md": {
        "id": "helpsystem-architecture",
        "title": "In-Game Help & Tutorial System (helpsystem.dll)",
        "category": "Gameplay & Entities",
        "badge": "HelpSystem",
        "order": 83
    },
    "66_vfx_dx11_architecture.md": {
        "id": "vfx-dx11-architecture",
        "title": "VFX DX11 Shader Compiler Bridge (vfx_dx11.dll)",
        "category": "Rendering & Graphics",
        "badge": "VFX_DLL_001",
        "order": 84
    },
    "67_propertyeditor_architecture.md": {
        "id": "propertyeditor-architecture",
        "title": "Schema & KV3 Property Editor (propertyeditor.dll)",
        "category": "Panorama UI",
        "badge": "PropertyEditor",
        "order": 85
    },
    "68_rendersystemempty_architecture.md": {
        "id": "rendersystemempty-architecture",
        "title": "Headless Null Render System (rendersystemempty.dll)",
        "category": "Rendering & Graphics",
        "badge": "RenderDeviceMgr001",
        "order": 86
    },
    "69_visbuilder_architecture.md": {
        "id": "visbuilder-architecture",
        "title": "Visibility Cluster & PVS Builder (visbuilder.dll)",
        "category": "Rendering & Graphics",
        "badge": "PVS / Vis",
        "order": 87
    },
    "70_video64_architecture.md": {
        "id": "video64-architecture",
        "title": "Video64 Media Playback & Transcoding (video64.dll)",
        "category": "Animation & Audio",
        "badge": "Video64",
        "order": 88
    },
    "71_vconsole2_architecture.md": {
        "id": "vconsole2-architecture",
        "title": "VConsole2 Remote Developer Console (vconsole2.exe)",
        "category": "Engine Core",
        "badge": "VConsole2",
        "order": 89
    }
}

for fname in files:
    fpath = os.path.join(docs_dir, fname)
    with open(fpath, "r", encoding="utf-8") as f:
        content = f.read()

    meta = metadata_map.get(fname)
    if not meta:
        # Robust dynamic extraction if new doc added
        doc_id = re.sub(r'^\d+_', '', fname.replace(".md", "")).replace("_", "-")
        # Extract title from first H1
        first_h1 = None
        for line in content.splitlines():
            line_str = line.strip()
            if line_str.startswith("# "):
                first_h1 = re.sub(r'^#\s+', '', line_str).strip()
                break
        doc_title = first_h1 if first_h1 else fname.replace(".md", "").replace("_", " ").title()
        
        # Extract numeric prefix if present
        m = re.match(r'^(\d+)_', fname)
        doc_order = int(m.group(1)) if m else 50
        
        meta = {
            "id": doc_id,
            "title": doc_title,
            "category": "Architecture & Tools",
            "badge": "Architecture Spec",
            "order": doc_order
        }

    docs_catalog.append({
        "filename": fname,
        "id": meta["id"],
        "title": meta["title"],
        "category": meta["category"],
        "badge": meta["badge"],
        "order": meta["order"],
        "markdown": content
    })

docs_catalog.sort(key=lambda x: x["order"])

output_path = os.path.join(docs_dir, "docs-data.js")
with open(output_path, "w", encoding="utf-8") as f:
    f.write("// Auto-generated by tools/generate_docs_bundle.py\n")
    f.write("window.CS2_DOCS_BUNDLE = ")
    json.dump(docs_catalog, f, indent=2, ensure_ascii=False)
    f.write(";\n")

print(f"Bundled {len(docs_catalog)} documentation files into {output_path}")
