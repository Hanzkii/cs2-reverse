/* ==========================================================================
   cs2-reverse — CS2 SchemaSystem Explorer (Zero-Dependency Obsidian IDE UI)
   Inspired by s2v.app/SchemaExplorer/, powered by lazy per-module JSON shards.
   Deep links: #schemas | #schemas/<slug>/<Name> | #schemas/<slug>/<Name>#<field>
   ========================================================================== */
(() => {
  'use strict';

  const INDEX_URL = 'api/v1/schemas/index.json';
  const DIFFS_URL = 'api/v1/schemas/diffs.json';
  const ENTITY_IO_URL = 'api/v1/schemas/entity_io.json';
  const NETWORK_META_URL = 'api/v1/schemas/network_meta.json';
  const MODULE_URL = (slug) => `api/v1/schemas/${encodeURIComponent(slug)}.json`;

  const FLAG_ENTITY = 1;
  const FLAG_VDATA = 2;
  const FLAG_META = 4;
  const FLAG_SHIFTED = 8;
  const FLAG_NEW = 16;

  const POPULAR_TYPES = [
    'C_BaseEntity',
    'C_CSPlayerPawn',
    'CCSPlayerController',
    'CBaseEntity',
    'CCSWeaponBaseVData',
    'C_CSWeaponBase',
    'C_BasePlayerPawn',
    'CCSGameRules',
  ];

  const MODULE_INITIAL_LIMIT = 80;
  const CROSS_REF_LIMIT = 24;

  const PRIMITIVE_SIZES = {
    bool: 1,
    char: 1,
    int8: 1,
    int8_t: 1,
    uint8: 1,
    uint8_t: 1,
    byte: 1,
    int16: 2,
    int16_t: 2,
    uint16: 2,
    uint16_t: 2,
    short: 2,
    int32: 4,
    int32_t: 4,
    uint32: 4,
    uint32_t: 4,
    int: 4,
    uint: 4,
    float: 4,
    float32: 4,
    Color: 4,
    GameTime_t: 4,
    GameTick_t: 4,
    CEntityIndex: 4,
    AttachmentHandle_t: 1,
    WorldGroupId_t: 4,
    int64: 8,
    int64_t: 8,
    uint64: 8,
    uint64_t: 8,
    double: 8,
    float64: 8,
    CUtlString: 8,
    CUtlSymbolLarge: 8,
    CGlobalSymbol: 8,
    CUtlStringToken: 4,
    Vector2D: 8,
    Vector: 12,
    VectorWS: 12,
    QAngle: 12,
    RadianEuler: 12,
    DegreeEuler: 12,
    Vector4D: 16,
    Quaternion: 16,
    fltx4: 16,
    matrix3x4_t: 48,
    matrix3x4a_t: 48,
    VMatrix: 64,
    CTransform: 32,
  };

  const state = {
    initialized: false,
    loadingIndex: false,
    indexError: null,
    index: null,
    diffs: null,
    diffsLoaded: false,
    diffsPromise: null,
    entityIo: null,
    entityIoLoaded: false,
    entityIoPromise: null,
    networkMeta: null,
    networkMetaLoaded: false,
    networkMetaPromise: null,
    modules: [],
    moduleByName: new Map(),
    moduleBySlug: new Map(),
    moduleCache: new Map(),
    modulePromises: new Map(),
    items: [],
    itemsByModule: new Map(),
    lookupByName: new Map(),
    filter: 'all',
    query: '',
    expandedModules: new Set(),
    moduleLimits: new Map(),
    selected: null, // { slug, module, kind, name, field }
    showInherited: false,
    scopeOverride: null, // null (auto) | 'declared' | 'inherited' for current class
    showPadding: false,
    derivedExpanded: false,
    usedByExpanded: false,
    sidebarOpen: false,
    deepScanId: 0,
    deepScanStatus: null, // { running, scanned, total, results: [] }
    pendingRoute: null,
    onOpenDoc: null,
    toastFn: null,
    copyFn: null,
    searchDebounce: null,
    filterCountsCache: null,
    renderSeq: 0,
  };

  const $ = (id) => document.getElementById(id);
  const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => (
    { '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]
  ));

  function hex(n, minDigits = 4) {
    const num = Number(n);
    if (!Number.isFinite(num)) return '-';
    if (num < 0) return `-0x${Math.abs(num).toString(16).padStart(minDigits, '0')}`;
    return `0x${num.toString(16).padStart(minDigits, '0')}`;
  }

  function hexEnum(val, byteSize) {
    const raw = String(val ?? '').trim();
    if (!raw) return '-';
    try {
      const bi = BigInt(raw);
      const bits = Math.max(8, (Number(byteSize) || 4) * 8);
      const mask = (1n << BigInt(bits)) - 1n;
      const u = bi < 0n ? (bi & mask) : bi;
      const digits = Math.max(1, Math.min(16, Math.ceil(bits / 4)));
      if (bi < 0n) return `-0x${(-bi).toString(16).toUpperCase()} (0x${u.toString(16).toUpperCase().padStart(digits, '0')})`;
      return `0x${u.toString(16).toUpperCase()}`;
    } catch {
      const num = Number(raw);
      return Number.isFinite(num) ? hex(num, 1) : raw;
    }
  }

  function enumUnderlyingType(byteSize, isFlags) {
    const sz = Number(byteSize) || 4;
    if (isFlags) {
      if (sz === 1) return 'uint8_t';
      if (sz === 2) return 'uint16_t';
      if (sz === 8) return 'uint64_t';
      return 'uint32_t';
    }
    if (sz === 1) return 'int8_t';
    if (sz === 2) return 'int16_t';
    if (sz === 8) return 'int64_t';
    return 'int32_t';
  }

  function normModKey(name) {
    return String(name ?? '').trim().toLowerCase().replace(/\.dll$/i, '').replace(/[^a-z0-9._-]+/g, '-');
  }

  function copy(text, label = 'Copied to clipboard') {
    if (state.copyFn) {
      state.copyFn(text, label);
      return;
    }
    if (navigator.clipboard?.writeText) {
      navigator.clipboard.writeText(text).then(() => toast(label)).catch(() => toast(label));
    } else {
      toast(label);
    }
  }

  function toast(msg) {
    if (state.toastFn) {
      state.toastFn(msg);
      return;
    }
    const el = $('toast');
    if (!el) return;
    el.textContent = msg;
    el.classList.add('show');
    clearTimeout(toast._t);
    toast._t = setTimeout(() => el.classList.remove('show'), 2200);
  }

  // ---------- Query Parser ----------
  function parseQuery(raw) {
    const tokens = String(raw || '').trim().split(/\s+/).filter(Boolean);
    const out = {
      raw: String(raw || '').trim(),
      text: [],
      module: null,
      offset: null,
      offsetNum: null,
      metadata: null,
      enumvalue: null,
    };
    for (const tok of tokens) {
      const idx = tok.indexOf(':');
      if (idx > 0) {
        const k = tok.slice(0, idx).toLowerCase();
        const v = tok.slice(idx + 1).trim();
        if (!v) continue;
        if (k === 'module' || k === 'mod' || k === 'bin') {
          out.module = v.toLowerCase();
          continue;
        }
        if (k === 'offset' || k === 'off') {
          out.offset = v.toLowerCase();
          const cleaned = out.offset.replace(/^0x/i, '');
          if (/^[0-9a-f]+$/i.test(cleaned)) {
            out.offsetNum = out.offset.startsWith('0x') ? parseInt(cleaned, 16) : parseInt(out.offset, 10);
            if (!Number.isFinite(out.offsetNum)) out.offsetNum = null;
          }
          continue;
        }
        if (k === 'metadata' || k === 'meta') {
          out.metadata = v.toLowerCase();
          continue;
        }
        if (k === 'enumvalue' || k === 'val') {
          out.enumvalue = v.toLowerCase();
          continue;
        }
      }
      out.text.push(tok.toLowerCase());
    }
    return out;
  }

  function hasDeepOperator(pq) {
    return !!(pq.offset || pq.metadata || pq.enumvalue);
  }

  // ---------- Hash Routing ----------
  function parseHash(hashStr) {
    const raw = String(hashStr ?? location.hash ?? '').replace(/^#/, '');
    if (!raw || (raw !== 'schemas' && !raw.startsWith('schemas/'))) return null;
    if (raw === 'schemas') return { tab: 'schemas', slug: null, name: null, field: null };
    const rest = raw.slice('schemas/'.length);
    const [pathPart, fieldPart] = rest.split('#');
    const segs = pathPart.split('/').filter(Boolean);
    if (segs.length === 0) return { tab: 'schemas', slug: null, name: null, field: null };
    if (segs.length === 1) {
      return { tab: 'schemas', slug: decodeURIComponent(segs[0]), name: null, field: null };
    }
    return {
      tab: 'schemas',
      slug: decodeURIComponent(segs[0]),
      name: decodeURIComponent(segs[1]),
      field: fieldPart ? decodeURIComponent(fieldPart) : null,
    };
  }

  function buildHash(slug, name, field) {
    if (!slug || !name) return '#schemas';
    const base = `#schemas/${encodeURIComponent(slug)}/${encodeURIComponent(name)}`;
    return field ? `${base}#${encodeURIComponent(field)}` : base;
  }

  // ---------- Data Loading ----------
  async function loadIndex(force = false) {
    if (state.index && !force) return state.index;
    if (state.loadingIndex) return null;
    state.loadingIndex = true;
    state.indexError = null;
    renderLoadingState();

    try {
      const res = await fetch(INDEX_URL);
      if (!res.ok) throw new Error(`HTTP ${res.status} — Schema index not ready yet`);
      const data = await res.json();
      ingestIndex(data);
      return data;
    } catch (err) {
      state.indexError = err?.message || 'Failed to load schema index';
      renderErrorState(state.indexError);
      return null;
    } finally {
      state.loadingIndex = false;
    }
  }

  function ingestIndex(data) {
    state.index = data;
    state.modules = Array.isArray(data.modules) ? data.modules.slice() : [];
    state.moduleByName.clear();
    state.moduleBySlug.clear();
    state.itemsByModule.clear();
    state.lookupByName.clear();

    for (const m of state.modules) {
      state.moduleBySlug.set(m.slug.toLowerCase(), m);
      state.moduleByName.set(m.name.toLowerCase(), m);
      state.moduleByName.set(normModKey(m.name), m);
      state.itemsByModule.set(m.slug, []);
    }

    const rawItems = Array.isArray(data.items) ? data.items : [];
    state.items = rawItems.map((t) => {
      if (t[0] === 'c') {
        const modInfo = resolveModule(t[2]);
        const obj = {
          kind: 'c',
          name: t[1],
          nameLower: String(t[1] || '').toLowerCase(),
          module: t[2],
          slug: modInfo ? modInfo.slug : normModKey(t[2]),
          size: Number(t[3]) || 0,
          align: Number(t[4]) || 0,
          base: t[5] || '',
          baseLower: String(t[5] || '').toLowerCase(),
          count: Number(t[6]) || 0,
          flags: Number(t[7]) || 0,
        };
        return obj;
      }
      const modInfo = resolveModule(t[2]);
      return {
        kind: 'e',
        name: t[1],
        nameLower: String(t[1] || '').toLowerCase(),
        module: t[2],
        slug: modInfo ? modInfo.slug : normModKey(t[2]),
        size: Number(t[3]) || 0,
        align: Number(t[3]) || 0,
        base: '',
        baseLower: '',
        count: Number(t[4]) || 0,
        flags: Number(t[5]) || 0,
      };
    });

    for (const item of state.items) {
      let arr = state.itemsByModule.get(item.slug);
      if (!arr) {
        arr = [];
        state.itemsByModule.set(item.slug, arr);
      }
      arr.push(item);

      let list = state.lookupByName.get(item.name);
      if (!list) {
        list = [];
        state.lookupByName.set(item.name, list);
      }
      list.push(item);
    }

    // Sort items inside each module alphabetically for fast browsing
    for (const arr of state.itemsByModule.values()) {
      arr.sort((a, b) => a.name.localeCompare(b.name));
    }

    // Precompute global filter pill counts
    const fc = { all: state.items.length, classes: 0, enums: 0, entities: 0, vdata: 0, meta: 0, hasfields: 0, inherited: 0 };
    for (const it of state.items) {
      if (it.kind === 'c') {
        fc.classes++;
        if (it.count > 0) fc.hasfields++;
        else if (it.base) fc.inherited++;
      } else {
        fc.enums++;
      }
      if (it.flags & FLAG_ENTITY) fc.entities++;
      if (it.flags & FLAG_VDATA) fc.vdata++;
      if (it.flags & FLAG_META) fc.meta++;
    }
    state.filterCountsCache = fc;
  }

  async function loadDiffs() {
    if (state.diffsLoaded) return state.diffs;
    if (state.diffsPromise) return state.diffsPromise;
    state.diffsPromise = fetch(DIFFS_URL)
      .then((res) => (res.ok ? res.json() : null))
      .then((data) => {
        state.diffs = data && typeof data === 'object' ? data : null;
        state.diffsLoaded = true;
        return state.diffs;
      })
      .catch(() => {
        state.diffs = null;
        state.diffsLoaded = true;
        return null;
      })
      .finally(() => {
        state.diffsPromise = null;
      });
    return state.diffsPromise;
  }

  async function loadEntityIo() {
    if (state.entityIoLoaded) return state.entityIo;
    if (state.entityIoPromise) return state.entityIoPromise;
    state.entityIoPromise = fetch(ENTITY_IO_URL)
      .then((res) => (res.ok ? res.json() : null))
      .then((data) => {
        state.entityIo = data && typeof data === 'object' && data.classes ? data : null;
        state.entityIoLoaded = true;
        return state.entityIo;
      })
      .catch(() => {
        state.entityIo = null;
        state.entityIoLoaded = true;
        return null;
      })
      .finally(() => {
        state.entityIoPromise = null;
      });
    return state.entityIoPromise;
  }

  async function loadNetworkMeta() {
    if (state.networkMetaLoaded) return state.networkMeta;
    if (state.networkMetaPromise) return state.networkMetaPromise;
    state.networkMetaPromise = fetch(NETWORK_META_URL)
      .then((res) => (res.ok ? res.json() : null))
      .then((data) => {
        state.networkMeta = data && typeof data === 'object' && data.modules ? data : null;
        state.networkMetaLoaded = true;
        return state.networkMeta;
      })
      .catch(() => {
        state.networkMeta = null;
        state.networkMetaLoaded = true;
        return null;
      })
      .finally(() => {
        state.networkMetaPromise = null;
      });
    return state.networkMetaPromise;
  }

  function resolveFieldNetMeta(clsName, slug, fieldName) {
    const mods = state.networkMeta?.modules;
    if (!mods || !clsName || !fieldName) return null;
    const modKey = normModKey(slug);
    const direct = mods[modKey]?.[clsName]?.[fieldName];
    if (direct) return direct;
    return null;
  }

  function hasNetworkMeta(item) {
    if (!item || item.kind !== 'c') return false;
    const mods = state.networkMeta?.modules;
    if (!mods) return false;
    return !!mods[normModKey(item.slug)]?.[item.name];
  }

  function countNetworkedClasses() {
    const mods = state.networkMeta?.modules;
    if (!mods) return 0;
    let total = 0;
    for (const it of state.items) {
      if (it.kind === 'c' && mods[normModKey(it.slug)]?.[it.name]) total++;
    }
    return total;
  }

  function renderNetMetaDetails(nm) {
    if (!nm) return '';
    const parts = [];
    if (nm.ser) parts.push(`<span class="sx-meta-tag" style="background:rgba(16,185,129,0.12);border-color:rgba(16,185,129,0.35);color:#6ee7b7;" title="MNetworkSerializer">serializer: ${esc(nm.ser)}</span>`);
    if (nm.enc) parts.push(`<span class="sx-meta-tag" style="background:rgba(56,189,248,0.12);border-color:rgba(56,189,248,0.35);color:#7dd3fc;" title="MNetworkEncoder">encoder: ${esc(nm.enc)}</span>`);
    if (nm.p !== undefined && nm.p !== null) parts.push(`<span class="sx-meta-tag" style="background:rgba(245,158,11,0.12);border-color:rgba(245,158,11,0.35);color:#fbbf24;" title="MNetworkPriority">priority: ${esc(nm.p)}</span>`);
    if (nm.bc !== undefined && nm.bc !== null) parts.push(`<span class="sx-meta-tag" style="background:rgba(14,165,233,0.12);border-color:rgba(14,165,233,0.35);color:#7dd3fc;" title="MNetworkBitCount">bits: ${esc(nm.bc)}</span>`);
    if (nm.ef !== undefined && nm.ef !== null && nm.ef !== 0) parts.push(`<span class="sx-meta-tag" style="background:rgba(99,102,241,0.12);border-color:rgba(99,102,241,0.35);color:#a5b4fc;" title="MNetworkEncodeFlags">encodeFlags: ${esc(nm.ef)}</span>`);
    if (nm.min !== undefined || nm.max !== undefined) {
      const lo = nm.min !== undefined ? nm.min : '−∞';
      const hi = nm.max !== undefined ? nm.max : '+∞';
      parts.push(`<span class="sx-meta-tag" style="background:rgba(20,184,166,0.12);border-color:rgba(20,184,166,0.35);color:#5eead4;" title="MNetworkMinValue / MNetworkMaxValue">range: [${esc(lo)}, ${esc(hi)}]</span>`);
    }
    if (Array.isArray(nm.ug)) {
      for (const ug of nm.ug) {
        parts.push(`<span class="sx-meta-tag" style="background:rgba(167,139,250,0.12);border-color:rgba(167,139,250,0.35);color:#c4b5fd;" title="MNetworkUserGroup">group: ${esc(ug)}</span>`);
      }
    }
    if (Array.isArray(nm.cb)) {
      for (const cb of nm.cb) {
        parts.push(`<span class="sx-meta-tag" style="background:rgba(16,185,129,0.12);border-color:rgba(16,185,129,0.32);color:#a7f3d0;" title="MNetworkChangeCallback">on change: ${esc(cb)}</span>`);
      }
    }
    return parts.join('');
  }

  function resolveEntityIo(clsName, slug) {
    const map = state.entityIo?.classes;
    if (!map || !clsName) return null;
    if (map[clsName]) {
      return { data: map[clsName], sourceName: clsName, isCounterpart: false };
    }
    // Fallback to server counterpart for client C_* classes (clearly labeled)
    if (normModKey(slug) === 'client' && clsName.startsWith('C_')) {
      const cands = ['C' + clsName.slice(2), clsName.slice(2)];
      for (const c of cands) {
        if (map[c]) {
          return { data: map[c], sourceName: c, isCounterpart: true };
        }
      }
    }
    return null;
  }

  function renderEntityIoSections(clsName, slug) {
    const resolved = resolveEntityIo(clsName, slug);
    if (!resolved) return '';
    const { data, sourceName, isCounterpart } = resolved;
    const kvs = Array.isArray(data.k) ? data.k : [];
    const inputs = Array.isArray(data.i) ? data.i : [];
    const outputs = Array.isArray(data.o) ? data.o : [];
    if (!kvs.length && !inputs.length && !outputs.length) return '';

    const srcBadge = isCounterpart
      ? `<span class="pill sky" style="font-size:0.68rem;" title="Mapped from server.dll counterpart ${esc(sourceName)}">server.dll · ${esc(sourceName)}</span>`
      : '';

    const sections = [];

    if (kvs.length) {
      sections.push(`
        <details class="sx-io-section" style="margin-top:12px;border:1px solid var(--border);border-radius:8px;background:rgba(255,255,255,0.02);">
          <summary style="cursor:pointer;padding:9px 12px;display:flex;align-items:center;gap:8px;font-weight:600;color:#fff;user-select:none;">
            <span class="pill amber" style="font-size:0.7rem;">KeyValues</span>
            <span class="mono" style="color:var(--text-2);font-size:0.82rem;">${kvs.length}</span>
            ${srcBadge}
          </summary>
          <div class="table-wrap sx-table-wrap" style="border:none;border-top:1px solid var(--border);border-radius:0 0 8px 8px;margin:0;">
            <table class="data-table sx-table">
              <thead><tr><th>KeyValue</th><th>Field</th><th>Type</th><th>Offset</th><th class="sx-col-act"></th></tr></thead>
              <tbody>
                ${kvs.map(([ext, fn, tn, off]) => `
                  <tr>
                    <td class="mono-cell" style="color:var(--amber);font-weight:600;">${esc(ext)}</td>
                    <td class="mono-cell">${esc(fn)}</td>
                    <td class="mono-cell">${tn ? renderLinkedType(tn, slug) : '<span style="color:var(--text-3);">-</span>'}</td>
                    <td class="mono-cell" style="color:var(--sky);">${off ? `${esc(hex(off))} <span style="color:var(--text-3);">(${off})</span>` : '-'}</td>
                    <td class="sx-col-act"><button type="button" class="btn sm sx-copy-btn" data-sx-copy="${esc(ext)}" data-sx-copy-label="Copied ${esc(ext)}">Copy</button></td>
                  </tr>`).join('')}
              </tbody>
            </table>
          </div>
        </details>`);
    }

    if (inputs.length) {
      sections.push(`
        <details class="sx-io-section" style="margin-top:10px;border:1px solid var(--border);border-radius:8px;background:rgba(255,255,255,0.02);">
          <summary style="cursor:pointer;padding:9px 12px;display:flex;align-items:center;gap:8px;font-weight:600;color:#fff;user-select:none;">
            <span class="pill emerald" style="font-size:0.7rem;">Inputs</span>
            <span class="mono" style="color:var(--text-2);font-size:0.82rem;">${inputs.length}</span>
            ${srcBadge}
          </summary>
          <div class="table-wrap sx-table-wrap" style="border:none;border-top:1px solid var(--border);border-radius:0 0 8px 8px;margin:0;">
            <table class="data-table sx-table">
              <thead><tr><th>Input</th><th>Param</th><th>Handler RVA</th><th class="sx-col-act"></th></tr></thead>
              <tbody>
                ${inputs.map(([name, param, handler]) => `
                  <tr>
                    <td class="mono-cell" style="color:var(--emerald);font-weight:600;">${esc(name)}</td>
                    <td class="mono-cell" style="color:var(--text-3);">${param ? esc(param) : '-'}</td>
                    <td class="mono-cell" style="color:var(--sky);">${handler ? esc(handler) : '-'}</td>
                    <td class="sx-col-act"><button type="button" class="btn sm sx-copy-btn" data-sx-copy="${esc(name)}" data-sx-copy-label="Copied ${esc(name)}">Copy</button></td>
                  </tr>`).join('')}
              </tbody>
            </table>
          </div>
        </details>`);
    }

    if (outputs.length) {
      sections.push(`
        <details class="sx-io-section" style="margin-top:10px;border:1px solid var(--border);border-radius:8px;background:rgba(255,255,255,0.02);">
          <summary style="cursor:pointer;padding:9px 12px;display:flex;align-items:center;gap:8px;font-weight:600;color:#fff;user-select:none;">
            <span class="pill sky" style="font-size:0.7rem;">Outputs</span>
            <span class="mono" style="color:var(--text-2);font-size:0.82rem;">${outputs.length}</span>
            ${srcBadge}
          </summary>
          <div class="table-wrap sx-table-wrap" style="border:none;border-top:1px solid var(--border);border-radius:0 0 8px 8px;margin:0;">
            <table class="data-table sx-table">
              <thead><tr><th>Output</th><th>Type</th><th class="sx-col-act"></th></tr></thead>
              <tbody>
                ${outputs.map(([name, vtype]) => `
                  <tr>
                    <td class="mono-cell" style="color:var(--sky);font-weight:600;">${esc(name)}</td>
                    <td class="mono-cell" style="color:var(--text-2);">${vtype ? esc(vtype) : 'void'}</td>
                    <td class="sx-col-act"><button type="button" class="btn sm sx-copy-btn" data-sx-copy="${esc(name)}" data-sx-copy-label="Copied ${esc(name)}">Copy</button></td>
                  </tr>`).join('')}
              </tbody>
            </table>
          </div>
        </details>`);
    }

    return `<div class="sx-entity-io-wrap" style="margin-top:14px;">${sections.join('')}</div>`;
  }

  function getClassDiff(clsName, clsModule) {
    const entry = state.diffs?.classes?.[clsName];
    if (!entry) return null;
    if (clsModule && entry.module && normModKey(entry.module) !== normModKey(clsModule)) return null;
    return entry;
  }

  function formatDeltaHex(delta) {
    const n = Number(delta);
    if (!Number.isFinite(n) || n === 0) return '0x0';
    const sign = n > 0 ? '+' : '-';
    return `${sign}0x${Math.abs(n).toString(16)}`;
  }

  function resolveModule(modOrSlug) {
    if (!modOrSlug) return null;
    const key = String(modOrSlug).trim().toLowerCase();
    return (
      state.moduleBySlug.get(key) ||
      state.moduleByName.get(key) ||
      state.moduleByName.get(normModKey(key)) ||
      null
    );
  }

  async function fetchModule(slug) {
    if (!slug) return null;
    if (state.moduleCache.has(slug)) return state.moduleCache.get(slug);
    if (state.modulePromises.has(slug)) return state.modulePromises.get(slug);

    const p = fetch(MODULE_URL(slug))
      .then((res) => {
        if (!res.ok) throw new Error(`HTTP ${res.status} loading ${slug}.json`);
        return res.json();
      })
      .then((json) => {
        state.moduleCache.set(slug, json);
        state.modulePromises.delete(slug);
        return json;
      })
      .catch((err) => {
        state.modulePromises.delete(slug);
        throw err;
      });
    state.modulePromises.set(slug, p);
    return p;
  }

  function findItem(name, preferredSlug) {
    if (!name) return null;
    const list = state.lookupByName.get(name);
    if (!list || !list.length) return null;
    if (preferredSlug) {
      const exact = list.find((x) => x.slug === preferredSlug);
      if (exact) return exact;
    }
    // Prefer client -> server -> first
    return (
      list.find((x) => x.slug === 'client') ||
      list.find((x) => x.slug === 'server') ||
      list[0]
    );
  }

  // ---------- Filtering ----------
  function matchesFilterPill(item, filter) {
    if (filter === 'all') return true;
    if (filter === 'classes') return item.kind === 'c';
    if (filter === 'enums') return item.kind === 'e';
    if (filter === 'entities') return (item.flags & FLAG_ENTITY) !== 0;
    if (filter === 'vdata') return (item.flags & FLAG_VDATA) !== 0;
    if (filter === 'meta') return (item.flags & FLAG_META) !== 0;
    if (filter === 'hasfields') return item.kind === 'c' && item.count > 0;
    if (filter === 'inherited') return item.kind === 'c' && item.count === 0 && !!item.base;
    if (filter === 'shifted') return item.kind === 'c' && !!getClassDiff(item.name, item.module);
    if (filter === 'networked') return hasNetworkMeta(item);
    return true;
  }

  function moduleMatches(mod, pq) {
    if (!pq.module) return true;
    return (
      mod.slug.toLowerCase().includes(pq.module) ||
      mod.name.toLowerCase().includes(pq.module)
    );
  }

  function itemMatchesQuery(item, pq) {
    if (pq.module) {
      const ok = item.slug.toLowerCase().includes(pq.module) || item.module.toLowerCase().includes(pq.module);
      if (!ok) return false;
    }
    if (!matchesFilterPill(item, state.filter)) return false;
    for (const term of pq.text) {
      if (!item.nameLower.includes(term) && !item.baseLower.includes(term) && !item.slug.toLowerCase().includes(term)) {
        return false;
      }
    }
    return true;
  }

  // ---------- Deep Operator Scanner (offset:, metadata:, enumvalue:) ----------
  function cancelDeepScan() {
    state.deepScanId++;
    if (state.deepScanStatus) state.deepScanStatus.running = false;
  }

  async function runDeepScan(pq) {
    const scanId = ++state.deepScanId;
    const targetMods = state.modules.filter((m) => moduleMatches(m, pq));
    state.deepScanStatus = {
      running: true,
      scanned: 0,
      total: targetMods.length,
      results: [],
      pq,
    };
    renderDeepSearchResults();

    const matchesOffset = (o) => {
      if (!pq.offset) return true;
      const hx = `0x${Number(o).toString(16)}`;
      const hxPad = hex(o, 4).toLowerCase();
      if (pq.offsetNum !== null && Number(o) === pq.offsetNum) return true;
      return hx.includes(pq.offset) || hxPad.includes(pq.offset) || String(o) === pq.offset;
    };

    const matchesMeta = (metaArr) => {
      if (!pq.metadata) return true;
      if (!Array.isArray(metaArr) || !metaArr.length) return false;
      return metaArr.some(([k, v]) => (
        String(k || '').toLowerCase().includes(pq.metadata) ||
        String(v || '').toLowerCase().includes(pq.metadata)
      ));
    };

    const matchesTextOnField = (clsName, fieldName, typeName) => {
      if (!pq.text.length) return true;
      const hay = `${clsName} ${fieldName} ${typeName}`.toLowerCase();
      return pq.text.every((t) => hay.includes(t));
    };

    const scanModule = (mod, data) => {
      const hits = [];
      if (!data) return hits;

      if (!pq.enumvalue && state.filter !== 'enums') {
        const classes = data.classes || {};
        for (const cls of Object.values(classes)) {
          const idxItem = findItem(cls.name, mod.slug);
          if (idxItem && !matchesFilterPill(idxItem, state.filter)) continue;
          if (pq.metadata && !pq.offset && matchesMeta(cls.meta) && matchesTextOnField(cls.name, '', '')) {
            hits.push({
              kind: 'c',
              slug: mod.slug,
              module: mod.name,
              name: cls.name,
              field: '',
              sub: 'class metadata',
              badge: (cls.meta || []).map(([k]) => k).slice(0, 2).join(', '),
            });
          }
          for (const f of cls.fields || []) {
            if (pq.offset && !matchesOffset(f.o)) continue;
            if (pq.metadata && !matchesMeta(f.m)) continue;
            if (!matchesTextOnField(cls.name, f.n, f.t)) continue;
            hits.push({
              kind: 'c',
              slug: mod.slug,
              module: mod.name,
              name: cls.name,
              field: f.n,
              offset: f.o,
              type: f.t,
              badge: pq.offset ? hex(f.o) : (f.m || []).map(([k]) => k).slice(0, 2).join(', '),
            });
            if (hits.length >= 200) break;
          }
          if (hits.length >= 200) break;
        }
      }

      if (!pq.offset && (pq.enumvalue || pq.metadata) && state.filter !== 'classes' && state.filter !== 'entities' && state.filter !== 'vdata') {
        const enums = data.enums || {};
        for (const en of Object.values(enums)) {
          const idxItem = findItem(en.name, mod.slug);
          if (idxItem && !matchesFilterPill(idxItem, state.filter)) continue;
          for (const m of en.members || []) {
            if (pq.enumvalue) {
              const vStr = String(m.v ?? '').toLowerCase();
              const hx = hexEnum(m.v, en.size).toLowerCase();
              if (vStr !== pq.enumvalue && !hx.includes(pq.enumvalue)) continue;
            }
            if (pq.metadata && !matchesMeta(m.m)) continue;
            if (!matchesTextOnField(en.name, m.n, '')) continue;
            hits.push({
              kind: 'e',
              slug: mod.slug,
              module: mod.name,
              name: en.name,
              field: m.n,
              sub: `= ${m.v} (${hexEnum(m.v, en.size)})`,
              badge: 'enum',
            });
            if (hits.length >= 200) break;
          }
          if (hits.length >= 200) break;
        }
      }
      return hits;
    };

    // Process in batches of 4 concurrent fetches
    const queue = targetMods.slice();
    const workers = Array.from({ length: Math.min(4, queue.length) }, async () => {
      while (queue.length && scanId === state.deepScanId) {
        const mod = queue.shift();
        try {
          const data = await fetchModule(mod.slug);
          if (scanId !== state.deepScanId) return;
          const hits = scanModule(mod, data);
          if (hits.length) {
            state.deepScanStatus.results.push(...hits);
            if (state.deepScanStatus.results.length > 400) {
              state.deepScanStatus.results.length = 400;
            }
          }
        } catch {
          // Ignore individual module load error during scan
        }
        state.deepScanStatus.scanned++;
        if (state.deepScanStatus.scanned % 2 === 0 || state.deepScanStatus.scanned === state.deepScanStatus.total) {
          if (!state.selected) renderDeepSearchResults();
        }
      }
    });

    await Promise.all(workers);
    if (scanId === state.deepScanId) {
      state.deepScanStatus.running = false;
      if (!state.selected) renderDeepSearchResults();
    }
  }

  // ---------- Type Sizing (for Padding View) ----------
  function estimateTypeSize(typeStr, preferredSlug) {
    if (!typeStr) return null;
    let t = String(typeStr).trim();
    if (!t || t === 'unknown') return null;

    // Strip const/volatile/struct/class/enum qualifiers
    t = t.replace(/\b(const|volatile|struct|class|enum)\b/g, '').trim();

    // Fixed array T[N] or T[N][M]
    let arrayMul = 1;
    const arrMatch = t.match(/^(.*?)((?:\[\d+\])+)$/);
    if (arrMatch) {
      t = arrMatch[1].trim();
      const dims = arrMatch[2].match(/\d+/g) || [];
      for (const d of dims) arrayMul *= Math.max(1, parseInt(d, 10));
    }

    if (t.endsWith('*')) return 8 * arrayMul;
    if (/^CHandle\s*</.test(t)) return 4 * arrayMul;
    if (/^CWeakHandle\s*</.test(t)) return 8 * arrayMul;
    if (/^CStrongHandle\s*</.test(t)) return 8 * arrayMul;
    if (/^CNetworkUtlVectorBase\s*</.test(t)) return 24 * arrayMul;
    if (/^CUtlVector\s*</.test(t)) return 24 * arrayMul;
    if (/^CUtlLeanVector\s*</.test(t)) return 16 * arrayMul;
    if (/^C_NetworkUtlVectorBase\s*</.test(t)) return 24 * arrayMul;
    if (/^C_UtlVectorEmbeddedNetworkVar\s*</.test(t)) return 80 * arrayMul;
    if (/^CFiringMode(Float|Int)$/.test(t)) return 8 * arrayMul;

    if (PRIMITIVE_SIZES[t]) return PRIMITIVE_SIZES[t] * arrayMul;

    const item = findItem(t, preferredSlug);
    if (item && item.size > 0) return item.size * arrayMul;
    return null;
  }

  // ---------- Type Token Linking ----------
  function renderLinkedType(typeStr, preferredSlug) {
    const raw = String(typeStr ?? '').trim();
    if (!raw || raw === 'unknown') {
      return `<span class="sx-badge-init" title="Type resolved at runtime or not exposed in static SchemaSystem reflection">init-time</span>`;
    }
    // Tokenize identifiers while preserving pointers, templates, commas, and fixed arrays
    const parts = raw.split(/([A-Za-z_][A-Za-z0-9_:]*|[<>*,&\[\]]+)/g);
    return parts.map((part) => {
      if (!part) return '';
      if (/^[A-Za-z_][A-Za-z0-9_:]*$/.test(part)) {
        const item = findItem(part, preferredSlug);
        if (item) {
          return `<a class="sx-type-link" href="${esc(buildHash(item.slug, item.name))}" data-sx-nav="${esc(item.slug)}|${esc(item.kind)}|${esc(item.name)}" title="${esc(item.module)} · ${item.kind === 'c' ? 'class' : 'enum'} (${item.size} B)">${esc(part)}</a>`;
        }
        // Handle scoped identifiers like Namespace::Foo_t by linking known segment if present
        if (part.includes('::')) {
          const segs = part.split('::');
          const tail = segs[segs.length - 1];
          const tailItem = findItem(tail, preferredSlug);
          if (tailItem) {
            const prefix = segs.slice(0, -1).join('::');
            return `<span class="sx-type-atom">${esc(prefix)}</span><span class="sx-type-punct">::</span><a class="sx-type-link" href="${esc(buildHash(tailItem.slug, tailItem.name))}" data-sx-nav="${esc(tailItem.slug)}|${esc(tailItem.kind)}|${esc(tailItem.name)}" title="${esc(tailItem.module)} · ${tailItem.kind === 'c' ? 'class' : 'enum'} (${tailItem.size} B)">${esc(tail)}</a>`;
          }
        }
        return `<span class="sx-type-atom">${esc(part)}</span>`;
      }
      if (/^[<>*,&\[\]]+$/.test(part)) {
        return `<span class="sx-type-punct">${esc(part)}</span>`;
      }
      return esc(part);
    }).join('');
  }

  // ---------- Generators: C++ & JSON ----------
  function generateCppClass(cls, fieldsToEmit) {
    const lines = [];
    lines.push(`// Module: ${cls.module} | Build: ${state.index?.build_id || ''} | Size: ${hex(cls.size)} (${cls.size} B) | Align: ${cls.align || '-'}`);
    const basePart = cls.base ? ` : public ${cls.base}` : '';
    lines.push(`class ${cls.name}${basePart} {`);
    lines.push(`public:`);
    for (const f of fieldsToEmit) {
      const t = f.t && f.t !== 'unknown' ? f.t : '/* init-time */ uint8_t';
      const src = f._owner && f._owner !== cls.name ? ` // from ${f._owner}` : '';
      lines.push(`    ${t} ${f.n}; // ${hex(f.o)} (${f.o})${src}`);
    }
    lines.push(`};`);
    return lines.join('\n');
  }

  function generateCppEnum(en) {
    const lines = [];
    const under = enumUnderlyingType(en.size, en.is_flags);
    lines.push(`// Module: ${en.module} | Build: ${state.index?.build_id || ''}${en.is_flags ? ' | flags' : ''}`);
    lines.push(`enum class ${en.name} : ${under} {`);
    for (const m of en.members || []) {
      lines.push(`    ${m.n} = ${m.v}, // ${hexEnum(m.v, en.size)}`);
    }
    lines.push(`};`);
    return lines.join('\n');
  }

  // ---------- Scaffold & DOM ----------
  function ensureScaffold() {
    const panel = $('panel-schemas');
    if (!panel || panel.dataset.sxMounted === '1') return;
    panel.dataset.sxMounted = '1';
    panel.classList.add('schemas-layout');

    panel.innerHTML = `
      <aside id="sxSidebar" class="sx-sidebar" aria-label="Schema Explorer sidebar">
        <div class="sx-sidebar-head">
          <div class="sx-search-wrap">
            <span class="sx-search-icon" aria-hidden="true">&#8981;</span>
            <input id="sxSearch" class="sx-search-input" type="text" placeholder="Search classes, enums, module:client, offset:0x..." autocomplete="off" spellcheck="false" />
            <button id="sxSearchClear" class="sx-search-clear" type="button" title="Clear search" hidden>&times;</button>
            <kbd class="sx-kbd">/</kbd>
          </div>
          <div id="sxOpHints" class="sx-op-hints">
            <button type="button" class="sx-op-chip" data-sx-op="module:client ">module:</button>
            <button type="button" class="sx-op-chip" data-sx-op="offset:0x">offset:</button>
            <button type="button" class="sx-op-chip" data-sx-op="metadata:">metadata:</button>
            <button type="button" class="sx-op-chip" data-sx-op="enumvalue:">enumvalue:</button>
          </div>
          <div id="sxFilters" class="sx-filter-pills"></div>
        </div>
        <div id="sxModuleTree" class="sx-module-tree"></div>
      </aside>
      <div id="sxBackdrop" class="sx-backdrop"></div>
      <div id="sxMain" class="sx-main">
        <div class="sx-mobile-bar">
          <button id="sxDrawerToggle" type="button" class="btn sm">&#9776; Browse Schemas</button>
          <span id="sxMobileTitle" class="mono sx-mobile-title">Schemas</span>
        </div>
        <div id="sxContent" class="sx-content"></div>
      </div>`;

    // Wire events once
    $('sxSearch')?.addEventListener('input', (e) => {
      state.query = e.target.value;
      const clr = $('sxSearchClear');
      if (clr) clr.hidden = !state.query;
      clearTimeout(state.searchDebounce);
      state.searchDebounce = setTimeout(() => {
        renderSidebarTree();
        const pq = parseQuery(state.query);
        if (hasDeepOperator(pq)) {
          state.selected = null;
          history.replaceState(null, '', '#schemas');
          runDeepScan(pq);
        } else {
          cancelDeepScan();
          state.deepScanStatus = null;
          if (!state.selected) renderOverview();
        }
      }, 120);
    });

    $('sxSearchClear')?.addEventListener('click', () => {
      setQuery('');
    });

    $('sxOpHints')?.addEventListener('click', (e) => {
      const btn = e.target.closest?.('[data-sx-op]');
      if (!btn) return;
      const inp = $('sxSearch');
      if (!inp) return;
      const op = btn.dataset.sxOp;
      const cur = inp.value;
      const next = cur && !cur.endsWith(' ') ? `${cur} ${op}` : `${cur}${op}`;
      inp.value = next;
      state.query = next;
      const clr = $('sxSearchClear');
      if (clr) clr.hidden = false;
      inp.focus();
      inp.setSelectionRange(next.length, next.length);
    });

    $('sxDrawerToggle')?.addEventListener('click', () => setSidebarOpen(true));
    $('sxBackdrop')?.addEventListener('click', () => setSidebarOpen(false));

    // Delegated click handler inside #panel-schemas
    panel.addEventListener('click', handlePanelClick);
  }

  function setSidebarOpen(open) {
    state.sidebarOpen = !!open;
    $('sxSidebar')?.classList.toggle('open', state.sidebarOpen);
    $('sxBackdrop')?.classList.toggle('open', state.sidebarOpen);
  }

  function setQuery(q, focusInput = false) {
    state.query = q;
    const inp = $('sxSearch');
    if (inp) inp.value = q;
    const clr = $('sxSearchClear');
    if (clr) clr.hidden = !q;
    renderSidebarTree();
    const pq = parseQuery(q);
    if (hasDeepOperator(pq)) {
      state.selected = null;
      history.replaceState(null, '', '#schemas');
      runDeepScan(pq);
    } else {
      cancelDeepScan();
      state.deepScanStatus = null;
      if (!state.selected) renderOverview();
    }
    if (focusInput && inp) {
      inp.focus();
      if (window.innerWidth <= 960) setSidebarOpen(true);
    }
  }

  function handlePanelClick(e) {
    // Filter pill
    const filterBtn = e.target.closest?.('[data-sx-filter]');
    if (filterBtn) {
      state.filter = filterBtn.dataset.sxFilter;
      renderFilterPills();
      renderSidebarTree();
      const pq = parseQuery(state.query);
      if (hasDeepOperator(pq) && !state.selected) runDeepScan(pq);
      return;
    }

    // Module accordion toggle
    const modHead = e.target.closest?.('[data-sx-mod-toggle]');
    if (modHead) {
      const slug = modHead.dataset.sxModToggle;
      if (state.expandedModules.has(slug)) state.expandedModules.delete(slug);
      else state.expandedModules.add(slug);
      renderSidebarTree();
      return;
    }

    // Module "show more" in sidebar
    const moreBtn = e.target.closest?.('[data-sx-mod-more]');
    if (moreBtn) {
      const slug = moreBtn.dataset.sxModMore;
      const cur = state.moduleLimits.get(slug) || MODULE_INITIAL_LIMIT;
      state.moduleLimits.set(slug, cur + 150);
      renderSidebarTree();
      return;
    }

    // Navigation link (sidebar item, popular class, ancestor, mirror, type link, deep result)
    const navEl = e.target.closest?.('[data-sx-nav]');
    if (navEl) {
      e.preventDefault();
      const [slug, kind, name, field] = navEl.dataset.sxNav.split('|');
      navigateTo(slug, kind, name, field || null, true);
      setSidebarOpen(false);
      return;
    }

    // Overview module card -> expand & filter in sidebar
    const modCard = e.target.closest?.('[data-sx-mod-card]');
    if (modCard) {
      const slug = modCard.dataset.sxModCard;
      state.expandedModules.clear();
      state.expandedModules.add(slug);
      setQuery(`module:${slug}`, false);
      if (window.innerWidth <= 960) setSidebarOpen(true);
      // Scroll sidebar to module
      requestAnimationFrame(() => {
        const el = document.querySelector(`[data-sx-mod-toggle="${CSS.escape(slug)}"]`);
        el?.scrollIntoView({ behavior: 'smooth', block: 'start' });
      });
      return;
    }

    // Breadcrumb home
    if (e.target.closest?.('[data-sx-home]')) {
      e.preventDefault();
      state.selected = null;
      history.replaceState(null, '', '#schemas');
      const pq = parseQuery(state.query);
      if (hasDeepOperator(pq)) renderDeepSearchResults();
      else renderOverview();
      updateMobileTitle('Schemas');
      return;
    }

    // Retry index load
    if (e.target.closest?.('[data-sx-retry]')) {
      loadIndex(true).then((idx) => {
        if (idx) {
          renderFilterPills();
          renderSidebarTree();
          applyPendingOrOverview();
        }
      });
      return;
    }

    // Quick query setter (clickable offset, metadata tag, etc.)
    const qBtn = e.target.closest?.('[data-sx-set-query]');
    if (qBtn) {
      e.preventDefault();
      setQuery(qBtn.dataset.sxSetQuery, true);
      return;
    }

    // Related Doc jump
    const docBtn = e.target.closest?.('[data-sx-doc]');
    if (docBtn) {
      e.preventDefault();
      const target = docBtn.dataset.sxDoc;
      if (typeof state.onOpenDoc === 'function') state.onOpenDoc(target);
      return;
    }

    // Copy buttons (and field anchor copy links)
    const copyAttr = e.target.closest?.('[data-sx-copy]');
    if (copyAttr) {
      e.preventDefault();
      e.stopPropagation();
      if (copyAttr.tagName === 'A' && copyAttr.getAttribute('href')?.startsWith('#schemas/')) {
        history.replaceState(null, '', copyAttr.getAttribute('href'));
      }
      copy(copyAttr.dataset.sxCopy, copyAttr.dataset.sxCopyLabel || 'Copied');
      return;
    }

    // Action buttons for active detail
    const act = e.target.closest?.('[data-sx-action]')?.dataset.sxAction;
    if (act) {
      handleDetailAction(act);
    }
  }

  // ---------- Render: States ----------
  function renderLoadingState() {
    const content = $('sxContent');
    if (content) {
      content.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Loading SchemaSystem index...</span></div>`;
    }
    const tree = $('sxModuleTree');
    if (tree) {
      tree.innerHTML = `<div class="sx-tree-empty">Loading modules...</div>`;
    }
  }

  function renderErrorState(msg) {
    const content = $('sxContent');
    if (content) {
      content.innerHTML = `
        <div class="sx-error-card">
          <div class="pill rose">Index Unavailable</div>
          <h2>Schema Explorer data not loaded</h2>
          <p>${esc(msg)}. If the schema shard generator is still running, wait a moment and click Retry.</p>
          <div style="display:flex;gap:10px;justify-content:center;flex-wrap:wrap;">
            <button type="button" class="btn primary" data-sx-retry="1">Retry</button>
            <a href="api/v1/schemas.json" download="schemas.json" class="btn">Download Legacy JSON</a>
          </div>
        </div>`;
    }
    const tree = $('sxModuleTree');
    if (tree) {
      tree.innerHTML = `<div class="sx-tree-empty">Schema index not ready.</div>`;
    }
  }

  function updateMobileTitle(txt) {
    const el = $('sxMobileTitle');
    if (el) el.textContent = txt || 'Schemas';
  }

  // ---------- Render: Sidebar ----------
  function renderFilterPills() {
    const wrap = $('sxFilters');
    if (!wrap || !state.filterCountsCache) return;
    const fc = state.filterCountsCache;
    const defs = [
      ['all', 'All', fc.all],
      ['classes', 'Classes', fc.classes],
      ['enums', 'Enums', fc.enums],
      ['entities', 'Entities', fc.entities],
      ['vdata', 'VData', fc.vdata],
      ['meta', 'With Meta', fc.meta],
      ['hasfields', 'Has Fields', fc.hasfields],
      ['inherited', 'Inherited Only', fc.inherited],
      ['shifted', 'Δ Shifts', Object.keys(state.diffs?.classes || {}).length],
      ['networked', 'Networked', countNetworkedClasses()],
    ];
    wrap.innerHTML = defs.map(([id, label, count]) => `
      <button type="button" class="sx-pill ${state.filter === id ? 'active' : ''}" data-sx-filter="${id}">
        <span>${label}</span>
        <span class="sx-pill-count">${count.toLocaleString()}</span>
      </button>`).join('');
  }

  function renderSidebarTree() {
    const tree = $('sxModuleTree');
    if (!tree || !state.index) return;
    const pq = parseQuery(state.query);
    const isFiltering = !!(pq.text.length || pq.module || state.filter !== 'all');
    const selectedKey = state.selected ? `${state.selected.slug}|${state.selected.name}` : '';

    const html = [];
    let visibleModCount = 0;

    for (const mod of state.modules) {
      if (!moduleMatches(mod, pq)) continue;
      const allModItems = state.itemsByModule.get(mod.slug) || [];
      const matching = isFiltering && !hasDeepOperator(pq)
        ? allModItems.filter((it) => itemMatchesQuery(it, pq))
        : (state.filter === 'all' ? allModItems : allModItems.filter((it) => matchesFilterPill(it, state.filter)));

      if (isFiltering && !hasDeepOperator(pq) && matching.length === 0) continue;
      visibleModCount++;

      const expanded = state.expandedModules.has(mod.slug) || (isFiltering && !hasDeepOperator(pq) && (pq.module || matching.length <= 40 || visibleModCount <= 3));
      const limit = state.moduleLimits.get(mod.slug) || MODULE_INITIAL_LIMIT;
      const shown = expanded ? matching.slice(0, limit) : [];

      html.push(`
        <div class="sx-mod-group ${expanded ? 'open' : ''}">
          <button type="button" class="sx-mod-head" data-sx-mod-toggle="${esc(mod.slug)}" aria-expanded="${expanded ? 'true' : 'false'}">
            <span class="sx-caret">${expanded ? '&#9662;' : '&#9656;'}</span>
            <span class="sx-mod-name mono">${esc(mod.name)}</span>
            <span class="sx-mod-count mono">${matching.length}</span>
          </button>
          ${expanded ? `
            <div class="sx-mod-items">
              ${shown.map((it) => {
                const isSel = selectedKey === `${it.slug}|${it.name}`;
                const badgeCls = it.kind === 'e' ? 'e' : (it.flags & FLAG_ENTITY ? 'ent' : (it.flags & FLAG_VDATA ? 'vd' : 'c'));
                const badgeTxt = it.kind === 'e' ? 'E' : (it.flags & FLAG_ENTITY ? 'N' : (it.flags & FLAG_VDATA ? 'V' : 'C'));
                const deltaDot = (it.flags & FLAG_NEW) ? '<span class="sx-dot new" title="New in this build"></span>'
                  : (it.flags & FLAG_SHIFTED) ? '<span class="sx-dot shifted" title="Shifted vs previous build"></span>' : '';
                const isAlias = it.kind === 'c' && it.count === 0 && !!it.base;
                const aliasBadge = isAlias
                  ? `<span class="sx-alias-badge" title="0 declared fields — inherits from ${esc(it.base)}">inherited</span>`
                  : '';
                return `
                  <a href="${esc(buildHash(it.slug, it.name))}" class="sx-tree-item ${isSel ? 'active' : ''}" data-sx-nav="${esc(it.slug)}|${esc(it.kind)}|${esc(it.name)}">
                    <span class="sx-kind ${badgeCls}">${badgeTxt}</span>
                    <span class="sx-tree-name mono">${esc(it.name)}</span>
                    ${aliasBadge}
                    ${deltaDot}
                  </a>`;
              }).join('')}
              ${matching.length > shown.length ? `
                <button type="button" class="sx-mod-more" data-sx-mod-more="${esc(mod.slug)}">
                  Show ${(matching.length - shown.length).toLocaleString()} more…
                </button>` : ''}
            </div>` : ''}
        </div>`);
    }

    tree.innerHTML = html.length
      ? html.join('')
      : `<div class="sx-tree-empty">No matching modules or types.</div>`;
  }

  // ---------- Render: Landing Overview ----------
  function renderOverview() {
    const content = $('sxContent');
    if (!content || !state.index) return;
    const idx = state.index;
    const st = idx.stats || {};

    const popularCards = POPULAR_TYPES.map((name) => {
      const it = findItem(name);
      if (!it) return '';
      return `
        <a href="${esc(buildHash(it.slug, it.name))}" class="sx-quick-card" data-sx-nav="${esc(it.slug)}|${esc(it.kind)}|${esc(it.name)}">
          <div class="sx-quick-top">
            <span class="sx-kind ${it.kind === 'e' ? 'e' : (it.flags & FLAG_ENTITY ? 'ent' : (it.flags & FLAG_VDATA ? 'vd' : 'c'))}">${it.kind === 'e' ? 'E' : 'C'}</span>
            <span class="mono sx-quick-mod">${esc(it.module)}</span>
          </div>
          <div class="mono sx-quick-name">${esc(it.name)}</div>
          <div class="sx-quick-meta mono">${hex(it.size)} · ${it.count} ${it.kind === 'e' ? 'values' : 'fields'}</div>
        </a>`;
    }).filter(Boolean).join('');

    const modCards = state.modules.map((m) => `
      <button type="button" class="sx-mod-card" data-sx-mod-card="${esc(m.slug)}">
        <div class="sx-mod-card-head">
          <span class="mono sx-mod-card-title">${esc(m.name)}</span>
          <span class="mono sx-mod-card-kb">${esc(m.size_kb ?? '')}${m.size_kb ? ' KB' : ''}</span>
        </div>
        <div class="sx-mod-card-stats mono">
          <span><strong>${(m.classes || 0).toLocaleString()}</strong> classes</span>
          <span><strong>${(m.enums || 0).toLocaleString()}</strong> enums</span>
          <span><strong>${(m.fields || 0).toLocaleString()}</strong> fields</span>
        </div>
      </button>`).join('');

    content.innerHTML = `
      <div class="sx-overview">
        <div class="sx-hero">
          <div class="sx-hero-pills">
            <span class="pill amber">SchemaSystem Explorer</span>
            <span class="pill emerald">Build ${esc(idx.build_id || '27459479')}</span>
            ${idx.patch ? `<span class="pill sky">Patch ${esc(idx.patch)}</span>` : ''}
            ${state.diffs ? `<span class="pill" title="Exact (module, class) field-level diff">${esc(state.diffs.prev_build)} &rarr; ${esc(state.diffs.new_build)}: ${state.diffs.summary?.classes_shifted || 0} shifted</span>` : (idx.prev_build_id ? `<span class="pill">Δ vs ${esc(idx.prev_build_id)}</span>` : '')}
          </div>
          <h1>CS2 SchemaSystem Reflection</h1>
          <p>Lazy-sharded class layouts, enums, inheritance chains, cross-module mirrors, metadata tags, padding gaps, and C++20 struct generation.</p>
          <div class="sx-op-bar">
            <span>Search operators:</span>
            <button type="button" class="sx-op-chip" data-sx-set-query="module:client "><code>module:client</code></button>
            <button type="button" class="sx-op-chip" data-sx-set-query="offset:0x34c"><code>offset:0x34c</code></button>
            <button type="button" class="sx-op-chip" data-sx-set-query="metadata:MNotSaved"><code>metadata:MNotSaved</code></button>
            <button type="button" class="sx-op-chip" data-sx-set-query="enumvalue:1"><code>enumvalue:1</code></button>
          </div>
          <div style="display:flex;flex-wrap:wrap;gap:8px;margin-top:14px;">
            <a href="api/v1/schemas/index.json" target="_blank" rel="noopener noreferrer" class="btn sm">index.json &nearr;</a>
            <button type="button" class="btn sm" data-sx-action="copy-ai-prompt">Copy AI Prompt</button>
            <button type="button" class="btn sm" data-sx-action="copy-index-url">Copy API URL</button>
            <a href="#api" class="btn sm">AI &amp; API Tab &rarr;</a>
          </div>
        </div>

        <div class="sx-stats-strip">
          <div class="stat-card"><div class="stat-label">Modules</div><div class="stat-val">${(st.modules ?? state.modules.length).toLocaleString()}</div><div class="stat-sub">Lazy JSON shards</div></div>
          <div class="stat-card"><div class="stat-label">Classes</div><div class="stat-val">${(st.classes ?? 0).toLocaleString()}</div><div class="stat-sub">${(st.entities ?? 0).toLocaleString()} entities · ${(st.vdata ?? 0).toLocaleString()} VData</div></div>
          <div class="stat-card"><div class="stat-label">Enums</div><div class="stat-val">${(st.enums ?? 0).toLocaleString()}</div><div class="stat-sub">Bitflags &amp; typed enums</div></div>
          <div class="stat-card"><div class="stat-label">Fields</div><div class="stat-val">${(st.fields ?? 0).toLocaleString()}</div><div class="stat-sub">${(st.typed_fields ?? 0).toLocaleString()} typed</div></div>
          <div class="stat-card"><div class="stat-label">Metadata</div><div class="stat-val">${(st.metadata_entries ?? 0).toLocaleString()}</div><div class="stat-sub">Reflection annotations</div></div>
        </div>

        ${popularCards ? `
          <div class="sx-section">
            <h2 class="sx-section-title">Popular Classes</h2>
            <div class="sx-quick-grid">${popularCards}</div>
          </div>` : ''}

        <div class="sx-section">
          <h2 class="sx-section-title">Modules (${state.modules.length})</h2>
          <div class="sx-mod-grid">${modCards}</div>
        </div>
      </div>`;
  }

  // ---------- Render: Deep Search Results ----------
  function renderDeepSearchResults() {
    const content = $('sxContent');
    const ds = state.deepScanStatus;
    if (!content || !ds) return;
    const pct = ds.total > 0 ? Math.round((ds.scanned / ds.total) * 100) : 100;

    content.innerHTML = `
      <div class="sx-detail">
        <div class="sx-breadcrumb">
          <a href="#schemas" data-sx-home="1">Schemas</a>
          <span>&rsaquo;</span>
          <span class="mono">Deep Search</span>
        </div>
        <div class="sx-deep-head">
          <h2>Results for <code class="sx-code-hl">${esc(state.query)}</code></h2>
          <div class="mono sx-deep-meta">
            ${ds.running ? `<span class="sx-mini-spin"></span> Scanning ${ds.scanned}/${ds.total} modules (${pct}%)` : `Scanned ${ds.total} modules`}
            &middot; <strong>${ds.results.length}${ds.results.length >= 400 ? '+' : ''}</strong> matches
          </div>
        </div>
        ${ds.running ? `<div class="sx-progress"><div class="sx-progress-bar" style="width:${pct}%"></div></div>` : ''}
        <div class="table-wrap sx-table-wrap">
          <table class="data-table sx-table">
            <thead><tr><th>Module</th><th>Type</th><th>Field / Member</th><th>Details</th></tr></thead>
            <tbody>
              ${ds.results.map((r) => `
                <tr class="sx-row-click" data-sx-nav="${esc(r.slug)}|${esc(r.kind)}|${esc(r.name)}|${esc(r.field || '')}">
                  <td class="mono-cell" style="color:var(--text-3);">${esc(r.module)}</td>
                  <td class="mono-cell"><a href="${esc(buildHash(r.slug, r.name, r.field))}" style="color:#fff;font-weight:600;">${esc(r.name)}</a></td>
                  <td class="mono-cell" style="color:var(--amber);">${esc(r.field || '(class)')}</td>
                  <td class="mono-cell" style="color:var(--sky);font-size:0.78rem;">
                    ${r.offset !== undefined ? `${hex(r.offset)} (${r.offset}) · ${esc(r.type || 'init-time')}` : esc(r.sub || r.badge || '')}
                  </td>
                </tr>`).join('') || `<tr><td colspan="4" class="sx-empty-cell">${ds.running ? 'Searching modules…' : 'No matching fields, metadata, or enum values found.'}</td></tr>`}
            </tbody>
          </table>
        </div>
      </div>`;
  }

  // ---------- Navigation & Detail Loading ----------
  async function navigateTo(slugOrMod, kindHint, name, field = null, pushHash = true) {
    if (!state.index) return;
    let modInfo = resolveModule(slugOrMod);
    let idxItem = modInfo ? findItem(name, modInfo.slug) : findItem(name);
    if (!idxItem && name) {
      idxItem = findItem(name);
      if (idxItem) modInfo = resolveModule(idxItem.slug);
    }
    const slug = idxItem ? idxItem.slug : (modInfo ? modInfo.slug : slugOrMod);
    const kind = idxItem ? idxItem.kind : (kindHint || 'c');

    state.selected = {
      slug,
      module: idxItem ? idxItem.module : (modInfo ? modInfo.name : slug),
      kind,
      name,
      field: field || null,
    };
    state.derivedExpanded = false;
    state.usedByExpanded = false;
    state.scopeOverride = null;
    state.expandedModules.add(slug);

    if (pushHash) {
      const targetHash = buildHash(slug, name, field);
      if (location.hash !== targetHash) history.pushState(null, '', targetHash);
    }

    updateMobileTitle(name);
    renderSidebarTree();

    const seq = ++state.renderSeq;
    const content = $('sxContent');
    if (content) {
      content.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Loading ${esc(slug)}.json…</span></div>`;
    }

    try {
      const modData = await fetchModule(slug);
      if (seq !== state.renderSeq) return;

      const cls = modData.classes?.[name];
      const en = modData.enums?.[name];
      if (cls) {
        state.selected.kind = 'c';
        state.selected.module = cls.module || state.selected.module;
        // If showing inherited, prefetch ancestor chain
        const chain = await loadAncestorChain(cls);
        if (seq !== state.renderSeq) return;
        renderClassDetail(cls, idxItem, chain);
      } else if (en) {
        state.selected.kind = 'e';
        state.selected.module = en.module || state.selected.module;
        renderEnumDetail(en, idxItem);
      } else {
        if (content) {
          content.innerHTML = `
            <div class="sx-error-card">
              <div class="pill amber">Not Found</div>
              <h2>${esc(name)}</h2>
              <p>Symbol was not found in <code>${esc(slug)}.json</code>.</p>
              <button type="button" class="btn primary" data-sx-home="1">Back to Overview</button>
            </div>`;
        }
      }
      if (field) {
        requestAnimationFrame(() => scrollToField(field));
      } else {
        const main = $('sxMain');
        if (main) main.scrollTop = 0;
      }
    } catch (err) {
      if (seq !== state.renderSeq) return;
      if (content) {
        content.innerHTML = `
          <div class="sx-error-card">
            <div class="pill rose">Load Failed</div>
            <h2>Could not load ${esc(slug)}.json</h2>
            <p>${esc(err.message)}</p>
            <button type="button" class="btn primary" data-sx-nav="${esc(slug)}|${esc(kind)}|${esc(name)}">Retry</button>
          </div>`;
      }
    }
  }

  async function loadAncestorChain(cls) {
    const chain = [];
    const seen = new Set([cls.name]);
    let curBase = cls.base;
    let prefSlug = resolveModule(cls.module)?.slug;
    let guard = 0;

    while (curBase && !seen.has(curBase) && guard < 16) {
      guard++;
      seen.add(curBase);
      const item = findItem(curBase, prefSlug);
      if (!item) {
        chain.push({ name: curBase, slug: null, module: null, data: null });
        break;
      }
      try {
        const modData = await fetchModule(item.slug);
        const baseCls = modData.classes?.[curBase] || null;
        chain.push({ name: curBase, slug: item.slug, module: item.module, data: baseCls });
        curBase = baseCls?.base || '';
        prefSlug = item.slug;
      } catch {
        chain.push({ name: curBase, slug: item.slug, module: item.module, data: null });
        break;
      }
    }
    return chain;
  }

  function getDeltaBadge(flags, clsName = '', clsModule = '') {
    const prevId = state.diffs?.prev_build || state.index?.prev_build_id || '';
    const prev = prevId ? ` vs ${esc(prevId)}` : '';
    if (state.diffsLoaded && state.diffs && clsName) {
      const cd = getClassDiff(clsName, clsModule);
      if (cd) {
        const cnt = (cd.shifted?.length || 0) + (cd.added?.length || 0) + (cd.removed?.length || 0);
        return `<span class="pill amber">Δ ${cnt ? `${cnt} change${cnt === 1 ? '' : 's'}` : 'size changed'}${prev}</span>`;
      }
      return `<span class="pill">unchanged${prev}</span>`;
    }
    if (flags & FLAG_NEW) return `<span class="pill emerald">new${prev}</span>`;
    if (flags & FLAG_SHIFTED) return `<span class="pill amber">shifted${prev}</span>`;
    return `<span class="pill">unchanged${prev}</span>`;
  }

  function findCounterpart(slug, kind, name) {
    if (!name || !slug) return null;
    const modKey = normModKey(slug);
    let targetSlug = null;
    let label = null;
    const candidates = [];

    if (modKey === 'client' && name.startsWith('C_')) {
      targetSlug = 'server';
      label = 'Server counterpart';
      candidates.push('C' + name.slice(2));
      candidates.push(name.slice(2));
    } else if (modKey === 'server' && name.startsWith('C') && !name.startsWith('C_')) {
      targetSlug = 'client';
      label = 'Client counterpart';
      candidates.push('C_' + name.slice(1));
    } else {
      return null;
    }

    for (const cand of candidates) {
      if (!cand || cand === name) continue;
      const list = state.lookupByName.get(cand);
      if (!list || !list.length) continue;
      const match = list.find((it) => it.slug === targetSlug && it.kind === kind);
      if (match) {
        return {
          slug: match.slug,
          module: match.module,
          kind: match.kind,
          name: match.name,
          label,
        };
      }
    }
    return null;
  }

  function formatAncestorMeta(anc) {
    const idx = anc.slug ? findItem(anc.name, anc.slug) : findItem(anc.name);
    const size = anc.data?.size || idx?.size || 0;
    const fieldCount = anc.data ? (anc.data.fields || []).length : (idx?.count ?? null);
    const parts = [];
    if (size > 0) parts.push(`${size} B`);
    if (fieldCount !== null && fieldCount !== undefined) parts.push(`${fieldCount}f`);
    return parts.length ? ` (${parts.join(' · ')})` : '';
  }

  function getMirrors(name, selfModule, itemMirrors) {
    const out = [];
    const seen = new Set([normModKey(selfModule)]);
    const add = (m) => {
      if (!m) return;
      const k = normModKey(m);
      if (seen.has(k)) return;
      seen.add(k);
      const modInfo = resolveModule(m);
      out.push({ module: modInfo ? modInfo.name : m, slug: modInfo ? modInfo.slug : k });
    };
    if (Array.isArray(itemMirrors)) itemMirrors.forEach(add);
    const xref = state.index?.cross_refs?.mirrors?.[name];
    if (Array.isArray(xref)) xref.forEach(add);
    return out;
  }

  function getRelatedDocs(name, itemDocs) {
    const out = [];
    const seen = new Set();
    const add = (d) => {
      if (!d) return;
      const key = typeof d === 'string' ? d : (d.id || d.filename || d.title);
      if (!key || seen.has(key)) return;
      seen.add(key);
      out.push(typeof d === 'string' ? { id: d, label: d.replace(/\.md$/i, '') } : { id: d.id || d.filename, label: d.title || d.filename || d.id });
    };
    if (Array.isArray(itemDocs)) itemDocs.forEach(add);
    const xref = state.index?.cross_refs?.docs?.[name];
    if (Array.isArray(xref)) xref.forEach(add);
    return out;
  }

  function classifyMetaTag(key) {
    const k = String(key || '');
    if (/^MNetwork/i.test(k)) {
      return {
        category: 'network',
        title: `Network metadata: ${k}`,
        style: 'background:rgba(56,189,248,0.16);border-color:rgba(56,189,248,0.45);color:#7dd3fc;',
      };
    }
    if (k === 'MNotSaved' || k === 'MSaveBehavior' || k === 'MKV3TransferSaveOpsForField' || k === 'MVDataPostSaveFixupFn') {
      return {
        category: 'save',
        title: k === 'MNotSaved'
          ? 'Serialization: field excluded from save/restore snapshots'
          : `Serialization metadata: ${k}`,
        style: 'background:rgba(245,158,11,0.14);border-color:rgba(245,158,11,0.42);color:#fbbf24;',
      };
    }
    if (k === 'MPhysPtr' || k === 'MEntityAllowsPortraitWorldSpawn' || /^MVData/i.test(k)) {
      return {
        category: 'runtime',
        title: `Runtime/entity metadata: ${k}`,
        style: 'background:rgba(16,185,129,0.14);border-color:rgba(16,185,129,0.40);color:#6ee7b7;',
      };
    }
    if (k === 'MKV3TransferName' || k === 'MGetKV3ClassDefaults' || k === 'MCustomFGDMetadata' || k === 'MFgdFromSchemaCompletelySkipField' || k === 'MPulseFGDSkipField') {
      return {
        category: 'schema',
        title: `Schema/KV3 metadata: ${k}`,
        style: 'background:rgba(167,139,250,0.13);border-color:rgba(167,139,250,0.35);color:#c4b5fd;',
      };
    }
    return {
      category: 'default',
      title: `Filter by metadata:${k}`,
      style: '',
    };
  }

  function renderMetaPills(metaArr) {
    if (!Array.isArray(metaArr) || !metaArr.length) return '';
    return metaArr.map(([k, v]) => {
      const label = v !== undefined && v !== null && String(v) !== '' ? `${k}=${v}` : `${k}`;
      const info = classifyMetaTag(k);
      const styleAttr = info.style ? ` style="${info.style}"` : '';
      return `<button type="button" class="sx-meta-tag" data-sx-set-query="metadata:${esc(k)}" data-sx-meta-cat="${info.category}"${styleAttr} title="${esc(info.title)} — click to filter metadata:${esc(k)}">${esc(label)}</button>`;
    }).join('');
  }

  function renderClassDiffCard(diffEntry) {
    if (!diffEntry) return '';
    const prevBuild = state.diffs?.prev_build || '27215354';
    const newBuild = state.diffs?.new_build || state.index?.build_id || '27459479';
    const shifted = Array.isArray(diffEntry.shifted) ? diffEntry.shifted : [];
    const added = Array.isArray(diffEntry.added) ? diffEntry.added : [];
    const removed = Array.isArray(diffEntry.removed) ? diffEntry.removed : [];
    const sizeDelta = (Number(diffEntry.size_new) || 0) - (Number(diffEntry.size_old) || 0);
    const sizeLine = sizeDelta !== 0
      ? `<span class="mono" style="font-size:0.78rem;color:var(--amber);">Size: ${esc(hex(diffEntry.size_old))} &rarr; ${esc(hex(diffEntry.size_new))} (${esc(formatDeltaHex(sizeDelta))})</span>`
      : '';

    const items = [];
    for (const [fn, oldOff, newOff, delta] of shifted) {
      items.push(`<div class="mono" style="font-size:0.78rem;color:var(--amber);"><span style="color:#fff;">${esc(fn)}</span>: ${esc(hex(oldOff))} &rarr; ${esc(hex(newOff))} (${esc(formatDeltaHex(delta))})</div>`);
    }
    for (const [fn, newOff] of added) {
      items.push(`<div class="mono" style="font-size:0.78rem;color:var(--emerald);">+ <span style="color:#fff;">${esc(fn)}</span>: ${esc(hex(newOff))}</div>`);
    }
    for (const [fn, oldOff] of removed) {
      items.push(`<div class="mono" style="font-size:0.78rem;color:var(--rose);">&minus; <span style="color:var(--text-2);text-decoration:line-through;">${esc(fn)}</span>: ${esc(hex(oldOff))}</div>`);
    }

    return `
      <div class="sx-xref-card" style="border-color:rgba(245,158,11,0.35);">
        <div class="sx-xref-row">
          <span class="sx-xref-label" style="color:var(--amber);">Build Diff</span>
          <div class="sx-xref-vals" style="flex-direction:column;align-items:flex-start;gap:4px;">
            <div style="display:flex;flex-wrap:wrap;gap:8px;align-items:center;">
              <span class="pill amber">${esc(prevBuild)} &rarr; ${esc(newBuild)}</span>
              ${sizeLine}
              ${shifted.length ? `<span class="pill">${shifted.length} shifted</span>` : ''}
              ${added.length ? `<span class="pill emerald">${added.length} added</span>` : ''}
              ${removed.length ? `<span class="pill rose">${removed.length} removed</span>` : ''}
            </div>
            ${items.join('')}
          </div>
        </div>
      </div>`;
  }

  // ---------- Render: Class Detail ----------
  function renderClassDetail(cls, idxItem, chain) {
    const content = $('sxContent');
    if (!content) return;
    const modInfo = resolveModule(cls.module);
    const slug = modInfo ? modInfo.slug : state.selected.slug;
    const flags = idxItem ? idxItem.flags : 0;

    // Collect declared & inherited fields
    const declaredFields = (cls.fields || []).map((f) => ({ ...f, _owner: cls.name }));
    const inheritedFields = [];
    if (chain.length) {
      for (let i = chain.length - 1; i >= 0; i--) {
        const anc = chain[i];
        if (!anc.data) continue;
        for (const f of anc.data.fields || []) {
          inheritedFields.push({ ...f, _owner: anc.name, _ownerSlug: anc.slug });
        }
      }
    }

    const isEmptySubclass = declaredFields.length === 0 && Boolean(cls.base) && inheritedFields.length > 0;
    const effectiveShowInherited = state.scopeOverride === 'inherited'
      ? true
      : (state.scopeOverride === 'declared'
        ? false
        : (state.showInherited || isEmptySubclass));
    const autoInheritedActive = isEmptySubclass && state.scopeOverride === null && !state.showInherited;

    // Store active detail for copy/toggle actions
    state._activeDetail = { kind: 'c', data: cls, idxItem, chain, slug, effectiveShowInherited };

    const classDiff = getClassDiff(cls.name, cls.module);
    const shiftedMap = new Map();
    const addedSet = new Set();
    if (classDiff) {
      for (const [fn, oldOff, newOff, delta] of classDiff.shifted || []) {
        shiftedMap.set(fn, { oldOff, newOff, delta });
      }
      for (const [fn] of classDiff.added || []) {
        addedSet.add(fn);
      }
    }

    let fieldsToDisplay = declaredFields;
    if (effectiveShowInherited && chain.length) {
      fieldsToDisplay = [...inheritedFields, ...declaredFields].sort((a, b) => (a.o - b.o));
    }

    // Build rows with optional padding/alignment rows
    const rowHtml = [];
    let prevEnd = null;
    for (let i = 0; i < fieldsToDisplay.length; i++) {
      const f = fieldsToDisplay[i];
      const off = Number(f.o) || 0;
      if (state.showPadding && prevEnd !== null && off > prevEnd) {
        const gap = off - prevEnd;
        rowHtml.push(`
          <tr class="sx-pad-row">
            <td class="mono-cell">+${hex(prevEnd)}..${hex(off - 1)}</td>
            <td colspan="3" class="mono-cell">${gap} B pad / alignment gap</td>
          </tr>`);
      }

      const isDeepField = state.selected.field && state.selected.field.toLowerCase() === String(f.n).toLowerCase();
      const ownerTag = effectiveShowInherited && f._owner && f._owner !== cls.name
        ? `<a href="${esc(buildHash(f._ownerSlug || slug, f._owner))}" class="sx-owner-tag" data-sx-nav="${esc(f._ownerSlug || slug)}|c|${esc(f._owner)}">${esc(f._owner)}</a>`
        : '';
      const metaHtml = renderMetaPills(f.m);
      const netMeta = resolveFieldNetMeta(f._owner || cls.name, f._ownerSlug || slug, f.n);
      const netBadge = netMeta
        ? `<span class="mono" style="font-size:0.65rem;padding:1px 5px;border-radius:4px;background:rgba(16,185,129,0.15);border:1px solid rgba(16,185,129,0.42);color:#6ee7b7;letter-spacing:0.03em;" title="Networked field override extracted from binary">NET</span>`
        : '';
      const netMetaHtml = renderNetMetaDetails(netMeta);
      const combinedMetaHtml = metaHtml + netMetaHtml;
      const isOwnField = !f._owner || f._owner === cls.name;
      const shiftInfo = isOwnField ? shiftedMap.get(f.n) : null;
      const isAddedField = isOwnField && addedSet.has(f.n);
      const diffBadge = shiftInfo
        ? `<span class="mono" style="font-size:0.68rem;padding:1px 5px;border-radius:4px;background:rgba(245,158,11,0.16);border:1px solid rgba(245,158,11,0.4);color:#fbbf24;" title="Shifted from ${esc(hex(shiftInfo.oldOff))} to ${esc(hex(shiftInfo.newOff))}">Δ ${esc(formatDeltaHex(shiftInfo.delta))}</span>`
        : (isAddedField
          ? `<span class="mono" style="font-size:0.68rem;padding:1px 5px;border-radius:4px;background:rgba(16,185,129,0.16);border:1px solid rgba(16,185,129,0.4);color:#6ee7b7;" title="Added in build ${esc(state.diffs?.new_build || '')}">NEW</span>`
          : '');

      rowHtml.push(`
        <tr id="sx-field-${esc(f.n)}" class="sx-field-row ${isDeepField ? 'sx-highlight' : ''}">
          <td class="mono-cell sx-col-off">
            <button type="button" class="sx-off-btn" data-sx-set-query="offset:${esc(hex(off))}" title="Search all fields at offset ${esc(hex(off))}">${esc(hex(off))}</button>
            <span class="sx-off-dec">${off}</span>
          </td>
          <td class="sx-col-name">
            <div class="sx-field-name-row">
              <a href="${esc(buildHash(slug, cls.name, f.n))}" class="mono sx-field-name" data-sx-copy="${esc(location.origin + location.pathname + buildHash(slug, cls.name, f.n))}" data-sx-copy-label="Field link copied">${esc(f.n)}</a>
              ${netBadge}
              ${diffBadge}
              ${ownerTag}
            </div>
            ${combinedMetaHtml ? `<div class="sx-field-meta">${combinedMetaHtml}</div>` : ''}
          </td>
          <td class="mono-cell sx-col-type">${renderLinkedType(f.t, slug)}</td>
          <td class="sx-col-act">
            <button type="button" class="btn sm sx-copy-btn" data-sx-copy="${esc(hex(off))}" data-sx-copy-label="Copied ${esc(hex(off))}">Copy</button>
          </td>
        </tr>`);

      const sz = estimateTypeSize(f.t, slug);
      prevEnd = sz !== null ? off + sz : null;
    }

    if (state.showPadding && prevEnd !== null && cls.size > prevEnd) {
      const tail = cls.size - prevEnd;
      rowHtml.push(`
        <tr class="sx-pad-row">
          <td class="mono-cell">+${hex(prevEnd)}..${hex(cls.size - 1)}</td>
          <td colspan="3" class="mono-cell">${tail} B trailing struct padding</td>
        </tr>`);
    }

    const derived = Array.isArray(cls.derived) ? cls.derived : [];
    const derivedShown = state.derivedExpanded ? derived : derived.slice(0, CROSS_REF_LIMIT);
    const usedBy = Array.isArray(cls.used_by) ? cls.used_by : [];
    const usedByShown = state.usedByExpanded ? usedBy : usedBy.slice(0, CROSS_REF_LIMIT);
    const mirrors = getMirrors(cls.name, cls.module, cls.also_in);
    const counterpart = findCounterpart(slug, 'c', cls.name);
    const docs = getRelatedDocs(cls.name, cls.docs);
    const clsMeta = renderMetaPills(cls.meta);
    const baseItem = cls.base ? findItem(cls.base, slug) : null;

    content.innerHTML = `
      <div class="sx-detail">
        <div class="sx-breadcrumb">
          <a href="#schemas" data-sx-home="1">Schemas</a>
          <span>&rsaquo;</span>
          <a href="#schemas" data-sx-set-query="module:${esc(slug)}">${esc(cls.module)}</a>
          <span>&rsaquo;</span>
          <span class="mono sx-bc-cur">${esc(cls.name)}</span>
        </div>

        <div class="sx-detail-head">
          <div>
            <div class="sx-title-row">
              <span class="sx-kind ${flags & FLAG_ENTITY ? 'ent' : (flags & FLAG_VDATA ? 'vd' : 'c')}">${flags & FLAG_ENTITY ? 'ENTITY' : (flags & FLAG_VDATA ? 'VDATA' : 'CLASS')}</span>
              <h1 class="mono">${esc(cls.name)}</h1>
            </div>
            <div class="sx-meta-strip">
              <span class="pill amber">${esc(cls.module)}</span>
              <span class="pill">${cls.size} B (${esc(hex(cls.size))})</span>
              ${cls.align ? `<span class="pill">align ${cls.align}</span>` : ''}
              ${getDeltaBadge(flags, cls.name, cls.module)}
              <span class="pill sky">${fieldsToDisplay.length} ${effectiveShowInherited ? 'total' : 'declared'} fields</span>
            </div>
            ${clsMeta ? `<div class="sx-class-meta">${clsMeta}</div>` : ''}
          </div>
          <div class="sx-actions">
            <button type="button" class="btn sm primary" data-sx-action="copy-cpp">Copy C++ Struct</button>
            <button type="button" class="btn sm" data-sx-action="copy-json">Copy JSON</button>
            <button type="button" class="btn sm" data-sx-action="copy-link">Copy Link</button>
          </div>
        </div>

        ${renderClassDiffCard(classDiff)}

        ${(chain.length || derived.length || usedBy.length || mirrors.length || counterpart || docs.length) ? `
          <div class="sx-xref-card">
            ${chain.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Inherits</span>
                <div class="sx-xref-vals">
                  <span class="mono sx-chain-self">${esc(cls.name)}</span>
                  ${chain.map((a) => {
                    const metaTxt = formatAncestorMeta(a);
                    return `
                    <span class="sx-chain-sep">&rarr;</span>
                    ${a.slug
                      ? `<a href="${esc(buildHash(a.slug, a.name))}" class="sx-xref-chip mono" data-sx-nav="${esc(a.slug)}|c|${esc(a.name)}">${esc(a.name)}${metaTxt ? `<span class="sx-chain-meta">${esc(metaTxt)}</span>` : ''}</a>`
                      : `<span class="sx-xref-chip muted mono">${esc(a.name)}${metaTxt ? `<span class="sx-chain-meta">${esc(metaTxt)}</span>` : ''}</span>`}`;
                  }).join('')}
                </div>
              </div>` : ''}
            ${counterpart ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">${esc(counterpart.label)}</span>
                <div class="sx-xref-vals">
                  <a href="${esc(buildHash(counterpart.slug, counterpart.name))}" class="sx-xref-chip counterpart mono" data-sx-nav="${esc(counterpart.slug)}|${esc(counterpart.kind)}|${esc(counterpart.name)}">${esc(counterpart.label)}: ${esc(counterpart.name)}</a>
                </div>
              </div>` : ''}
            ${mirrors.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Also in</span>
                <div class="sx-xref-vals">
                  ${mirrors.map((m) => `
                    <a href="${esc(buildHash(m.slug, cls.name))}" class="sx-xref-chip mirror mono" data-sx-nav="${esc(m.slug)}|c|${esc(cls.name)}">${esc(m.module)}</a>`).join('')}
                </div>
              </div>` : ''}
            ${docs.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Related Docs</span>
                <div class="sx-xref-vals">
                  ${docs.map((d) => `
                    <button type="button" class="sx-xref-chip doc" data-sx-doc="${esc(d.id)}">${esc(d.label)} &nearr;</button>`).join('')}
                </div>
              </div>` : ''}
            ${derived.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Derived (${derived.length})</span>
                <div class="sx-xref-vals">
                  ${derivedShown.map((dn) => {
                    const di = findItem(dn, slug);
                    return di
                      ? `<a href="${esc(buildHash(di.slug, di.name))}" class="sx-xref-chip mono" data-sx-nav="${esc(di.slug)}|c|${esc(di.name)}">${esc(dn)}</a>`
                      : `<span class="sx-xref-chip muted mono">${esc(dn)}</span>`;
                  }).join('')}
                  ${derived.length > CROSS_REF_LIMIT ? `<button type="button" class="sx-xref-more" data-sx-action="toggle-derived">${state.derivedExpanded ? 'Show less' : `Show all ${derived.length}`}</button>` : ''}
                </div>
              </div>` : ''}
            ${usedBy.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Used by (${usedBy.length})</span>
                <div class="sx-xref-vals">
                  ${usedByShown.map((un) => {
                    const ui = findItem(un, slug);
                    return ui
                      ? `<a href="${esc(buildHash(ui.slug, ui.name))}" class="sx-xref-chip mono" data-sx-nav="${esc(ui.slug)}|${esc(ui.kind)}|${esc(ui.name)}">${esc(un)}</a>`
                      : `<span class="sx-xref-chip muted mono">${esc(un)}</span>`;
                  }).join('')}
                  ${usedBy.length > CROSS_REF_LIMIT ? `<button type="button" class="sx-xref-more" data-sx-action="toggle-usedby">${state.usedByExpanded ? 'Show less' : `Show all ${usedBy.length}`}</button>` : ''}
                </div>
              </div>` : ''}
          </div>` : ''}

        <div class="sx-table-toolbar">
          <div class="sx-segmented" role="tablist" aria-label="Field scope">
            <button type="button" class="${!effectiveShowInherited ? 'active' : ''}" data-sx-action="scope-declared">Declared here (${declaredFields.length})</button>
            <button type="button" class="${effectiveShowInherited ? 'active' : ''}" data-sx-action="scope-inherited">With inherited${chain.length ? ` (${inheritedFields.length + declaredFields.length})` : ' (0)'}</button>
          </div>
          <label class="sx-toggle">
            <input type="checkbox" ${state.showPadding ? 'checked' : ''} data-sx-action="toggle-padding" />
            <span>Show Padding</span>
          </label>
        </div>

        ${autoInheritedActive ? `
          <div class="sx-info-banner" role="status">
            <span>0 declared fields in this class &mdash; showing <strong>${inheritedFields.length}</strong> inherited fields from ${baseItem
              ? `<a href="${esc(buildHash(baseItem.slug, cls.base))}" class="mono sx-type-link" data-sx-nav="${esc(baseItem.slug)}|c|${esc(cls.base)}">${esc(cls.base)}</a>`
              : `<span class="mono">${esc(cls.base)}</span>`}</span>
            <button type="button" class="btn sm sx-banner-btn" data-sx-action="scope-declared">Declared here</button>
          </div>` : ''}

        <div class="table-wrap sx-table-wrap">
          <table class="data-table sx-table">
            <thead>
              <tr>
                <th class="sx-col-off">Offset</th>
                <th class="sx-col-name">Field</th>
                <th class="sx-col-type">Type</th>
                <th class="sx-col-act"></th>
              </tr>
            </thead>
            <tbody>
              ${rowHtml.join('') || `<tr><td colspan="4" class="sx-empty-cell">No fields declared directly in this class.</td></tr>`}
            </tbody>
          </table>
        </div>

        ${renderEntityIoSections(cls.name, slug)}
      </div>`;

    // Wire checkbox change properly (click already handled above? avoid double toggle)
    const padChk = content.querySelector('input[data-sx-action="toggle-padding"]');
    if (padChk) {
      padChk.removeAttribute('data-sx-action');
      padChk.addEventListener('change', (ev) => {
        state.showPadding = !!ev.target.checked;
        renderClassDetail(cls, idxItem, chain);
      });
    }
  }

  // ---------- Render: Enum Detail ----------
  function renderEnumDetail(en, idxItem) {
    const content = $('sxContent');
    if (!content) return;
    const modInfo = resolveModule(en.module);
    const slug = modInfo ? modInfo.slug : state.selected.slug;
    const flags = idxItem ? idxItem.flags : 0;
    const under = enumUnderlyingType(en.size, en.is_flags);

    state._activeDetail = { kind: 'e', data: en, idxItem, chain: [], slug };

    const mirrors = getMirrors(en.name, en.module, en.also_in);
    const counterpart = findCounterpart(slug, 'e', en.name);
    const docs = getRelatedDocs(en.name, en.docs);
    const usedBy = Array.isArray(en.used_by) ? en.used_by : [];
    const usedByShown = state.usedByExpanded ? usedBy : usedBy.slice(0, CROSS_REF_LIMIT);
    const enMeta = renderMetaPills(en.meta);
    const members = Array.isArray(en.members) ? en.members : [];

    content.innerHTML = `
      <div class="sx-detail">
        <div class="sx-breadcrumb">
          <a href="#schemas" data-sx-home="1">Schemas</a>
          <span>&rsaquo;</span>
          <a href="#schemas" data-sx-set-query="module:${esc(slug)}">${esc(en.module)}</a>
          <span>&rsaquo;</span>
          <span class="mono sx-bc-cur">${esc(en.name)}</span>
        </div>

        <div class="sx-detail-head">
          <div>
            <div class="sx-title-row">
              <span class="sx-kind e">ENUM</span>
              <h1 class="mono">${esc(en.name)}</h1>
            </div>
            <div class="sx-meta-strip">
              <span class="pill amber">${esc(en.module)}</span>
              <span class="pill sky">${esc(under)} (${en.size || 4} B)</span>
              ${en.is_flags ? `<span class="pill emerald">flags</span>` : ''}
              ${getDeltaBadge(flags)}
              <span class="pill">${members.length} members</span>
            </div>
            ${enMeta ? `<div class="sx-class-meta">${enMeta}</div>` : ''}
          </div>
          <div class="sx-actions">
            <button type="button" class="btn sm primary" data-sx-action="copy-cpp">Copy C++ enum class</button>
            <button type="button" class="btn sm" data-sx-action="copy-json">Copy JSON</button>
            <button type="button" class="btn sm" data-sx-action="copy-link">Copy Link</button>
          </div>
        </div>

        ${(mirrors.length || counterpart || docs.length || usedBy.length) ? `
          <div class="sx-xref-card">
            ${counterpart ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">${esc(counterpart.label)}</span>
                <div class="sx-xref-vals">
                  <a href="${esc(buildHash(counterpart.slug, counterpart.name))}" class="sx-xref-chip counterpart mono" data-sx-nav="${esc(counterpart.slug)}|${esc(counterpart.kind)}|${esc(counterpart.name)}">${esc(counterpart.label)}: ${esc(counterpart.name)}</a>
                </div>
              </div>` : ''}
            ${mirrors.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Also in</span>
                <div class="sx-xref-vals">
                  ${mirrors.map((m) => `
                    <a href="${esc(buildHash(m.slug, en.name))}" class="sx-xref-chip mirror mono" data-sx-nav="${esc(m.slug)}|e|${esc(en.name)}">${esc(m.module)}</a>`).join('')}
                </div>
              </div>` : ''}
            ${docs.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Related Docs</span>
                <div class="sx-xref-vals">
                  ${docs.map((d) => `
                    <button type="button" class="sx-xref-chip doc" data-sx-doc="${esc(d.id)}">${esc(d.label)} &nearr;</button>`).join('')}
                </div>
              </div>` : ''}
            ${usedBy.length ? `
              <div class="sx-xref-row">
                <span class="sx-xref-label">Used by (${usedBy.length})</span>
                <div class="sx-xref-vals">
                  ${usedByShown.map((un) => {
                    const ui = findItem(un, slug);
                    return ui
                      ? `<a href="${esc(buildHash(ui.slug, ui.name))}" class="sx-xref-chip mono" data-sx-nav="${esc(ui.slug)}|${esc(ui.kind)}|${esc(ui.name)}">${esc(un)}</a>`
                      : `<span class="sx-xref-chip muted mono">${esc(un)}</span>`;
                  }).join('')}
                  ${usedBy.length > CROSS_REF_LIMIT ? `<button type="button" class="sx-xref-more" data-sx-action="toggle-usedby">${state.usedByExpanded ? 'Show less' : `Show all ${usedBy.length}`}</button>` : ''}
                </div>
              </div>` : ''}
          </div>` : ''}

        <div class="table-wrap sx-table-wrap">
          <table class="data-table sx-table">
            <thead>
              <tr>
                <th>Name</th>
                <th>Decimal</th>
                <th>Hex</th>
                <th class="sx-col-act"></th>
              </tr>
            </thead>
            <tbody>
              ${members.map((m) => {
                const isDeep = state.selected.field && state.selected.field.toLowerCase() === String(m.n).toLowerCase();
                const mh = renderMetaPills(m.m);
                return `
                  <tr id="sx-field-${esc(m.n)}" class="sx-field-row ${isDeep ? 'sx-highlight' : ''}">
                    <td>
                      <div class="mono sx-field-name">${esc(m.n)}</div>
                      ${mh ? `<div class="sx-field-meta">${mh}</div>` : ''}
                    </td>
                    <td class="mono-cell" style="color:var(--amber);">
                      <button type="button" class="sx-off-btn" data-sx-set-query="enumvalue:${esc(m.v)}" title="Search enums with value ${esc(m.v)}">${esc(m.v)}</button>
                    </td>
                    <td class="mono-cell" style="color:var(--sky);">${esc(hexEnum(m.v, en.size))}</td>
                    <td class="sx-col-act">
                      <button type="button" class="btn sm sx-copy-btn" data-sx-copy="${esc(m.v)}" data-sx-copy-label="Copied ${esc(m.v)}">Copy</button>
                    </td>
                  </tr>`;
              }).join('') || `<tr><td colspan="4" class="sx-empty-cell">No enum members.</td></tr>`}
            </tbody>
          </table>
        </div>
      </div>`;
  }

  function handleDetailAction(act) {
    if (act === 'copy-index-url') {
      const base = location.href.split('#')[0].split('?')[0].replace(/\/?$/, '/');
      copy(`${base}api/v1/schemas/index.json`, 'Schema index URL copied');
      return;
    }
    if (act === 'copy-ai-prompt') {
      const base = location.href.split('#')[0].split('?')[0].replace(/\/?$/, '/');
      const idx = state.index || {};
      const st = idx.stats || {};
      const prompt = [
        `CS2 SchemaSystem Explorer API (Build ${idx.build_id || '27459479'}, Patch ${idx.patch || '1.42.0.2'}):`,
        `- Master index (${st.modules || 25} modules, ${st.classes || 4611} classes, ${st.enums || 1039} enums): ${base}api/v1/schemas/index.json`,
        `- Per-module shards (real binary-proven types, metadata, bases, used_by): ${base}api/v1/schemas/<slug>.json (e.g. client.json, server.json, engine2.json)`,
        `- Always fetch index.json first, then only the module shard you need. Cite exact offsets & module names.`,
      ].join('\n');
      copy(prompt, 'AI prompt copied');
      return;
    }
    const d = state._activeDetail;
    if (!d) return;

    if (act === 'copy-json') {
      copy(JSON.stringify(d.data, null, 2), `${d.data.name} JSON copied`);
      return;
    }
    if (act === 'copy-link') {
      const url = location.href.split('#')[0] + buildHash(d.slug, d.data.name, state.selected?.field);
      copy(url, 'Deep link copied');
      return;
    }
    if (act === 'copy-cpp') {
      if (d.kind === 'e') {
        copy(generateCppEnum(d.data), `C++ enum class ${d.data.name} copied`);
      } else {
        let fields = (d.data.fields || []).map((f) => ({ ...f, _owner: d.data.name }));
        if (d.effectiveShowInherited && d.chain.length) {
          const inh = [];
          for (let i = d.chain.length - 1; i >= 0; i--) {
            const anc = d.chain[i];
            if (!anc.data) continue;
            for (const f of anc.data.fields || []) inh.push({ ...f, _owner: anc.name });
          }
          fields = [...inh, ...fields].sort((a, b) => a.o - b.o);
        }
        copy(generateCppClass(d.data, fields), `C++ struct ${d.data.name} copied`);
      }
      return;
    }
    if (act === 'scope-declared') {
      state.showInherited = false;
      state.scopeOverride = 'declared';
      renderClassDetail(d.data, d.idxItem, d.chain);
      return;
    }
    if (act === 'scope-inherited') {
      state.showInherited = true;
      state.scopeOverride = 'inherited';
      renderClassDetail(d.data, d.idxItem, d.chain);
      return;
    }
    if (act === 'toggle-derived') {
      state.derivedExpanded = !state.derivedExpanded;
      renderClassDetail(d.data, d.idxItem, d.chain);
      return;
    }
    if (act === 'toggle-usedby') {
      state.usedByExpanded = !state.usedByExpanded;
      renderClassDetail(d.data, d.idxItem, d.chain);
    }
  }

  function scrollToField(fieldName) {
    const el = document.getElementById(`sx-field-${fieldName}`);
    if (el) {
      el.scrollIntoView({ behavior: 'smooth', block: 'center' });
      el.classList.add('sx-highlight');
    }
  }

  function applyPendingOrOverview() {
    const route = state.pendingRoute;
    state.pendingRoute = null;
    if (route && route.name) {
      navigateTo(route.slug, null, route.name, route.field, false);
      return;
    }
    if (route && route.slug) {
      state.expandedModules.add(route.slug);
      setQuery(`module:${route.slug}`, false);
      renderOverview();
      return;
    }
    const pq = parseQuery(state.query);
    if (hasDeepOperator(pq)) renderDeepSearchResults();
    else if (!state.selected) renderOverview();
  }

  // ---------- Public API ----------
  const api = {
    configure(opts = {}) {
      if (typeof opts.onOpenDoc === 'function') state.onOpenDoc = opts.onOpenDoc;
      if (typeof opts.toast === 'function') state.toastFn = opts.toast;
      if (typeof opts.copy === 'function') state.copyFn = opts.copy;
    },

    async open(routeInput = null) {
      ensureScaffold();
      const route = typeof routeInput === 'string' ? parseHash(routeInput) : (routeInput || parseHash(location.hash));
      if (route && (route.slug || route.name)) {
        state.pendingRoute = route;
      }

      if (!state.index) {
        const [idx] = await Promise.all([loadIndex(false), loadDiffs(), loadEntityIo(), loadNetworkMeta()]);
        if (!idx) return;
        renderFilterPills();
        renderSidebarTree();
      } else {
        if (!state.diffsLoaded) {
          loadDiffs().then(() => {
            renderFilterPills();
            if (!state.selected && !hasDeepOperator(parseQuery(state.query))) renderOverview();
          });
        }
        if (!state.entityIoLoaded) {
          loadEntityIo().then(() => {
            if (state._activeDetail && state._activeDetail.kind === 'c') {
              renderClassDetail(state._activeDetail.data, state._activeDetail.idxItem, state._activeDetail.chain);
            }
          });
        }
        if (!state.networkMetaLoaded) {
          loadNetworkMeta().then(() => {
            renderFilterPills();
            if (state.filter === 'networked') renderSidebarTree();
            if (state._activeDetail && state._activeDetail.kind === 'c') {
              renderClassDetail(state._activeDetail.data, state._activeDetail.idxItem, state._activeDetail.chain);
            }
          });
        }
      }
      state.initialized = true;
      applyPendingOrOverview();
    },

    handleHash(hashStr) {
      const route = parseHash(hashStr);
      if (!route) return false;
      this.open(route);
      return true;
    },

    focusSearch() {
      ensureScaffold();
      const inp = $('sxSearch');
      if (inp) {
        if (window.innerWidth <= 960) setSidebarOpen(true);
        inp.focus();
        inp.select();
        return true;
      }
      return false;
    },

    toggleSidebar() {
      ensureScaffold();
      setSidebarOpen(!state.sidebarOpen);
      return state.sidebarOpen;
    },

    closeSidebar() {
      setSidebarOpen(false);
    },

    parseHash,
  };

  window.CS2SchemaExplorer = api;
})();
