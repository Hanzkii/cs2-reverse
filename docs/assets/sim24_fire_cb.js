(function (global) {
  'use strict';

  const MAX_CLUSTERS = 20;
  const MAX_NODES = 16;
  const BOUNDS_MARGIN = 135.0; // kFireBoundsMargin = 135.0f (Source 2 units)
  const WORLD_SCALE = 0.25;    // 800u -> 200 Three.js units (fits 400x400 arena)
  const HALF_FOV_H = (35 * Math.PI) / 180;
  const HALF_FOV_V = (24 * Math.PI) / 180;
  const NEAR_PLANE = 24.0;

  // Deterministic PRNG (Mulberry32) so cluster layouts are reproducible across mounts
  function createRng(seed) {
    let a = seed >>> 0;
    return function () {
      a |= 0;
      a = (a + 0x6d2b79f5) | 0;
      let t = Math.imul(a ^ (a >>> 15), 1 | a);
      t = (t + Math.imul(t ^ (t >>> 7), 61 | t)) ^ t;
      return ((t ^ (t >>> 14)) >>> 0) / 4294967296;
    };
  }

  class Sim24FireEnvironmentProvider {
    constructor(viewport, audioEngine, playback) {
      this.viewport = viewport;
      this.audio = audioEngine;
      this.playback = playback;

      // Interactive parameters
      this.activeClusters = 12;   // 1..20
      this.nodesPerCluster = 8;   // 1..16
      this.viewYaw = 0;           // -180..180 deg
      this.viewRange = 520;       // 150..800 u
      this.showBounds = true;

      // Camera frustum origin in Source 2 units
      this.viewOrigin = { x: 0.0, y: 0.0, z: 48.0 };

      // Three.js scene objects
      this.sceneGroup = null;
      this.groundMesh = null;
      this.gridHelper = null;
      this.frustumGroup = null;
      this.frustumLineMat = null;
      this.frustumFillMat = null;
      this.frustumLines = null;
      this.frustumFill = null;
      this.clusterVisuals = [];
      this.paramsContainer = null;

      // Shared geometries for disposal tracking
      this._sharedGeometries = [];
      this._sharedMaterials = [];

      // Pre-generate 20 deterministic CFireEnvironment cluster slots
      this.clusters = this._generateClusters();
    }

    _generateClusters() {
      const rng = createRng(0xb2d2b412);
      const clusters = [];
      const goldenAngle = Math.PI * (3 - Math.sqrt(5));

      for (let i = 0; i < MAX_CLUSTERS; i++) {
        // Distribute clusters in a 360-degree ring from 180u to 680u
        const t = (i + 0.5) / MAX_CLUSTERS;
        const angle = i * goldenAngle + (rng() - 0.5) * 0.25;
        const dist = 190.0 + t * 470.0 + (rng() - 0.5) * 45.0;
        const cx = Math.cos(angle) * dist;
        const cy = Math.sin(angle) * dist;
        const cz = 14.0 + rng() * 28.0;

        const nodes = [];
        for (let j = 0; j < MAX_NODES; j++) {
          const nAngle = rng() * Math.PI * 2.0;
          const nRad = 12.0 + rng() * 48.0;
          nodes.push({
            dx: Math.cos(nAngle) * nRad,
            dy: Math.sin(nAngle) * nRad,
            dz: (rng() - 0.25) * 26.0,
            phase: rng() * Math.PI * 2.0,
            scale: 0.75 + rng() * 0.55
          });
        }

        clusters.push({
          id: i,
          centroid: { x: cx, y: cy, z: cz },
          nodes,
          maxDist: 0,
          boundRadius: BOUNDS_MARGIN,
          visible: false
        });
      }

      return clusters;
    }

    _recomputeClusterBounds(cluster) {
      let maxDist = 0.0;
      const count = Math.min(this.nodesPerCluster, cluster.nodes.length);
      for (let j = 0; j < count; j++) {
        const n = cluster.nodes[j];
        const d = Math.sqrt(n.dx * n.dx + n.dy * n.dy + n.dz * n.dz);
        if (d > maxDist) maxDist = d;
      }
      cluster.maxDist = maxDist;
      cluster.boundRadius = maxDist + BOUNDS_MARGIN;
    }

    _isSphereInFrustum(centerS2, radiusS2) {
      const yawRad = (this.viewYaw * Math.PI) / 180.0;
      const fwdX = Math.cos(yawRad);
      const fwdY = Math.sin(yawRad);
      const rightX = Math.sin(yawRad);
      const rightY = -Math.cos(yawRad);

      const dx = centerS2.x - this.viewOrigin.x;
      const dy = centerS2.y - this.viewOrigin.y;
      const dz = centerS2.z - this.viewOrigin.z;

      const projFwd = dx * fwdX + dy * fwdY;
      if (projFwd + radiusS2 < NEAR_PLANE) return false;
      if (projFwd - radiusS2 > this.viewRange) return false;

      const projRight = Math.abs(dx * rightX + dy * rightY);
      const distSide = projRight * Math.cos(HALF_FOV_H) - projFwd * Math.sin(HALF_FOV_H);
      if (distSide > radiusS2) return false;

      const projUp = Math.abs(dz);
      const distVert = projUp * Math.cos(HALF_FOV_V) - projFwd * Math.sin(HALF_FOV_V);
      if (distVert > radiusS2) return false;

      return true;
    }

    mount(paramsContainer) {
      this.paramsContainer = typeof paramsContainer === 'string'
        ? document.querySelector(paramsContainer)
        : paramsContainer;

      const scene = this.viewport.getScene();
      this.sceneGroup = new THREE.Group();
      this.sceneGroup.name = 'Sim24_FireEnvironment_Scene';

      // 1. Dark reference floor + ground grid
      const groundGeo = new THREE.PlaneGeometry(400, 400);
      const groundMat = new THREE.MeshStandardMaterial({
        color: 0x070c18,
        roughness: 0.9,
        metalness: 0.1
      });
      this._sharedGeometries.push(groundGeo);
      this._sharedMaterials.push(groundMat);

      this.groundMesh = new THREE.Mesh(groundGeo, groundMat);
      this.groundMesh.position.set(0, 0, 0);
      this.sceneGroup.add(this.groundMesh);

      this.gridHelper = new THREE.GridHelper(400, 20, 0xf97316, 0x1e293b);
      this.gridHelper.rotation.x = Math.PI / 2;
      this.gridHelper.position.set(0, 0, 0.2);
      this.sceneGroup.add(this.gridHelper);

      // 2. Camera Frustum Cone/Box Group
      this._buildFrustumVisuals();
      this._updateFrustumGeometry();

      // 3. 20 CFireEnvironment Cluster Slots
      this._buildClusterVisuals();

      if (scene) {
        scene.add(this.sceneGroup);
      }

      this._buildParamsUI();
      this.update(0, 0, 0.016);
    }

    _buildFrustumVisuals() {
      this.frustumGroup = new THREE.Group();
      this.frustumGroup.position.set(
        this.viewOrigin.x * WORLD_SCALE,
        this.viewOrigin.y * WORLD_SCALE,
        this.viewOrigin.z * WORLD_SCALE
      );

      // Camera origin marker
      const camGeo = new THREE.SphereGeometry(2.6, 12, 10);
      const camMat = new THREE.MeshBasicMaterial({ color: 0x22d3ee });
      this._sharedGeometries.push(camGeo);
      this._sharedMaterials.push(camMat);
      const camMesh = new THREE.Mesh(camGeo, camMat);
      this.frustumGroup.add(camMesh);

      // Wireframe frustum edges
      const lineGeo = new THREE.BufferGeometry();
      this.frustumLineMat = new THREE.LineBasicMaterial({
        color: 0x22d3ee,
        transparent: true,
        opacity: 0.85
      });
      this._sharedGeometries.push(lineGeo);
      this._sharedMaterials.push(this.frustumLineMat);
      this.frustumLines = new THREE.LineSegments(lineGeo, this.frustumLineMat);
      this.frustumGroup.add(this.frustumLines);

      // Translucent frustum volume
      const fillGeo = new THREE.BufferGeometry();
      this.frustumFillMat = new THREE.MeshBasicMaterial({
        color: 0x06b6d4,
        transparent: true,
        opacity: 0.08,
        side: THREE.DoubleSide,
        depthWrite: false
      });
      this._sharedGeometries.push(fillGeo);
      this._sharedMaterials.push(this.frustumFillMat);
      this.frustumFill = new THREE.Mesh(fillGeo, this.frustumFillMat);
      this.frustumGroup.add(this.frustumFill);

      this.sceneGroup.add(this.frustumGroup);
    }

    _updateFrustumGeometry() {
      if (!this.frustumGroup || !this.frustumLines || !this.frustumFill) return;

      const nearD = NEAR_PLANE * WORLD_SCALE;
      const farD = this.viewRange * WORLD_SCALE;
      const tanH = Math.tan(HALF_FOV_H);
      const tanV = Math.tan(HALF_FOV_V);

      const nW = nearD * tanH;
      const nH = nearD * tanV;
      const fW = farD * tanH;
      const fH = farD * tanV;

      // Local frustum points along +X (yaw = 0 -> +X)
      const nTL = [nearD, nW, nH];
      const nTR = [nearD, -nW, nH];
      const nBR = [nearD, -nW, -nH];
      const nBL = [nearD, nW, -nH];

      const fTL = [farD, fW, fH];
      const fTR = [farD, -fW, fH];
      const fBR = [farD, -fW, -fH];
      const fBL = [farD, fW, -fH];

      const lineVerts = new Float32Array([
        // Near quad
        ...nTL, ...nTR, ...nTR, ...nBR, ...nBR, ...nBL, ...nBL, ...nTL,
        // Far quad
        ...fTL, ...fTR, ...fTR, ...fBR, ...fBR, ...fBL, ...fBL, ...fTL,
        // Connecting rays
        ...nTL, ...fTL, ...nTR, ...fTR, ...nBR, ...fBR, ...nBL, ...fBL,
        // Origin to near corners
        0, 0, 0, ...nTL, 0, 0, 0, ...nTR, 0, 0, 0, ...nBR, 0, 0, 0, ...nBL
      ]);
      this.frustumLines.geometry.setAttribute(
        'position',
        new THREE.BufferAttribute(lineVerts, 3)
      );
      this.frustumLines.geometry.computeBoundingSphere();

      const fillVerts = new Float32Array([
        // Top face
        ...nTL, ...nTR, ...fTR, ...nTL, ...fTR, ...fTL,
        // Bottom face
        ...nBL, ...fBR, ...nBR, ...nBL, ...fBL, ...fBR,
        // Left face
        ...nTL, ...fTL, ...fBL, ...nTL, ...fBL, ...nBL,
        // Right face
        ...nTR, ...nBR, ...fBR, ...nTR, ...fBR, ...fTR,
        // Far cap
        ...fTL, ...fTR, ...fBR, ...fTL, ...fBR, ...fBL
      ]);
      this.frustumFill.geometry.setAttribute(
        'position',
        new THREE.BufferAttribute(fillVerts, 3)
      );
      this.frustumFill.geometry.computeBoundingSphere();

      this.frustumGroup.rotation.z = (this.viewYaw * Math.PI) / 180.0;
    }

    _buildClusterVisuals() {
      const nodeGeo = new THREE.SphereGeometry(2.1, 10, 8);
      const centroidGeo = new THREE.OctahedronGeometry(2.4, 0);
      const unitSphereGeo = new THREE.SphereGeometry(1.0, 18, 12);
      const wireSphereGeo = new THREE.WireframeGeometry(unitSphereGeo);
      unitSphereGeo.dispose();

      this._sharedGeometries.push(nodeGeo, centroidGeo, wireSphereGeo);
      this.clusterVisuals = [];

      for (let i = 0; i < MAX_CLUSTERS; i++) {
        const cluster = this.clusters[i];
        const group = new THREE.Group();
        group.position.set(
          cluster.centroid.x * WORLD_SCALE,
          cluster.centroid.y * WORLD_SCALE,
          cluster.centroid.z * WORLD_SCALE
        );

        const centroidMat = new THREE.MeshBasicMaterial({
          color: 0xf59e0b,
          transparent: true,
          opacity: 0.95
        });
        const centroidMesh = new THREE.Mesh(centroidGeo, centroidMat);
        group.add(centroidMesh);

        const boundsMat = new THREE.LineBasicMaterial({
          color: 0x22c55e,
          transparent: true,
          opacity: 0.5
        });
        const boundsWire = new THREE.LineSegments(wireSphereGeo, boundsMat);
        group.add(boundsWire);

        const nodeMeshes = [];
        for (let j = 0; j < MAX_NODES; j++) {
          const n = cluster.nodes[j];
          const nodeMat = new THREE.MeshBasicMaterial({
            color: 0xff7b00,
            transparent: true,
            opacity: 0.9
          });
          const nodeMesh = new THREE.Mesh(nodeGeo, nodeMat);
          nodeMesh.position.set(
            n.dx * WORLD_SCALE,
            n.dy * WORLD_SCALE,
            n.dz * WORLD_SCALE
          );
          nodeMesh.scale.setScalar(n.scale);
          group.add(nodeMesh);
          nodeMeshes.push({ mesh: nodeMesh, mat: nodeMat });
        }

        this.sceneGroup.add(group);
        this.clusterVisuals.push({
          group,
          centroidMat,
          boundsWire,
          boundsMat,
          nodeMeshes
        });
      }
    }

    update(time, frame, dt) {
      let visibleCount = 0;
      const totalClusters = this.activeClusters;
      const totalNodes = totalClusters * this.nodesPerCluster;
      let visibleNodes = 0;

      for (let i = 0; i < MAX_CLUSTERS; i++) {
        const cluster = this.clusters[i];
        const vis = this.clusterVisuals[i];
        if (!vis) continue;

        if (i >= totalClusters) {
          vis.group.visible = false;
          cluster.visible = false;
          continue;
        }

        vis.group.visible = true;
        this._recomputeClusterBounds(cluster);
        const isVis = this._isSphereInFrustum(cluster.centroid, cluster.boundRadius);
        cluster.visible = isVis;

        if (isVis) {
          visibleCount++;
          visibleNodes += this.nodesPerCluster;
        }

        // Bounding sphere visibility & color
        vis.boundsWire.visible = this.showBounds;
        vis.boundsWire.scale.setScalar(cluster.boundRadius * WORLD_SCALE);
        if (isVis) {
          vis.boundsMat.color.setHex(0x22c55e);
          vis.boundsMat.opacity = 0.55;
          vis.centroidMat.color.setHex(0xfbbf24);
          vis.centroidMat.opacity = 0.95;
        } else {
          vis.boundsMat.color.setHex(0xef4444);
          vis.boundsMat.opacity = 0.25;
          vis.centroidMat.color.setHex(0x64748b);
          vis.centroidMat.opacity = 0.45;
        }

        // Flame nodes animation & culling color
        for (let j = 0; j < MAX_NODES; j++) {
          const nm = vis.nodeMeshes[j];
          if (j >= this.nodesPerCluster) {
            nm.mesh.visible = false;
            continue;
          }
          nm.mesh.visible = true;
          const n = cluster.nodes[j];
          const flicker = 1.0 + 0.18 * Math.sin(time * 7.5 + n.phase);
          nm.mesh.position.z = (n.dz + (isVis ? Math.sin(time * 5.0 + n.phase) * 3.5 : 0)) * WORLD_SCALE;
          nm.mesh.scale.setScalar(n.scale * (isVis ? flicker : 0.72));

          if (isVis) {
            const warm = 0.5 + 0.5 * Math.sin(time * 6.0 + n.phase);
            nm.mat.color.setRGB(1.0, 0.38 + warm * 0.35, 0.04 + warm * 0.08);
            nm.mat.opacity = 0.92;
          } else {
            nm.mat.color.setHex(0x475569);
            nm.mat.opacity = 0.32;
          }
        }
      }

      return {
        pos: { x: this.viewOrigin.x, y: this.viewOrigin.y, z: this.viewOrigin.z },
        vel: { x: this.viewYaw, y: this.viewRange, z: visibleCount, speed: visibleNodes },
        ground: true,
        event: 'CFireEnvironment::PopulateFireConstantBuffer',
        customMetrics: [
          { label: 'ACTIVE CLUSTERS', value: `${visibleCount} / ${totalClusters} (max 20)` },
          { label: 'CB ALLOCATION', value: '0x1690 B (5,776 B)' },
          { label: 'BOUNDS MARGIN', value: '+135.0 u' },
          { label: 'SHADER SLOT', value: '0xb2d2b412 (v2)' },
          { label: 'TOTAL NODES', value: `${visibleNodes} / ${totalNodes}` }
        ]
      };
    }

    teardown() {
      const scene = this.viewport ? this.viewport.getScene() : null;
      if (this.sceneGroup) {
        if (scene) scene.remove(this.sceneGroup);
        this.sceneGroup = null;
      }

      for (const geo of this._sharedGeometries) {
        if (geo && typeof geo.dispose === 'function') geo.dispose();
      }
      for (const mat of this._sharedMaterials) {
        if (mat && typeof mat.dispose === 'function') mat.dispose();
      }
      for (const vis of this.clusterVisuals) {
        if (vis.centroidMat) vis.centroidMat.dispose();
        if (vis.boundsMat) vis.boundsMat.dispose();
        for (const nm of vis.nodeMeshes) {
          if (nm.mat) nm.mat.dispose();
        }
      }

      this._sharedGeometries = [];
      this._sharedMaterials = [];
      this.clusterVisuals = [];
      this.groundMesh = null;
      this.gridHelper = null;
      this.frustumGroup = null;
      this.frustumLines = null;
      this.frustumFill = null;
      this.frustumLineMat = null;
      this.frustumFillMat = null;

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
              <span>CFireEnvironment CULLING</span>
              <span class="text-[10px] text-amber-400 font-semibold">client.dll / 0x1690 CB</span>
            </div>

            <!-- Active Fire Clusters -->
            <div class="space-y-1">
              <div class="flex justify-between text-[11px] text-slate-400">
                <span>Active Fire Clusters:</span>
                <span id="sim24LblClusters" class="text-amber-300 font-bold">${this.activeClusters} / 20</span>
              </div>
              <input type="range" id="sim24Clusters" min="1" max="20" step="1" value="${this.activeClusters}" class="w-full accent-amber-400 cursor-pointer">
            </div>

            <!-- Nodes per Cluster -->
            <div class="space-y-1">
              <div class="flex justify-between text-[11px] text-slate-400">
                <span>Nodes per Cluster:</span>
                <span id="sim24LblNodes" class="text-amber-300 font-bold">${this.nodesPerCluster} / 16</span>
              </div>
              <input type="range" id="sim24Nodes" min="1" max="16" step="1" value="${this.nodesPerCluster}" class="w-full accent-amber-400 cursor-pointer">
            </div>

            <!-- View Frustum Yaw -->
            <div class="space-y-1">
              <div class="flex justify-between text-[11px] text-slate-400">
                <span>View Frustum Yaw:</span>
                <span id="sim24LblYaw" class="text-cyan-300 font-bold">${this.viewYaw}°</span>
              </div>
              <input type="range" id="sim24Yaw" min="-180" max="180" step="2" value="${this.viewYaw}" class="w-full accent-cyan-400 cursor-pointer">
            </div>

            <!-- Frustum Max Range -->
            <div class="space-y-1">
              <div class="flex justify-between text-[11px] text-slate-400">
                <span>Frustum Max Range:</span>
                <span id="sim24LblRange" class="text-cyan-300 font-bold">${this.viewRange} u</span>
              </div>
              <input type="range" id="sim24Range" min="150" max="800" step="10" value="${this.viewRange}" class="w-full accent-cyan-400 cursor-pointer">
            </div>

            <!-- Show 135.0u Bounding Spheres -->
            <div class="pt-1 border-t border-slate-800/80">
              <label class="flex items-center gap-2 text-[11px] text-slate-300 cursor-pointer">
                <input type="checkbox" id="sim24CheckBounds" ${this.showBounds ? 'checked' : ''} class="accent-emerald-400 rounded cursor-pointer">
                <span>Show <span class="text-emerald-400 font-bold">135.0u</span> Bounding Spheres</span>
              </label>
            </div>
          </div>
        </div>
      `;

      const elClusters = this.paramsContainer.querySelector('#sim24Clusters');
      const lblClusters = this.paramsContainer.querySelector('#sim24LblClusters');
      if (elClusters && lblClusters) {
        elClusters.oninput = (e) => {
          this.activeClusters = parseInt(e.target.value, 10);
          lblClusters.textContent = `${this.activeClusters} / 20`;
          this.update(0, 0, 0.016);
        };
      }

      const elNodes = this.paramsContainer.querySelector('#sim24Nodes');
      const lblNodes = this.paramsContainer.querySelector('#sim24LblNodes');
      if (elNodes && lblNodes) {
        elNodes.oninput = (e) => {
          this.nodesPerCluster = parseInt(e.target.value, 10);
          lblNodes.textContent = `${this.nodesPerCluster} / 16`;
          this.update(0, 0, 0.016);
        };
      }

      const elYaw = this.paramsContainer.querySelector('#sim24Yaw');
      const lblYaw = this.paramsContainer.querySelector('#sim24LblYaw');
      if (elYaw && lblYaw) {
        elYaw.oninput = (e) => {
          this.viewYaw = parseFloat(e.target.value);
          lblYaw.textContent = `${this.viewYaw}°`;
          this._updateFrustumGeometry();
          this.update(0, 0, 0.016);
        };
      }

      const elRange = this.paramsContainer.querySelector('#sim24Range');
      const lblRange = this.paramsContainer.querySelector('#sim24LblRange');
      if (elRange && lblRange) {
        elRange.oninput = (e) => {
          this.viewRange = parseFloat(e.target.value);
          lblRange.textContent = `${this.viewRange} u`;
          this._updateFrustumGeometry();
          this.update(0, 0, 0.016);
        };
      }

      const elBounds = this.paramsContainer.querySelector('#sim24CheckBounds');
      if (elBounds) {
        elBounds.onchange = (e) => {
          this.showBounds = e.target.checked;
          this.update(0, 0, 0.016);
        };
      }
    }
  }

  if (global.CS2Lab) {
    if (global.CS2Lab.SimRegistry && typeof global.CS2Lab.SimRegistry.registerProvider === 'function') {
      global.CS2Lab.SimRegistry.registerProvider('24', Sim24FireEnvironmentProvider);
    } else if (typeof global.CS2Lab.registerProvider === 'function') {
      global.CS2Lab.registerProvider('24', Sim24FireEnvironmentProvider);
    }
    global.CS2Lab.Sim24FireEnvironmentProvider = Sim24FireEnvironmentProvider;
  }
})(window);
