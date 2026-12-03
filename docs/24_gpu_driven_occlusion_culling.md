# Chapter 24: GPU-Driven Occlusion Culling & Indirect Draw Architecture

## 1. Executive Subsystem Summary

In Counter-Strike 2 (`client.dll` & `rendersystemdx11.dll`, Build `2026-11-11_26598758`), Valve introduced a high-performance **GPU-Driven Compute Occlusion Culling & Indirect Draw Pipeline**.

Traditionally, Source 2 evaluated visibility on the CPU using PVS clusters or CPU frustum bounding-box intersections. The GPU culling architecture moves instance visibility testing entirely to compute shaders on the GPU:
1. **Depth Pyramid / Hierarchical Z-Buffer (HZB) Construction (`CDepthPyramidComputeRenderer::RenderMultiPass`)**: The depth buffer from the depth prepass is iteratively downsampled into a mip chain texture (`depthpyramid.vtex`) using `materials/dev/downsample_depth_cs.vmat`.
2. **Compute Culling Shader Dispatch (`CRenderingPipelineCsgo::AddGpuCullingLayer`)**: Reads a `StructuredBuffer<MeshCullingInstance_t>`, projects instance bounding boxes into clip space, selects the appropriate HZB mip level, and tests depth occlusion against the 4-texel quad.
3. **Indirect Argument Generation**: Surviving instances have their draw parameters written directly into a GPU buffer (`RWByteAddressBuffer`) configured with `RENDER_BUFFER_UAV_DRAW_INDIRECT_ARGS` (`0x100`).
4. **Hardware Execution (`CRenderContextDx11::DrawIndexedInstancedIndirect`)**: Dispatches `ID3D11DeviceContext::DrawIndexedInstancedIndirect` (vtable slot 39 at `0x18001C760`), executing draw calls with zero CPU readback.

---

## 2. ConVar Analysis & Value Semantics

| ConVar Name | Registration VA | ConVar Object VA | Flags | Default | Category / Description |
| :--- | :--- | :--- | :--- | :--- | :--- |
| `r_csgo_gpu_culling` | `0x180123F6A` | `0x1825E4DB0` | `0x100000` (Render Thread) | `true` (1) | Main switch for GPU compute culling |
| `r_csgo_gpu_culling_camera_offset` | `0x180123FC0` | `0x1825E4DD0` | `0x2` (Hidden/Dev) | `0.0f` | Camera depth bias offset in world units |
| `r_csgo_gpu_culling_shadows` | `0x180124060` | `0x1825E4DE0` | `0x100000` (Render Thread) | `false` (0) | GPU culling for Cascaded Shadow Maps |
| `r_csgo_gpu_culling_shadows_min_cascade` | `0x180124110` | `0x1825E5190` | `0x2` (Hidden/Dev) | `1` | Minimum CSM cascade index to cull |
| `r_csgo_gpu_culling_two_pass` | `0x1801241C0` | `0x1825E4DC0` | `0x100000` (Render Thread) | `false` (0) | Two-pass occlusion culling (re-cull after prepass) |

---

## 3. Mathematical & Projection Formulas

### 3.1 Conservative Clip-Space Extent Projection
To prevent false-positive culling near screen edges or silhouette silhouettes, Valve projects the AABB extents using the absolute value matrix:
$$\text{Extent}_{\text{clip}} = \text{Extent}_x \cdot |\mathbf{M}_{0}| + \text{Extent}_y \cdot |\mathbf{M}_{1}| + \text{Extent}_z \cdot |\mathbf{M}_{2}|$$

### 3.2 HZB Mip Level Selection
Given screen-space bounding rectangle $[x_{\min}, y_{\min}, x_{\max}, y_{\max}]$ with dimensions $\Delta x, \Delta y$:
$$\text{mip} = \text{clamp}\left(\left\lceil \log_2 \left(\max(\Delta x \cdot W, \Delta y \cdot H)\right) \right\rceil, 0, \text{nMipCount} - 1\right)$$

An instance is culled if the minimum projected depth $Z_{\min}$ is behind all 4 texels of the conservative HZB mip:
$$\text{if } Z_{\min} > Z_{\text{HZB}} \implies \text{Culled (InstanceCount} = 0\text{)}$$

---

## 4. Reconstructed SDK Headers

See [game/client/gpu_culling.h](../game/client/gpu_culling.h) and [sdk/include/client/gpu_culling.hpp](../sdk/include/client/gpu_culling.hpp).

---

## Fire Environment & Constant Buffer Binding (`CFireEnvironment` / `BindFireConstantBufferCsgo`)

In `client.dll` (build `26879581`), volumetric/shader fire clusters are managed by the `CFireEnvironment` game system (`CGameSystemStaticFactory<CFireEnvironment>`, registered at `0x1800f6e10`, singleton `0x18223aa50`) and uploaded to the GPU via `BindFireConstantBufferCsgo` (`0x1811fafd0`).

### Constant Buffer Layout (`0x1690` / 5,776 Bytes)
`BindFireConstantBufferCsgo` allocates a `0x1690`-byte dynamic constant buffer from `IRenderContext` (`vtable +0x100`), populates it via `CFireEnvironment::PopulateFireConstantBuffer` (`0x180d42ff0`) under a re-entrant `CAtomicMutex` (`this + 0x1644`), unlocks (`vtable +0x108`), and binds it to shader parameter token `0xb2d2b412`:

| Offset Range | Size | Field | Description |
| :--- | :--- | :--- | :--- |
| `0x000 .. 0x140` | `320` B | `float4 m_ClusterBounds[20]` | Packed cluster centroid `(x, y, z)` and bounding radius (`maxDist + 135.0f`) |
| `0x140 .. 0x280` | `320` B | `float4 m_ClusterMeta[20]` | Packed cluster lifetime (`m_flStartTime` at `+0x0c`, `m_flEndTime` at `+0x10`, `FLT_MAX` while active) |
| `0x280 .. 0x1680` | `5,120` B | `float4 m_ClusterNodes[20][16]` | Up to 20 active fire clusters, 16 `float4` nodes (`0x100` B) per cluster |
| `0x1680 .. 0x1684` | `4` B | `int32_t m_nActiveFireCount` | Number of frustum-visible active fire clusters (`0..20`) |
| `0x1684 .. 0x1688` | `4` B | `int32_t m_nVersion` | Constant buffer format version (`2`) |
| `0x1688 .. 0x1690` | `8` B | `uint8_t _pad[8]` | 16-byte GPU constant buffer alignment padding |

### Cluster Culling (`CFireEnvironment::ComputeClusterBoundsAndCull`)
`CFireEnvironment::ComputeClusterBoundsAndCull` (`0x180d51310`) iterates `CFireEnvironment`'s 20 fixed slots (`this + 0x14 .. 0x1644`, stride `0x11c` / 284 bytes), verifies `nNodes != 0` and timestamp match (`entry->m_flTime == curtime`), computes the node centroid and max radial distance, adds a **`135.0f`** unit margin, and tests the view-relative AABB against the camera frustum (`0x181742280`).
