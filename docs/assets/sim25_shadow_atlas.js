//===========================================================================//
// Valve Source 2 Engine - Clean-Room Interactive 3D Lab Provider (Sim 25)
// Subsystem: CShadowAtlas Tile Cache, 2D Rect Packing & Swap-With-Last LRU
// Target Binary: scenesystem.dll (CShadowAtlas::AllocateTile / EvictOldestLru)
//===========================================================================//

(function (global) {
  'use strict';

  const kMinShadowTileSize = 32; // 0x20 px minimum

  function clamp(val, minVal, maxVal) {
    return Math.max(minVal, Math.min(maxVal, val));
  }

  function nextPowerOf2(val) {
    let p = 1;
    while (p < val) {
      p <<= 1;
    }
    return p;
  }

  function alignUp(val, align) {
    if (val <= 0 || align <= 1) return Math.max(1, align);
    if ((align & (align - 1)) === 0) {
      return (val + align - 1) & ~(align - 1);
    }
    const rem = (val + align - 1) % align;
    return (val + align - 1) - rem;
  }

  function rectsOverlap(a, bx, by, bw, bh) {
    return !(
      bx + bw <= a.x ||
      a.x + a.w <= bx ||
      by + bh <= a.y ||
      a.y + a.h <= by
    );
  }

  /**
   * Clean-room JS implementation of Source 2 scenesystem.dll CShadowAtlas
   */
  class CShadowAtlas {
    constructor(atlasWidth = 2048, atlasHeight = 2048, maxTileSize = 1024, alignment = 32) {
      this.atlasWidth = atlasWidth;
      this.atlasHeight = atlasHeight;
      this.maxTileWidth = maxTileSize;
      this.maxTileHeight = maxTileSize;
      this.alignment = alignment;

      this.currentFrame = 1;
      this.failedThisFrame = 0;
      this.freedLruThisFrame = 0;
      this.cacheHitsThisFrame = 0;
      this.newlyPackedThisFrame = 0;
      this.nextHandle = 1;

      /** @type {Array<{key: Object, rect: Object, lastUsedFrame: number, hitCount: number, staleReplaced: boolean, status: string}>} */
      this.entries = [];
    }

    reset(atlasWidth, atlasHeight, maxTileSize, alignment = 32) {
      this.atlasWidth = atlasWidth;
      this.atlasHeight = atlasHeight;
      this.maxTileWidth = maxTileSize;
      this.maxTileHeight = maxTileSize;
      this.alignment = alignment;
      this.currentFrame = 1;
      this.failedThisFrame = 0;
      this.freedLruThisFrame = 0;
      this.cacheHitsThisFrame = 0;
      this.newlyPackedThisFrame = 0;
      this.nextHandle = 1;
      this.entries = [];
    }

    beginFrame() {
      this.currentFrame += 1;
      this.failedThisFrame = 0;
      this.freedLruThisFrame = 0;
      this.cacheHitsThisFrame = 0;
      this.newlyPackedThisFrame = 0;
    }

    tryPackRect(w, h) {
      if (w > this.atlasWidth || h > this.atlasHeight) {
        return null;
      }
      const step = Math.max(this.alignment, kMinShadowTileSize);

      for (let y = 0; y + h <= this.atlasHeight; y += step) {
        for (let x = 0; x + w <= this.atlasWidth; x += step) {
          let collides = false;
          for (let i = 0; i < this.entries.length; i++) {
            if (rectsOverlap(this.entries[i].rect, x, y, w, h)) {
              collides = true;
              break;
            }
          }
          if (!collides) {
            return {
              handle: this.nextHandle++,
              x,
              y,
              w,
              h
            };
          }
        }
      }
      return null;
    }

    evictOldestLru() {
      let bestIdx = -1;
      let oldestFrame = this.currentFrame;
      for (let i = 0; i < this.entries.length; i++) {
        if (this.entries[i].lastUsedFrame < oldestFrame) {
          oldestFrame = this.entries[i].lastUsedFrame;
          bestIdx = i;
        }
      }
      if (bestIdx < 0) {
        return false;
      }
      // Swap-with-last eviction matching scenesystem.dll
      const lastIdx = this.entries.length - 1;
      if (bestIdx !== lastIdx) {
        this.entries[bestIdx] = this.entries[lastIdx];
      }
      this.entries.pop();
      this.freedLruThisFrame += 1;
      return true;
    }

    packOrEvictTile(width, height) {
      const powW = nextPowerOf2(width);
      const powH = nextPowerOf2(height);
      const alignedW = alignUp(powW, this.alignment);
      const alignedH = alignUp(powH, this.alignment);

      const maxAttempts = this.entries.length + 1;
      let evictedDuringPack = false;
      for (let attempt = 0; attempt < maxAttempts; attempt++) {
        const rect = this.tryPackRect(alignedW, alignedH);
        if (rect) {
          return { rect, evictedDuringPack };
        }
        if (!this.evictOldestLru()) {
          break;
        }
        evictedDuringPack = true;
      }
      return { rect: null, evictedDuringPack };
    }

    allocateTile(key, reqWidth, reqHeight) {
      let staleSameLight = false;

      if (key.lightId !== 0) {
        for (let i = 0; i < this.entries.length; i++) {
          const entry = this.entries[i];
          if (
            entry.key.lightId === key.lightId &&
            entry.key.boundsHashLo === key.boundsHashLo &&
            entry.key.boundsHashHi === key.boundsHashHi &&
            entry.key.cascadeIndex === key.cascadeIndex
          ) {
            const reusedSameFrame = entry.lastUsedFrame === this.currentFrame;
            entry.lastUsedFrame = this.currentFrame;
            entry.hitCount += 1;
            entry.status = 'hit';
            this.cacheHitsThisFrame += 1;
            return {
              ok: true,
              rect: entry.rect,
              reusedSameFrame,
              status: 'hit'
            };
          }
          if (
            entry.key.lightId === key.lightId &&
            entry.key.cascadeIndex === key.cascadeIndex
          ) {
            staleSameLight = true;
          }
        }
      }

      const w = clamp(reqWidth, kMinShadowTileSize, this.maxTileWidth);
      const h = clamp(reqHeight, kMinShadowTileSize, this.maxTileHeight);

      const { rect, evictedDuringPack } = this.packOrEvictTile(w, h);
      if (!rect) {
        this.failedThisFrame += 1;
        return {
          ok: false,
          rect: { handle: 0, x: 0, y: 0, w, h },
          reusedSameFrame: false,
          status: 'failed'
        };
      }

      const status = (evictedDuringPack || staleSameLight) ? 'evicted' : 'new';
      this.newlyPackedThisFrame += 1;

      this.entries.push({
        key: {
          lightId: key.lightId,
          boundsHashLo: key.boundsHashLo,
          boundsHashHi: key.boundsHashHi,
          cascadeIndex: key.cascadeIndex
        },
        rect,
        lastUsedFrame: this.currentFrame,
        hitCount: 1,
        staleReplaced: staleSameLight,
        status
      });

      return {
        ok: true,
        rect,
        reusedSameFrame: false,
        status
      };
    }
  }

  const STATUS_COLORS = {
    hit: 0x10b981,     // Emerald
    new: 0x06b6d4,     // Cyan
    evicted: 0xf59e0b, // Amber
    failed: 0xef4444   // Red
  };

  class Sim25ShadowAtlasProvider {
    constructor(viewport, audioEngine, playback) {
      this.viewport = viewport;
      this.audio = audioEngine;
      this.playback = playback;

      // Simulation parameters
      this.atlasSize = 2048;
      this.activeLightCount = 10;
      this.defaultTileSize = 256;
      this.animateThrashing = true;

      this.boardWorldSize = 200;
      this.boardZ = 12;

      this.atlas = new CShadowAtlas(
        this.atlasSize,
        this.atlasSize,
        Math.min(1024, this.atlasSize >> 1),
        32
      );

      this.sceneGroup = null;
      this.dynamicGroup = null;
      this.boardGroup = null;
      this.gridOverlay = null;
      this.paramsContainer = null;

      this._lastTickTime = -1;
      this._thrashPhase = 0;
      this._lastFrameResults = [];
      this._lastFailedRequests = [];
    }

    mount(paramsContainer) {
      this.paramsContainer = typeof paramsContainer === 'string'
        ? document.querySelector(paramsContainer)
        : paramsContainer;

      const scene = this.viewport.getScene();
      this.sceneGroup = new THREE.Group();
      this.sceneGroup.name = 'Sim25_ShadowAtlas_Scene';

      // Ground reference grid (Z-up, XY plane)
      const groundGrid = new THREE.GridHelper(280, 28, 0x0ea5e9, 0x1e293b);
      groundGrid.rotation.x = Math.PI / 2;
      groundGrid.position.set(0, 0, 0);
      this.sceneGroup.add(groundGrid);

      // Elevated 3D GPU texture atlas board
      this.boardGroup = new THREE.Group();
      this._buildAtlasBoard();
      this.sceneGroup.add(this.boardGroup);

      // Dynamic group for allocated tiles, floating light frustums, and rays
      this.dynamicGroup = new THREE.Group();
      this.sceneGroup.add(this.dynamicGroup);

      if (scene) {
        scene.add(this.sceneGroup);
      }

      // Position camera for an isometric 3D overview of the board + floating lights
      if (this.viewport && typeof this.viewport.getCamera === 'function') {
        const camera = this.viewport.getCamera();
        if (camera) {
          camera.position.set(-165, -210, 155);
          if (typeof this.viewport.getControls === 'function' && this.viewport.getControls()) {
            const controls = this.viewport.getControls();
            controls.target.set(0, 0, 42);
            controls.update();
          } else {
            camera.lookAt(0, 0, 42);
          }
        }
      }

      this._buildParamsUI();
      this._stepSimulation(0, 0);
    }

    _buildAtlasBoard() {
      if (!this.boardGroup) return;
      this._disposeGroupChildren(this.boardGroup);

      const S = this.boardWorldSize;
      // Dark slate slab
      const slabGeo = new THREE.BoxGeometry(S + 8, S + 8, 6);
      const slabMat = new THREE.MeshStandardMaterial({
        color: 0x0f172a,
        roughness: 0.75,
        metalness: 0.25
      });
      const slab = new THREE.Mesh(slabGeo, slabMat);
      slab.position.set(0, 0, this.boardZ - 3);
      this.boardGroup.add(slab);

      // Glowing border frame
      const edgesGeo = new THREE.EdgesGeometry(new THREE.BoxGeometry(S + 8.4, S + 8.4, 6.2));
      const edgesMat = new THREE.LineBasicMaterial({ color: 0x38bdf8, transparent: true, opacity: 0.65 });
      const border = new THREE.LineSegments(edgesGeo, edgesMat);
      border.position.set(0, 0, this.boardZ - 3);
      this.boardGroup.add(border);

      // Atlas surface grid lines scaled to tile granularity
      const divisions = Math.min(32, Math.max(4, Math.floor(this.atlasSize / 128)));
      const grid = new THREE.GridHelper(S, divisions, 0x334155, 0x1e293b);
      grid.rotation.x = Math.PI / 2;
      grid.position.set(0, 0, this.boardZ + 0.15);
      this.boardGroup.add(grid);
    }

    _resetAtlas() {
      const maxTile = Math.min(1024, this.atlasSize >> 1);
      this.atlas.reset(this.atlasSize, this.atlasSize, maxTile, 32);
      this._thrashPhase = 0;
      this._buildAtlasBoard();
    }

    _stepSimulation(time, frame) {
      this.atlas.beginFrame();

      const count = this.activeLightCount;
      const baseTile = this.defaultTileSize;
      const results = [];
      const failedRequests = [];

      // Deterministic set of lights; when thrashing is enabled, cycle extra lights
      // and mutate bounds hashes periodically to force cache misses & LRU evictions.
      const thrashStep = this.animateThrashing ? Math.floor((time || 0) * 1.8) + Math.floor((frame || 0) / 18) : 0;

      for (let i = 0; i < count; i++) {
        let lightId = 0x1000 + i + 1;
        let boundsHashLo = 0xA000 + (i * 0x111);
        let boundsHashHi = 0xB000 + (i * 0x222);

        if (this.animateThrashing && i >= Math.max(1, count - 4)) {
          // Rotating transient light IDs to fill atlas and trigger swap-with-last LRU eviction
          const slotOffset = (thrashStep + i) % 12;
          lightId = 0x2000 + slotOffset + i * 16;
          boundsHashLo = 0xC000 + slotOffset * 0x77;
        } else if (this.animateThrashing && (i % 5 === 0) && (thrashStep % 4 === 0)) {
          // Occasional bounds invalidation on an existing light
          boundsHashLo ^= (thrashStep & 0xFF);
        }

        // Vary tile sizes slightly around defaultTileSize for visual packing realism
        const reqSize = (i % 4 === 0 && baseTile >= 128) ? (baseTile >> 1) : baseTile;
        const key = {
          lightId,
          boundsHashLo,
          boundsHashHi,
          cascadeIndex: i % 4
        };

        const res = this.atlas.allocateTile(key, reqSize, reqSize);
        const lightAngle = (i / Math.max(1, count)) * Math.PI * 2 + (time || 0) * 0.25;
        const orbitR = 52 + (i % 3) * 22;
        const lightPos = {
          x: Math.cos(lightAngle) * orbitR,
          y: Math.sin(lightAngle) * orbitR,
          z: 86 + (i % 4) * 10 + Math.sin((time || 0) * 1.5 + i) * 4
        };

        const item = {
          index: i,
          lightId,
          lightPos,
          rect: res.rect,
          ok: res.ok,
          status: res.status
        };
        results.push(item);
        if (!res.ok) {
          failedRequests.push(item);
        }
      }

      this._lastFrameResults = results;
      this._lastFailedRequests = failedRequests;
      this._rebuildDynamicVisuals();
    }

    _atlasToWorld(ax, ay, aw, ah) {
      const S = this.boardWorldSize;
      const scale = S / this.atlasSize;
      const cx = -S * 0.5 + (ax + aw * 0.5) * scale;
      const cy = -S * 0.5 + (ay + ah * 0.5) * scale;
      const ww = aw * scale;
      const wh = ah * scale;
      return { cx, cy, ww, wh };
    }

    _rebuildDynamicVisuals() {
      if (!this.dynamicGroup) return;
      this._disposeGroupChildren(this.dynamicGroup);

      // 1. Render all active entries currently resident in the CShadowAtlas
      const activeStatusByHandle = new Map();
      for (let i = 0; i < this._lastFrameResults.length; i++) {
        const r = this._lastFrameResults[i];
        if (r.ok && r.rect) {
          activeStatusByHandle.set(r.rect.handle, r.status);
        }
      }

      for (let i = 0; i < this.atlas.entries.length; i++) {
        const entry = this.atlas.entries[i];
        const rect = entry.rect;
        const status = activeStatusByHandle.get(rect.handle) || entry.status || 'hit';
        const colorHex = STATUS_COLORS[status] || STATUS_COLORS.hit;
        const { cx, cy, ww, wh } = this._atlasToWorld(rect.x, rect.y, rect.w, rect.h);

        const margin = Math.min(1.8, ww * 0.08, wh * 0.08);
        const boxW = Math.max(1.5, ww - margin);
        const boxH = Math.max(1.5, wh - margin);
        const tileDepth = status === 'evicted' ? 4.2 : (status === 'new' ? 3.4 : 2.4);

        const tileGeo = new THREE.BoxGeometry(boxW, boxH, tileDepth);
        const tileMat = new THREE.MeshStandardMaterial({
          color: colorHex,
          emissive: colorHex,
          emissiveIntensity: status === 'hit' ? 0.28 : 0.48,
          roughness: 0.35,
          metalness: 0.15,
          transparent: true,
          opacity: 0.88
        });
        const tileMesh = new THREE.Mesh(tileGeo, tileMat);
        tileMesh.position.set(cx, cy, this.boardZ + tileDepth * 0.5 + 0.2);
        this.dynamicGroup.add(tileMesh);

        // Crisp top border for each packed tile
        const edgeGeo = new THREE.EdgesGeometry(tileGeo);
        const edgeMat = new THREE.LineBasicMaterial({ color: 0xf8fafc, transparent: true, opacity: 0.45 });
        const edgeMesh = new THREE.LineSegments(edgeGeo, edgeMat);
        edgeMesh.position.copy(tileMesh.position);
        this.dynamicGroup.add(edgeMesh);
      }

      // 2. Render red wireframe boxes for failed allocations
      for (let i = 0; i < this._lastFailedRequests.length; i++) {
        const fail = this._lastFailedRequests[i];
        const wWorld = Math.max(8, (fail.rect.w / this.atlasSize) * this.boardWorldSize * 0.85);
        const offset = (i - (this._lastFailedRequests.length - 1) * 0.5) * (wWorld * 0.35);
        const failGeo = new THREE.BoxGeometry(wWorld, wWorld, 5.0);
        const failMat = new THREE.MeshBasicMaterial({
          color: STATUS_COLORS.failed,
          wireframe: true,
          transparent: true,
          opacity: 0.95
        });
        const failMesh = new THREE.Mesh(failGeo, failMat);
        failMesh.position.set(offset, offset * 0.5, this.boardZ + 7.5);
        this.dynamicGroup.add(failMesh);
      }

      // 3. Render floating light frustums/beacons & rays down to allocated tiles
      for (let i = 0; i < this._lastFrameResults.length; i++) {
        const item = this._lastFrameResults[i];
        const colorHex = STATUS_COLORS[item.status] || STATUS_COLORS.hit;
        const lp = item.lightPos;

        let targetX = 0;
        let targetY = 0;
        let targetZ = this.boardZ + 2.5;
        if (item.ok && item.rect) {
          const wPos = this._atlasToWorld(item.rect.x, item.rect.y, item.rect.w, item.rect.h);
          targetX = wPos.cx;
          targetY = wPos.cy;
        } else {
          targetX = lp.x * 0.15;
          targetY = lp.y * 0.15;
          targetZ = this.boardZ + 7.5;
        }

        // Light beacon core
        const beaconGeo = new THREE.OctahedronGeometry(3.2, 0);
        const beaconMat = new THREE.MeshStandardMaterial({
          color: colorHex,
          emissive: colorHex,
          emissiveIntensity: 0.8,
          roughness: 0.2
        });
        const beacon = new THREE.Mesh(beaconGeo, beaconMat);
        beacon.position.set(lp.x, lp.y, lp.z);
        this.dynamicGroup.add(beacon);

        // Frustum pyramid oriented toward target tile
        const frustumGeo = new THREE.ConeGeometry(7.5, 16, 4, 1, true);
        frustumGeo.rotateX(-Math.PI / 2); // Align cone axis with +Z for lookAt
        const frustumMat = new THREE.MeshBasicMaterial({
          color: colorHex,
          wireframe: true,
          transparent: true,
          opacity: 0.65
        });
        const frustum = new THREE.Mesh(frustumGeo, frustumMat);
        frustum.position.set(lp.x, lp.y, lp.z);
        frustum.lookAt(targetX, targetY, targetZ);
        this.dynamicGroup.add(frustum);

        // Ray casting down onto the allocated 2D tile on the atlas board
        const rayPoints = [
          new THREE.Vector3(lp.x, lp.y, lp.z),
          new THREE.Vector3(targetX, targetY, targetZ)
        ];
        const rayGeo = new THREE.BufferGeometry().setFromPoints(rayPoints);
        const rayMat = new THREE.LineBasicMaterial({
          color: colorHex,
          transparent: true,
          opacity: item.ok ? 0.55 : 0.85
        });
        const rayLine = new THREE.Line(rayGeo, rayMat);
        this.dynamicGroup.add(rayLine);
      }
    }

    _disposeGroupChildren(group) {
      if (!group) return;
      while (group.children.length > 0) {
        const child = group.children[0];
        group.remove(child);
        if (child.geometry && typeof child.geometry.dispose === 'function') {
          child.geometry.dispose();
        }
        if (child.material) {
          if (Array.isArray(child.material)) {
            child.material.forEach((m) => m && typeof m.dispose === 'function' && m.dispose());
          } else if (typeof child.material.dispose === 'function') {
            child.material.dispose();
          }
        }
      }
    }

    update(time, frame, dt) {
      const t = typeof time === 'number' ? time : 0;
      const f = typeof frame === 'number' ? frame : 0;

      // Step simulation on each update when playing or when triggered by UI
      this._stepSimulation(t, f);

      const maxTile = Math.min(1024, this.atlasSize >> 1);
      const activeTiles = this.atlas.entries.length;
      const cacheHits = this.atlas.cacheHitsThisFrame;
      const freedLru = this.atlas.freedLruThisFrame;
      const failed = this.atlas.failedThisFrame;

      return {
        pos: { x: 0, y: 0, z: this.boardZ },
        vel: { x: activeTiles, y: cacheHits, z: freedLru, speed: failed },
        ground: true,
        event: 'CShadowAtlas::AllocateTile',
        customMetrics: [
          { label: 'ATLAS SIZE', value: `${this.atlasSize}x${this.atlasSize} px` },
          { label: 'ACTIVE TILES', value: `${activeTiles}` },
          { label: 'CACHE HITS', value: `${cacheHits}` },
          { label: 'LRU EVICTIONS', value: `${freedLru}` },
          { label: 'FAILED ALLOCS', value: `${failed}` },
          { label: 'TILE CLAMP', value: `[32, ${maxTile}] px` }
        ]
      };
    }

    teardown() {
      const scene = this.viewport ? this.viewport.getScene() : null;
      if (this.boardGroup) {
        this._disposeGroupChildren(this.boardGroup);
        this.boardGroup = null;
      }
      if (this.dynamicGroup) {
        this._disposeGroupChildren(this.dynamicGroup);
        this.dynamicGroup = null;
      }
      if (this.sceneGroup) {
        if (scene) scene.remove(this.sceneGroup);
        this.sceneGroup = null;
      }
      if (this.paramsContainer) {
        this.paramsContainer.innerHTML = '';
        this.paramsContainer = null;
      }
    }

    _buildParamsUI() {
      if (!this.paramsContainer) return;

      this.paramsContainer.innerHTML = `
        <div class="space-y-3 font-mono text-xs select-none">
          <div class="bg-slate-900/90 border border-slate-800 rounded-lg p-3 space-y-2.5">
            <div class="flex items-center justify-between text-slate-300 font-bold border-b border-slate-800 pb-1.5">
              <span>CSHADOWATLAS ALLOCATOR</span>
              <span class="text-[10px] text-cyan-400 font-semibold">scenesystem.dll</span>
            </div>

            <div class="space-y-1">
              <label for="sim25AtlasSize" class="text-[11px] text-slate-400 block">Atlas Size</label>
              <select id="sim25AtlasSize" class="w-full bg-slate-950 border border-slate-700 rounded px-2 py-1 text-slate-200 focus:outline-none focus:border-cyan-500">
                <option value="512" ${this.atlasSize === 512 ? 'selected' : ''}>512x512</option>
                <option value="1024" ${this.atlasSize === 1024 ? 'selected' : ''}>1024x1024</option>
                <option value="2048" ${this.atlasSize === 2048 ? 'selected' : ''}>2048x2048</option>
              </select>
            </div>

            <div class="space-y-1">
              <div class="flex items-center justify-between text-[11px] text-slate-400">
                <label for="sim25LightCount">Active Light Count</label>
                <span id="sim25LblLightCount" class="text-cyan-300 font-semibold">${this.activeLightCount}</span>
              </div>
              <input id="sim25LightCount" type="range" min="1" max="24" step="1" value="${this.activeLightCount}"
                class="w-full accent-cyan-400 cursor-pointer" />
            </div>

            <div class="space-y-1">
              <label for="sim25TileSize" class="text-[11px] text-slate-400 block">Default Tile Size</label>
              <select id="sim25TileSize" class="w-full bg-slate-950 border border-slate-700 rounded px-2 py-1 text-slate-200 focus:outline-none focus:border-cyan-500">
                <option value="64" ${this.defaultTileSize === 64 ? 'selected' : ''}>64x64</option>
                <option value="128" ${this.defaultTileSize === 128 ? 'selected' : ''}>128x128</option>
                <option value="256" ${this.defaultTileSize === 256 ? 'selected' : ''}>256x256</option>
                <option value="512" ${this.defaultTileSize === 512 ? 'selected' : ''}>512x512</option>
              </select>
            </div>

            <label class="flex items-center gap-2 pt-1 text-slate-300 cursor-pointer">
              <input id="sim25Thrash" type="checkbox" ${this.animateThrashing ? 'checked' : ''}
                class="accent-amber-400 rounded cursor-pointer" />
              <span>Animate Frame Thrashing</span>
            </label>

            <div class="grid grid-cols-2 gap-1.5 pt-1 border-t border-slate-800 text-[10px]">
              <div class="flex items-center gap-1.5 text-emerald-400">
                <span class="w-2.5 h-2.5 rounded-sm bg-emerald-500 inline-block"></span>Cache Hit
              </div>
              <div class="flex items-center gap-1.5 text-cyan-400">
                <span class="w-2.5 h-2.5 rounded-sm bg-cyan-500 inline-block"></span>Newly Packed
              </div>
              <div class="flex items-center gap-1.5 text-amber-400">
                <span class="w-2.5 h-2.5 rounded-sm bg-amber-500 inline-block"></span>LRU Evicted
              </div>
              <div class="flex items-center gap-1.5 text-red-400">
                <span class="w-2.5 h-2.5 rounded-sm border border-red-500 inline-block"></span>Failed Alloc
              </div>
            </div>
          </div>
        </div>
      `;

      const atlasSel = this.paramsContainer.querySelector('#sim25AtlasSize');
      const lightRange = this.paramsContainer.querySelector('#sim25LightCount');
      const lblLights = this.paramsContainer.querySelector('#sim25LblLightCount');
      const tileSel = this.paramsContainer.querySelector('#sim25TileSize');
      const thrashChk = this.paramsContainer.querySelector('#sim25Thrash');

      if (atlasSel) {
        atlasSel.onchange = (e) => {
          this.atlasSize = parseInt(e.target.value, 10) || 2048;
          this._resetAtlas();
          this.update(0, 0, 0.016);
        };
      }

      if (lightRange && lblLights) {
        lightRange.oninput = (e) => {
          this.activeLightCount = parseInt(e.target.value, 10) || 1;
          lblLights.textContent = `${this.activeLightCount}`;
          this.update(0, 0, 0.016);
        };
      }

      if (tileSel) {
        tileSel.onchange = (e) => {
          this.defaultTileSize = parseInt(e.target.value, 10) || 256;
          this._resetAtlas();
          this.update(0, 0, 0.016);
        };
      }

      if (thrashChk) {
        thrashChk.onchange = (e) => {
          this.animateThrashing = !!e.target.checked;
          this.update(0, 0, 0.016);
        };
      }
    }
  }

  if (global.CS2Lab) {
    if (global.CS2Lab.SimRegistry && typeof global.CS2Lab.SimRegistry.registerProvider === 'function') {
      global.CS2Lab.SimRegistry.registerProvider('25', Sim25ShadowAtlasProvider);
    } else if (typeof global.CS2Lab.registerProvider === 'function') {
      global.CS2Lab.registerProvider('25', Sim25ShadowAtlasProvider);
    }
    global.CS2Lab.Sim25ShadowAtlasProvider = Sim25ShadowAtlasProvider;
  }
})(window);
