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
   * 8 distinct color-coded lights for the 3D bombsite diorama & atlas tiles
   */
  const LIGHT_PALETTE = [
    { name: 'Cyan',    hex: 0x06b6d4, css: '#06b6d4', rgb: '6, 182, 212' },
    { name: 'Purple',  hex: 0xa855f7, css: '#a855f7', rgb: '168, 85, 247' },
    { name: 'Amber',   hex: 0xf59e0b, css: '#f59e0b', rgb: '245, 158, 11' },
    { name: 'Emerald', hex: 0x10b981, css: '#10b981', rgb: '16, 185, 129' },
    { name: 'Rose',    hex: 0xf43f5e, css: '#f43f5e', rgb: '244, 63, 94' },
    { name: 'Sky',     hex: 0x38bdf8, css: '#38bdf8', rgb: '56, 189, 248' },
    { name: 'Lime',    hex: 0x84cc16, css: '#84cc16', rgb: '132, 204, 22' },
    { name: 'Orange',  hex: 0xfb923c, css: '#fb923c', rgb: '251, 146, 60' }
  ];

  const MAX_DIORAMA_LIGHTS = 8;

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

      /** @type {Array<{key: Object, rect: Object, lastUsedFrame: number, hitCount: number, staleReplaced: boolean, status: string, label: string, colorIndex: number}>} */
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

    allocateTile(key, reqWidth, reqHeight, meta = {}) {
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
            if (meta.label) entry.label = meta.label;
            if (typeof meta.colorIndex === 'number') entry.colorIndex = meta.colorIndex;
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
        status,
        label: meta.label || `L${key.lightId & 0xf}`,
        colorIndex: typeof meta.colorIndex === 'number' ? meta.colorIndex : 0
      });

      return {
        ok: true,
        rect,
        reusedSameFrame: false,
        status
      };
    }
  }

  class Sim25ShadowAtlasProvider {
    constructor(viewport, audioEngine, playback) {
      this.viewport = viewport;
      this.audio = audioEngine;
      this.playback = playback;

      // Simulation parameters
      this.atlasSize = 2048;
      this.activeLightCount = 6;
      this.defaultTileSize = 256;
      this.animateThrashing = true;

      // Layout constants (Z-up Hammer world, shifted right to stay clear of left Telemetry HUD)
      this.dioramaCenter = new THREE.Vector3(4, 0, 0);
      this.boardCenter = new THREE.Vector3(92, 0, 44);
      this.boardWorldSize = 88;

      this.atlas = new CShadowAtlas(
        this.atlasSize,
        this.atlasSize,
        Math.min(1024, this.atlasSize >> 1),
        32
      );

      this.sceneGroup = null;
      this.dioramaGroup = null;
      this.boardGroup = null;
      this.connectorsGroup = null;
      this.paramsContainer = null;

      // Pooled 3D objects for zero-GC-churn frame updates
      this._lightRigs = [];
      this._connectorLines = [];
      this._crates = [];

      // Persistent 1024x1024 CanvasTexture for the GPU Shadow Atlas Board
      this._atlasCanvas = null;
      this._atlasCtx = null;
      this._atlasTexture = null;

      this._lastFrameResults = [];
      this._lastFailedRequests = [];
      this._prevShadowMapEnabled = false;
    }

    mount(paramsContainer) {
      this.paramsContainer = typeof paramsContainer === 'string'
        ? document.querySelector(paramsContainer)
        : paramsContainer;

      const scene = this.viewport.getScene();
      const renderer = typeof this.viewport.getRenderer === 'function' ? this.viewport.getRenderer() : null;
      if (renderer && renderer.shadowMap) {
        this._prevShadowMapEnabled = renderer.shadowMap.enabled;
        renderer.shadowMap.enabled = true;
        renderer.shadowMap.type = THREE.PCFSoftShadowMap;
      }

      this.sceneGroup = new THREE.Group();
      this.sceneGroup.name = 'Sim25_ShadowAtlas_Scene';

      // 1. Left/Back: Miniature CS2 Bombsite 3D Diorama (around x = -55)
      this.dioramaGroup = new THREE.Group();
      this._buildDiorama();
      this._buildLightRigs();
      this.sceneGroup.add(this.dioramaGroup);

      // 2. Right/Front: Tilted GPU Shadow Atlas Board (around x = +55)
      this.boardGroup = new THREE.Group();
      this._buildAtlasBoard();
      this.sceneGroup.add(this.boardGroup);

      // 3. Color-matched connector lines from 3D lights -> exact Atlas tiles
      this.connectorsGroup = new THREE.Group();
      this._buildConnectorPool();
      this.sceneGroup.add(this.connectorsGroup);

      if (scene) {
        scene.add(this.sceneGroup);
      }

      // Position camera so both the 3D bombsite diorama and GPU Atlas Board sit clear of the left HUD
      if (this.viewport && typeof this.viewport.getCamera === 'function') {
        const camera = this.viewport.getCamera();
        if (camera) {
          camera.position.set(22, -160, 102);
          if (typeof this.viewport.getControls === 'function' && this.viewport.getControls()) {
            const controls = this.viewport.getControls();
            controls.target.set(30, 0, 26);
            controls.update();
          } else {
            camera.lookAt(30, 0, 26);
          }
        }
      }

      // Ensure world matrices are current before computing connector endpoints on frame 0
      this.sceneGroup.updateMatrixWorld(true);

      this._buildParamsUI();
      this._stepSimulation(0, 0);
    }

    _createLabelSprite(text, bgCss, borderCss) {
      const canvas = document.createElement('canvas');
      canvas.width = 128;
      canvas.height = 64;
      const ctx = canvas.getContext('2d');

      ctx.clearRect(0, 0, 128, 64);
      ctx.fillStyle = 'rgba(15, 23, 42, 0.92)';
      ctx.strokeStyle = borderCss || bgCss;
      ctx.lineWidth = 4;

      // Rounded pill
      const r = 14;
      ctx.beginPath();
      ctx.moveTo(6 + r, 8);
      ctx.lineTo(122 - r, 8);
      ctx.quadraticCurveTo(122, 8, 122, 8 + r);
      ctx.lineTo(122, 56 - r);
      ctx.quadraticCurveTo(122, 56, 122 - r, 56);
      ctx.lineTo(6 + r, 56);
      ctx.quadraticCurveTo(6, 56, 6, 56 - r);
      ctx.lineTo(6, 8 + r);
      ctx.quadraticCurveTo(6, 8, 6 + r, 8);
      ctx.closePath();
      ctx.fill();
      ctx.stroke();

      ctx.fillStyle = '#f8fafc';
      ctx.font = 'bold 30px ui-monospace, SFMono-Regular, Menlo, monospace';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      ctx.fillText(text, 64, 33);

      const tex = new THREE.CanvasTexture(canvas);
      tex.minFilter = THREE.LinearFilter;
      tex.magFilter = THREE.LinearFilter;
      const mat = new THREE.SpriteMaterial({ map: tex, transparent: true, depthTest: false });
      const sprite = new THREE.Sprite(mat);
      sprite.scale.set(11, 5.5, 1);
      sprite.renderOrder = 10;
      return sprite;
    }

    _buildDiorama() {
      const cx = this.dioramaCenter.x;
      const cy = this.dioramaCenter.y;

      // Subtle ambient fill so dark crates remain readable even on unlit faces
      const hemi = new THREE.HemisphereLight(0x334155, 0x090d16, 0.55);
      hemi.position.set(cx, cy, 90);
      this.dioramaGroup.add(hemi);

      // Bombsite floor (PlaneGeometry on XY plane, Z-up)
      const floorGeo = new THREE.PlaneGeometry(108, 108);
      const floorMat = new THREE.MeshStandardMaterial({
        color: 0x111827,
        roughness: 0.88,
        metalness: 0.12
      });
      const floor = new THREE.Mesh(floorGeo, floorMat);
      floor.position.set(cx, cy, 0.05);
      floor.receiveShadow = true;
      this.dioramaGroup.add(floor);

      // Bombsite floor border & plant-zone hazard outline
      const floorBorder = new THREE.LineSegments(
        new THREE.EdgesGeometry(new THREE.BoxGeometry(108, 108, 0.2)),
        new THREE.LineBasicMaterial({ color: 0x334155, transparent: true, opacity: 0.8 })
      );
      floorBorder.position.set(cx, cy, 0.1);
      this.dioramaGroup.add(floorBorder);

      const plantZone = new THREE.LineSegments(
        new THREE.EdgesGeometry(new THREE.BoxGeometry(52, 52, 0.2)),
        new THREE.LineBasicMaterial({ color: 0xf59e0b, transparent: true, opacity: 0.5 })
      );
      plantZone.position.set(cx, cy, 0.12);
      this.dioramaGroup.add(plantZone);

      // Diorama title label on the front edge
      const siteSprite = this._createLabelSprite('SITE A', '#f59e0b', '#f59e0b');
      siteSprite.scale.set(16, 8, 1);
      siteSprite.position.set(cx, cy - 48, 6);
      this.dioramaGroup.add(siteSprite);

      // 5 CS2 bombsite-style crates / pillars
      const crateSpecs = [
        { dx: 0,   dy: 0,   w: 15, d: 15, h: 26, color: 0x475569 }, // Tall central pillar
        { dx: -18, dy: -16, w: 14, d: 14, h: 17, color: 0x3f4f3c }, // Olive military crate
        { dx: 18,  dy: 15,  w: 16, d: 12, h: 12, color: 0x57534e }, // Low wide tan/stone crate
        { dx: -17, dy: 18,  w: 12, d: 12, h: 15, color: 0x334155 }, // Corner cover crate
        { dx: 17,  dy: -17, w: 10, d: 10, h: 10, color: 0x64748b }  // Small front crate
      ];

      this._crates = [];
      for (let i = 0; i < crateSpecs.length; i++) {
        const s = crateSpecs[i];
        const geo = new THREE.BoxGeometry(s.w, s.d, s.h);
        const mat = new THREE.MeshStandardMaterial({
          color: s.color,
          roughness: 0.72,
          metalness: 0.18
        });
        const mesh = new THREE.Mesh(geo, mat);
        mesh.position.set(cx + s.dx, cy + s.dy, s.h * 0.5 + 0.05);
        mesh.castShadow = true;
        mesh.receiveShadow = true;
        this.dioramaGroup.add(mesh);

        // Crisp crate edge outline
        const edges = new THREE.LineSegments(
          new THREE.EdgesGeometry(geo),
          new THREE.LineBasicMaterial({ color: 0x94a3b8, transparent: true, opacity: 0.35 })
        );
        edges.position.copy(mesh.position);
        this.dioramaGroup.add(edges);

        this._crates.push({
          x: cx + s.dx,
          y: cy + s.dy,
          w: s.w,
          d: s.d,
          h: s.h
        });
      }
    }

    _buildLightRigs() {
      this._lightRigs = [];
      const cx = this.dioramaCenter.x;
      const cy = this.dioramaCenter.y;

      for (let i = 0; i < MAX_DIORAMA_LIGHTS; i++) {
        const pal = LIGHT_PALETTE[i % LIGHT_PALETTE.length];
        const rigGroup = new THREE.Group();

        // Glowing light emitter orb
        const orbGeo = new THREE.SphereGeometry(2.1, 14, 14);
        const orbMat = new THREE.MeshBasicMaterial({ color: pal.hex });
        const orb = new THREE.Mesh(orbGeo, orbMat);
        rigGroup.add(orb);

        // Translucent volumetric light cone pointing toward the crates
        const coneGeo = new THREE.ConeGeometry(5.5, 13, 14, 1, true);
        coneGeo.rotateX(-Math.PI / 2); // Align cone tip/axis for lookAt
        coneGeo.translate(0, 0, 6.5);
        const coneMat = new THREE.MeshBasicMaterial({
          color: pal.hex,
          transparent: true,
          opacity: 0.22,
          side: THREE.DoubleSide,
          depthWrite: false
        });
        const cone = new THREE.Mesh(coneGeo, coneMat);
        rigGroup.add(cone);

        // Crisp floating label L0..L7
        const labelSprite = this._createLabelSprite(`L${i}`, pal.css, pal.css);
        labelSprite.position.set(0, 0, 5.2);
        rigGroup.add(labelSprite);

        // Real Three.js light: first 3 use shadow-casting SpotLight, remaining use PointLight
        // (keeps WebGL texture units safely under limits while casting real shadows)
        let threeLight;
        let lightTarget = null;
        if (i < 3) {
          threeLight = new THREE.SpotLight(pal.hex, 2.6, 150, 0.72, 0.45, 1.2);
          threeLight.castShadow = true;
          threeLight.shadow.mapSize.width = 512;
          threeLight.shadow.mapSize.height = 512;
          threeLight.shadow.camera.near = 10;
          threeLight.shadow.camera.far = 140;
          threeLight.shadow.bias = -0.002;
          lightTarget = new THREE.Object3D();
          lightTarget.position.set(cx, cy, 6);
          this.dioramaGroup.add(lightTarget);
          threeLight.target = lightTarget;
        } else {
          threeLight = new THREE.PointLight(pal.hex, 1.65, 120, 1.3);
        }
        rigGroup.add(threeLight);

        // Projected dark shadow quad on the floor (guarantees visible 3D shadow for every light)
        const shadowGeo = new THREE.PlaneGeometry(1, 1);
        const shadowMat = new THREE.MeshBasicMaterial({
          color: 0x02040a,
          transparent: true,
          opacity: 0.34,
          depthWrite: false
        });
        const shadowQuad = new THREE.Mesh(shadowGeo, shadowMat);
        shadowQuad.position.set(cx, cy, 0.14 + i * 0.01);
        this.dioramaGroup.add(shadowQuad);

        this.dioramaGroup.add(rigGroup);
        this._lightRigs.push({
          group: rigGroup,
          orb,
          cone,
          labelSprite,
          threeLight,
          lightTarget,
          shadowQuad,
          worldPos: new THREE.Vector3()
        });
      }
    }

    _buildAtlasBoard() {
      const S = this.boardWorldSize;

      // Tilt the GPU Shadow Atlas Board toward the camera for crisp readability
      this.boardGroup.position.copy(this.boardCenter);
      this.boardGroup.rotation.set(Math.PI * 0.34, 0, -Math.PI * 0.12);

      // Backing slate slab
      const slabGeo = new THREE.BoxGeometry(S + 6, S + 6, 3.5);
      const slabMat = new THREE.MeshStandardMaterial({
        color: 0x0f172a,
        roughness: 0.7,
        metalness: 0.3
      });
      const slab = new THREE.Mesh(slabGeo, slabMat);
      slab.position.set(0, 0, -2.0);
      this.boardGroup.add(slab);

      // Glowing cyan frame
      const borderGeo = new THREE.EdgesGeometry(new THREE.BoxGeometry(S + 6.4, S + 6.4, 3.7));
      const borderMat = new THREE.LineBasicMaterial({ color: 0x38bdf8, transparent: true, opacity: 0.8 });
      const border = new THREE.LineSegments(borderGeo, borderMat);
      border.position.set(0, 0, -2.0);
      this.boardGroup.add(border);

      // 1024x1024 CanvasTexture for crisp tile packing & labels
      this._atlasCanvas = document.createElement('canvas');
      this._atlasCanvas.width = 1024;
      this._atlasCanvas.height = 1024;
      this._atlasCtx = this._atlasCanvas.getContext('2d');

      this._atlasTexture = new THREE.CanvasTexture(this._atlasCanvas);
      this._atlasTexture.minFilter = THREE.LinearFilter;
      this._atlasTexture.magFilter = THREE.LinearFilter;

      const planeGeo = new THREE.PlaneGeometry(S, S);
      const planeMat = new THREE.MeshBasicMaterial({
        map: this._atlasTexture
      });
      const plane = new THREE.Mesh(planeGeo, planeMat);
      plane.position.set(0, 0, 0.15);
      this.boardGroup.add(plane);

      // Board header label above the atlas
      const headerSprite = this._createLabelSprite('GPU ATLAS', '#38bdf8', '#38bdf8');
      headerSprite.scale.set(22, 10, 1);
      headerSprite.position.set(0, S * 0.5 + 8, 1);
      this.boardGroup.add(headerSprite);
    }

    _buildConnectorPool() {
      this._connectorLines = [];
      for (let i = 0; i < MAX_DIORAMA_LIGHTS; i++) {
        const pal = LIGHT_PALETTE[i % LIGHT_PALETTE.length];
        const geo = new THREE.BufferGeometry().setFromPoints([
          new THREE.Vector3(),
          new THREE.Vector3()
        ]);
        const mat = new THREE.LineBasicMaterial({
          color: pal.hex,
          transparent: true,
          opacity: 0.72
        });
        const line = new THREE.Line(geo, mat);
        line.frustumCulled = false;
        this.connectorsGroup.add(line);
        this._connectorLines.push(line);
      }
    }

    _resetAtlas() {
      const maxTile = Math.min(1024, this.atlasSize >> 1);
      this.atlas.reset(this.atlasSize, this.atlasSize, maxTile, 32);
    }

    _stepSimulation(time, frame) {
      this.atlas.beginFrame();

      const count = this.activeLightCount;
      const baseTile = this.defaultTileSize;
      const results = [];
      const failedRequests = [];

      // Deterministic set of lights; when "Simulate Camera Pan (LRU Eviction)" is enabled,
      // cycle transient light IDs and mutate bounds hashes to force cache misses & LRU evictions.
      const thrashStep = this.animateThrashing
        ? Math.floor((time || 0) * 1.6) + Math.floor((frame || 0) / 20)
        : 0;

      const cx = this.dioramaCenter.x;
      const cy = this.dioramaCenter.y;

      for (let i = 0; i < count; i++) {
        let lightId = 0x1000 + i + 1;
        let boundsHashLo = 0xA000 + (i * 0x111);
        let boundsHashHi = 0xB000 + (i * 0x222);

        if (this.animateThrashing && i >= Math.max(1, count - 3)) {
          const slotOffset = (thrashStep + i) % 10;
          lightId = 0x2000 + slotOffset + i * 16;
          boundsHashLo = 0xC000 + slotOffset * 0x77;
        } else if (this.animateThrashing && (i % 4 === 0) && (thrashStep % 5 === 0)) {
          boundsHashLo ^= (thrashStep & 0xFF);
        }

        // Mix occasional half-size tiles with defaultTileSize for packing variety
        const reqSize = (i % 4 === 3 && baseTile >= 256) ? (baseTile >> 1) : baseTile;
        const key = {
          lightId,
          boundsHashLo,
          boundsHashHi,
          cascadeIndex: i % 4
        };

        const colorIndex = i % LIGHT_PALETTE.length;
        const label = `L${i}`;
        const res = this.atlas.allocateTile(key, reqSize, reqSize, { label, colorIndex });

        const visibleCount = Math.min(count, MAX_DIORAMA_LIGHTS);
        const lightAngle = (i / Math.max(1, visibleCount)) * Math.PI * 2 + (time || 0) * 0.38;
        const orbitR = 37 + (i % 2) * 7;
        const lightPos = {
          x: cx + Math.cos(lightAngle) * orbitR,
          y: cy + Math.sin(lightAngle) * orbitR,
          z: 34 + (i % 3) * 6 + Math.sin((time || 0) * 1.4 + i) * 2.5
        };

        const item = {
          index: i,
          label,
          colorIndex,
          lightId,
          lightPos,
          reqSize,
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

      this._updateDioramaLights(results, time || 0);
      this._drawAtlasCanvas();
      this._updateConnectors(results);
    }

    _updateDioramaLights(results, time) {
      const cx = this.dioramaCenter.x;
      const cy = this.dioramaCenter.y;
      const visibleCount = Math.min(results.length, MAX_DIORAMA_LIGHTS);

      for (let i = 0; i < MAX_DIORAMA_LIGHTS; i++) {
        const rig = this._lightRigs[i];
        const active = i < visibleCount;
        rig.group.visible = active;
        rig.shadowQuad.visible = active;
        if (!active) continue;

        const item = results[i];
        const lp = item.lightPos;
        rig.group.position.set(lp.x, lp.y, lp.z);
        rig.worldPos.set(lp.x, lp.y, lp.z);
        rig.cone.lookAt(cx, cy, 8);

        // Pulse orb slightly on NEW or EVICTED allocations
        const pulse = item.status === 'hit' ? 1.0 : (1.18 + 0.15 * Math.sin(time * 8));
        rig.orb.scale.setScalar(pulse);

        // Project a dark shadow quad away from the light across the central pillar
        const dx = cx - lp.x;
        const dy = cy - lp.y;
        const dist = Math.hypot(dx, dy) || 1;
        const dirX = dx / dist;
        const dirY = dy / dist;
        const shadowLen = clamp((26 / Math.max(12, lp.z - 26)) * dist * 0.55, 16, 42);

        rig.shadowQuad.position.set(
          cx + dirX * (shadowLen * 0.5),
          cy + dirY * (shadowLen * 0.5),
          0.14 + i * 0.01
        );
        rig.shadowQuad.rotation.set(0, 0, Math.atan2(dirY, dirX));
        rig.shadowQuad.scale.set(shadowLen, 14, 1);
      }
    }

    _drawAtlasCanvas() {
      if (!this._atlasCtx || !this._atlasTexture) return;

      const ctx = this._atlasCtx;
      const W = 1024;
      const H = 1024;
      const scale = W / this.atlasSize;

      // 1. Background
      ctx.fillStyle = '#060d1a';
      ctx.fillRect(0, 0, W, H);

      // 2. Crisp 32px tile grid lines (plus brighter 256px major grid lines)
      const minorStepPx = Math.max(16, 32 * scale);
      ctx.lineWidth = 1;
      ctx.strokeStyle = 'rgba(30, 41, 59, 0.7)';
      ctx.beginPath();
      for (let p = minorStepPx; p < W; p += minorStepPx) {
        ctx.moveTo(p, 0);
        ctx.lineTo(p, H);
        ctx.moveTo(0, p);
        ctx.lineTo(W, p);
      }
      ctx.stroke();

      const majorStepPx = Math.max(64, 256 * scale);
      ctx.lineWidth = 1.5;
      ctx.strokeStyle = 'rgba(56, 189, 248, 0.22)';
      ctx.beginPath();
      for (let p = majorStepPx; p < W; p += majorStepPx) {
        ctx.moveTo(p, 0);
        ctx.lineTo(p, H);
        ctx.moveTo(0, p);
        ctx.lineTo(W, p);
      }
      ctx.stroke();

      // Map active handles to their latest frame status
      const activeStatusByHandle = new Map();
      for (let i = 0; i < this._lastFrameResults.length; i++) {
        const r = this._lastFrameResults[i];
        if (r.ok && r.rect) {
          activeStatusByHandle.set(r.rect.handle, r.status);
        }
      }

      // 3. Draw every packed tile in CShadowAtlas
      for (let i = 0; i < this.atlas.entries.length; i++) {
        const entry = this.atlas.entries[i];
        const rect = entry.rect;
        const status = activeStatusByHandle.get(rect.handle) || entry.status || 'hit';
        const pal = LIGHT_PALETTE[(entry.colorIndex || 0) % LIGHT_PALETTE.length];

        const x = rect.x * scale + 3;
        const y = rect.y * scale + 3;
        const w = Math.max(12, rect.w * scale - 6);
        const h = Math.max(12, rect.h * scale - 6);

        ctx.save();

        // Fill tinted by status
        if (status === 'hit') {
          ctx.fillStyle = `rgba(${pal.rgb}, 0.45)`;
        } else if (status === 'new') {
          ctx.fillStyle = `rgba(${pal.rgb}, 0.62)`;
        } else {
          ctx.fillStyle = `rgba(${pal.rgb}, 0.34)`;
        }
        ctx.fillRect(x, y, w, h);

        // Draw miniature depth-map silhouette of the 5 crates from this light's perspective
        if (w >= 48 && h >= 48) {
          ctx.save();
          ctx.beginPath();
          ctx.rect(x + 2, y + 2, w - 4, h - 4);
          ctx.clip();
          const ang = (entry.colorIndex || 0) * 0.78;
          ctx.translate(x + w * 0.5, y + h * 0.5);
          ctx.rotate(ang);
          ctx.fillStyle = 'rgba(226, 232, 240, 0.22)';
          const s = Math.min(w, h) * 0.014;
          ctx.fillRect(-10 * s, -10 * s, 20 * s, 20 * s);
          ctx.fillRect(10 * s, -6 * s, 12 * s, 14 * s);
          ctx.fillRect(-20 * s, 6 * s, 13 * s, 10 * s);
          ctx.fillStyle = 'rgba(2, 6, 23, 0.35)';
          ctx.fillRect(-8 * s, 10 * s, 22 * s, 14 * s);
          ctx.restore();
        }

        // Border by status
        if (status === 'evicted') {
          ctx.setLineDash([12, 7]);
          ctx.lineWidth = 5;
          ctx.strokeStyle = '#f59e0b'; // Dashed amber border for LRU EVICTED
        } else if (status === 'new') {
          ctx.setLineDash([]);
          ctx.lineWidth = 5;
          ctx.strokeStyle = '#e0f2fe'; // Bright white/cyan flash for NEW
        } else {
          ctx.setLineDash([]);
          ctx.lineWidth = 3;
          ctx.strokeStyle = pal.css;
        }
        ctx.strokeRect(x, y, w, h);

        // Large, bold, readable text inside every tile
        const cx = x + w * 0.5;
        const cy = y + h * 0.5;
        const titleSize = clamp(Math.floor(Math.min(w, h) * 0.22), 14, 40);
        const badgeSize = clamp(Math.floor(titleSize * 0.72), 11, 28);

        ctx.setLineDash([]);
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';

        const titleText = `${entry.label} · ${rect.w}px`;
        const statusText = status === 'evicted' ? 'EVICTED' : (status === 'new' ? 'NEW' : 'HIT');

        // Subtle dark text backdrop for contrast
        ctx.fillStyle = 'rgba(2, 6, 23, 0.55)';
        const boxW = Math.min(w - 8, Math.max(titleText.length * titleSize * 0.62, 64));
        const boxH = titleSize + badgeSize + 18;
        if (w >= 48 && h >= 44) {
          ctx.fillRect(cx - boxW * 0.5, cy - boxH * 0.5, boxW, boxH);
        }

        ctx.fillStyle = '#f8fafc';
        ctx.font = `bold ${titleSize}px ui-monospace, SFMono-Regular, Menlo, monospace`;
        ctx.fillText(titleText, cx, cy - badgeSize * 0.58);

        ctx.fillStyle = status === 'evicted' ? '#fbbf24' : (status === 'new' ? '#67e8f9' : '#34d399');
        ctx.font = `bold ${badgeSize}px ui-monospace, SFMono-Regular, Menlo, monospace`;
        ctx.fillText(statusText, cx, cy + titleSize * 0.62);

        ctx.restore();
      }

      // 4. Failed allocation alert banner if atlas is saturated
      if (this._lastFailedRequests.length > 0) {
        ctx.fillStyle = 'rgba(127, 29, 29, 0.9)';
        ctx.fillRect(24, H - 68, W - 48, 48);
        ctx.strokeStyle = '#ef4444';
        ctx.lineWidth = 3;
        ctx.strokeRect(24, H - 68, W - 48, 48);
        ctx.fillStyle = '#fecaca';
        ctx.font = 'bold 24px ui-monospace, SFMono-Regular, Menlo, monospace';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        ctx.fillText(
          `ATLAS SATURATED: ${this._lastFailedRequests.length} ALLOCATION(S) FAILED`,
          W * 0.5,
          H - 44
        );
      }

      this._atlasTexture.needsUpdate = true;
    }

    _atlasTileToBoardWorld(rect) {
      const S = this.boardWorldSize;
      const lx = -S * 0.5 + ((rect.x + rect.w * 0.5) / this.atlasSize) * S;
      const ly = S * 0.5 - ((rect.y + rect.h * 0.5) / this.atlasSize) * S;
      const pt = new THREE.Vector3(lx, ly, 0.5);
      if (this.boardGroup) {
        pt.applyMatrix4(this.boardGroup.matrixWorld);
      }
      return pt;
    }

    _updateConnectors(results) {
      if (this.boardGroup) {
        this.boardGroup.updateMatrixWorld(true);
      }

      const visibleCount = Math.min(results.length, MAX_DIORAMA_LIGHTS);
      for (let i = 0; i < MAX_DIORAMA_LIGHTS; i++) {
        const line = this._connectorLines[i];
        const item = results[i];
        if (i >= visibleCount || !item || !item.ok || !item.rect) {
          line.visible = false;
          continue;
        }

        line.visible = true;
        const start = this._lightRigs[i].worldPos;
        const end = this._atlasTileToBoardWorld(item.rect);

        const posAttr = line.geometry.getAttribute('position');
        posAttr.setXYZ(0, start.x, start.y, start.z);
        posAttr.setXYZ(1, end.x, end.y, end.z);
        posAttr.needsUpdate = true;
      }
    }

    _disposeGroupChildren(group) {
      if (!group) return;
      while (group.children.length > 0) {
        const child = group.children[0];
        group.remove(child);
        if (child.children && child.children.length > 0) {
          this._disposeGroupChildren(child);
        }
        if (child.geometry && typeof child.geometry.dispose === 'function') {
          child.geometry.dispose();
        }
        if (child.material) {
          const mats = Array.isArray(child.material) ? child.material : [child.material];
          mats.forEach((m) => {
            if (!m) return;
            if (m.map && typeof m.map.dispose === 'function') {
              m.map.dispose();
            }
            if (typeof m.dispose === 'function') {
              m.dispose();
            }
          });
        }
      }
    }

    update(time, frame, dt) {
      const t = typeof time === 'number' ? time : 0;
      const f = typeof frame === 'number' ? frame : 0;

      this._stepSimulation(t, f);

      const maxTile = Math.min(1024, this.atlasSize >> 1);
      const activeTiles = this.atlas.entries.length;
      const cacheHits = this.atlas.cacheHitsThisFrame;
      const freedLru = this.atlas.freedLruThisFrame;
      const failed = this.atlas.failedThisFrame;

      return {
        pos: { x: 0, y: 0, z: this.boardCenter.z },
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
      const renderer = this.viewport && typeof this.viewport.getRenderer === 'function'
        ? this.viewport.getRenderer()
        : null;
      if (renderer && renderer.shadowMap) {
        renderer.shadowMap.enabled = this._prevShadowMapEnabled;
      }

      if (this.dioramaGroup) {
        this._disposeGroupChildren(this.dioramaGroup);
        this.dioramaGroup = null;
      }
      if (this.boardGroup) {
        this._disposeGroupChildren(this.boardGroup);
        this.boardGroup = null;
      }
      if (this.connectorsGroup) {
        this._disposeGroupChildren(this.connectorsGroup);
        this.connectorsGroup = null;
      }
      if (this._atlasTexture) {
        this._atlasTexture.dispose();
        this._atlasTexture = null;
      }
      this._atlasCanvas = null;
      this._atlasCtx = null;
      this._lightRigs = [];
      this._connectorLines = [];
      this._crates = [];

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
          <div class="bg-cyan-950/40 border border-cyan-800/60 rounded-lg p-3 space-y-1">
            <div class="text-[11px] font-bold text-cyan-300 uppercase tracking-wider">What am I looking at?</div>
            <p class="text-[11px] leading-relaxed text-slate-300 font-sans">
              Each colored 3D light on the left needs a square tile in the GPU Shadow Atlas on the right. When the atlas fills up, CShadowAtlas evicts the oldest unused (LRU) tile to make room.
            </p>
          </div>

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
                <label for="sim25LightCount">Active Lights</label>
                <span id="sim25LblLightCount" class="text-cyan-300 font-semibold">${this.activeLightCount}</span>
              </div>
              <input id="sim25LightCount" type="range" min="1" max="16" step="1" value="${this.activeLightCount}"
                class="w-full accent-cyan-400 cursor-pointer" />
            </div>

            <div class="space-y-1">
              <label for="sim25TileSize" class="text-[11px] text-slate-400 block">Tile Size</label>
              <select id="sim25TileSize" class="w-full bg-slate-950 border border-slate-700 rounded px-2 py-1 text-slate-200 focus:outline-none focus:border-cyan-500">
                <option value="128" ${this.defaultTileSize === 128 ? 'selected' : ''}>128px</option>
                <option value="256" ${this.defaultTileSize === 256 ? 'selected' : ''}>256px</option>
                <option value="512" ${this.defaultTileSize === 512 ? 'selected' : ''}>512px</option>
              </select>
            </div>

            <label class="flex items-center gap-2 pt-1 text-slate-300 cursor-pointer">
              <input id="sim25Thrash" type="checkbox" ${this.animateThrashing ? 'checked' : ''}
                class="accent-amber-400 rounded cursor-pointer" />
              <span>Simulate Camera Pan (LRU Eviction)</span>
            </label>

            <div class="grid grid-cols-2 gap-1.5 pt-2 border-t border-slate-800 text-[10px]">
              <div class="flex items-center gap-1.5 text-emerald-400">
                <span class="w-2.5 h-2.5 rounded-sm bg-emerald-500 inline-block"></span>HIT (Cached)
              </div>
              <div class="flex items-center gap-1.5 text-cyan-300">
                <span class="w-2.5 h-2.5 rounded-sm border-2 border-cyan-200 inline-block"></span>NEW (Flash)
              </div>
              <div class="flex items-center gap-1.5 text-amber-400">
                <span class="w-2.5 h-2.5 rounded-sm border border-dashed border-amber-400 inline-block"></span>LRU EVICTED
              </div>
              <div class="flex items-center gap-1.5 text-red-400">
                <span class="w-2.5 h-2.5 rounded-sm border border-red-500 inline-block"></span>FAILED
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
