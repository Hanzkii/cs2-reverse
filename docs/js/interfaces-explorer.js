/* ==========================================================================
   cs2-reverse — Interfaces & VTables Explorer
   Lazy-loads api/v1/interfaces.json, api/v1/vtables.json (curated overlay),
   and sharded RTTI vtable DB under api/v1/vtables/ (index.json + <slug>.json).
   Zero external dependencies.
   ========================================================================== */
(() => {
  'use strict';

  const PAGE_SIZE = 60;
  const VT_PAGE_SIZE = 40;
  const DEFAULT_IMAGE_BASE = 0x180000000n;
  const CURATED_KEY = '__curated__';

  const state = {
    initialized: false,
    loading: false,
    error: null,
    mode: 'interfaces', // 'interfaces' | 'vtables'
    ifData: null,
    curatedVtData: null,
    curatedByModClass: new Map(),
    curatedByModRva: new Map(),
    vtIndex: null,
    vtShardCache: {}, // slug -> normalized array of vtable objects
    vtShardLoading: null, // slug currently loading
    vtShardError: null,
    ifBinaries: [],
    ifCounts: {},
    ifSearch: '',
    ifBinary: 'all',
    ifPage: 0,
    vtModule: 'client', // shard slug or CURATED_KEY
    vtSearch: '',
    vtSort: 'class', // 'class' | 'slots' | 'rva'
    vtPage: 0,
    vtExpanded: new Set(), // keys `${module}:${rva}`
    vtSlotSort: { col: 'slot', dir: 1 },
  };

  const esc = (s) =>
    String(s ?? '').replace(/[&<>"']/g, (c) => ({
      '&': '&amp;',
      '<': '&lt;',
      '>': '&gt;',
      '"': '&quot;',
      "'": '&#39;',
    }[c]));

  function showToast(msg) {
    const el = document.getElementById('toast');
    if (!el) return;
    el.textContent = msg;
    el.classList.add('show');
    clearTimeout(showToast._t);
    showToast._t = setTimeout(() => el.classList.remove('show'), 2200);
  }

  function copyText(text, label = 'Copied to clipboard') {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(() => showToast(label)).catch(() => fallbackCopy(text, label));
    } else {
      fallbackCopy(text, label);
    }
  }

  function fallbackCopy(text, label) {
    try {
      const ta = document.createElement('textarea');
      ta.value = text;
      ta.style.position = 'fixed';
      ta.style.opacity = '0';
      document.body.appendChild(ta);
      ta.select();
      document.execCommand('copy');
      ta.remove();
    } catch (_) {
      // ignore
    }
    showToast(label);
  }

  function hexOffset(slot) {
    const n = Number(slot);
    if (!Number.isFinite(n) || n < 0) return '-';
    return `0x${(n * 8).toString(16).toUpperCase().padStart(2, '0')}`;
  }

  function formatRva(rvaInt) {
    const n = Number(rvaInt);
    if (!Number.isFinite(n) || n < 0) return '-';
    return `0x${n.toString(16).toUpperCase().padStart(8, '0')}`;
  }

  function formatVaFromRva(rvaInt) {
    const n = Number(rvaInt);
    if (!Number.isFinite(n) || n < 0) return '-';
    try {
      return `0x${(DEFAULT_IMAGE_BASE + BigInt(n)).toString(16).toUpperCase()}`;
    } catch (_) {
      return '-';
    }
  }

  function parseHexInt(val) {
    if (typeof val === 'number') return val;
    const s = String(val || '0').trim();
    const n = parseInt(s, 16);
    return Number.isFinite(n) ? n : 0;
  }

  function buildGetInterfaceSnippet(item) {
    const bin = item.binary || 'client.dll';
    const tok = item.token || '';
    const va = item.fn_va && item.fn_va !== '0x0' ? ` // fn_va ${item.fn_va}` : '';
    return `auto* pIface = GetInterface<void>("${bin}", "${tok}");${va}`;
  }

  function buildVTableCppStub(vt) {
    const cls = vt.class || 'UnknownClass';
    const safeCls = cls.replace(/[^A-Za-z0-9_]/g, '_');
    const bases = Array.isArray(vt.bases) ? vt.bases : [];
    const inheritance = bases.length ? ` : public ${bases[0]}` : '';
    const totalSlots = vt.total_slots ?? (vt.slots ? vt.slots.length : 0);
    const lines = [
      `// ${vt.binary} @ ${vt.vtable_va} (RVA ${vt.vtable_rva})`,
      `// Total VTable slots: ${totalSlots} (${totalSlots * 8} bytes)`,
    ];
    if (bases.length) {
      lines.push(`// Bases: ${bases.join(' -> ')}`);
    }
    if (vt.description) {
      lines.push(`// ${vt.description}`);
    }
    lines.push(`class ${safeCls}${inheritance} {`, 'public:');

    const curatedMap = new Map();
    for (const ks of vt.key_slots || []) {
      curatedMap.set(Number(ks.slot), ks);
    }

    if (vt.slots && vt.slots.length) {
      for (let i = 0; i < vt.slots.length; i++) {
        const sRva = vt.slots[i];
        const off = hexOffset(i);
        const ks = curatedMap.get(i);
        const rvaStr = formatRva(sRva);
        if (ks) {
          const name = String(ks.name || `Slot_${i}`).trim();
          const isDtor = name.startsWith('~');
          const sig = isDtor ? `virtual ${name} = 0;` : `virtual void ${name.endsWith(')') ? name : `${name}()`} = 0;`;
          const desc = ks.desc ? ` - ${ks.desc}` : '';
          lines.push(`    ${sig} // [${i}] +${off} RVA ${rvaStr}${desc}`);
        } else {
          lines.push(`    virtual void Slot_${i}() = 0; // [${i}] +${off} RVA ${rvaStr}`);
        }
      }
    } else if (vt.key_slots && vt.key_slots.length) {
      const sorted = vt.key_slots.slice().sort((a, b) => (a.slot ?? 0) - (b.slot ?? 0));
      for (const s of sorted) {
        const off = hexOffset(s.slot);
        const name = String(s.name || `Slot_${s.slot}`).trim();
        const isDtor = name.startsWith('~');
        const sig = isDtor ? `virtual ${name} = 0;` : `virtual void ${name.endsWith(')') ? name : `${name}()`} = 0;`;
        const desc = s.desc ? ` - ${s.desc}` : '';
        lines.push(`    ${sig} // [${s.slot}] +${off} RVA ${s.rva || '?'}${desc}`);
      }
    } else {
      lines.push('    // No virtual slots recorded');
    }

    lines.push('};');
    return lines.join('\n');
  }

  async function fetchJson(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error(`HTTP ${res.status} for ${url}`);
    return res.json();
  }

  function getRoot() {
    return document.getElementById('panel-interfaces');
  }

  function renderLoading() {
    const root = getRoot();
    if (!root) return;
    root.innerHTML = `
      <div class="container">
        <div class="page-head">
          <div>
            <h1>Interfaces &amp; VTables</h1>
            <p>Exported Source 2 <code>CreateInterface</code> factory tokens and full RTTI virtual method table layouts.</p>
          </div>
        </div>
        <div class="loading-box">
          <div class="spinner"></div>
          <span>Loading api/v1/interfaces.json &amp; api/v1/vtables/index.json&hellip;</span>
        </div>
      </div>`;
  }

  function renderError(err) {
    const root = getRoot();
    if (!root) return;
    root.innerHTML = `
      <div class="container">
        <div class="page-head">
          <div>
            <h1>Interfaces &amp; VTables</h1>
            <p>Exported Source 2 <code>CreateInterface</code> factory tokens and full RTTI virtual method table layouts.</p>
          </div>
        </div>
        <div class="sx-error-card">
          <span class="pill rose">Load Error</span>
          <h2>Could not load interface data</h2>
          <p>${esc(err?.message || String(err))}</p>
          <button class="btn primary" id="ixRetryBtn">Retry</button>
        </div>
      </div>`;
    document.getElementById('ixRetryBtn')?.addEventListener('click', () => {
      state.error = null;
      state.initialized = false;
      open();
    });
  }

  function renderShell() {
    const root = getRoot();
    if (!root) return;

    const totalIfaces = state.ifData?.count ?? (state.ifData?.interfaces?.length || 0);
    const totalMods = state.ifData?.binaries_count ?? state.ifBinaries.length;
    const totalVts = state.vtIndex?.total_vtables ?? (state.curatedVtData?.count || 0);
    const totalVtSlots = state.vtIndex?.total_slots ?? 0;
    const vtModCount = state.vtIndex?.modules?.length || 0;
    const buildId = state.vtIndex?.build_id || state.ifData?.build_id || '';

    root.innerHTML = `
      <div class="container">
        <div class="page-head">
          <div>
            <h1>Interfaces &amp; VTables</h1>
            <p>Exported <code>CreateInterface</code> factory tokens across CS2 DLLs and MSVC x64 RTTI virtual method tables${buildId ? ` (Build ${esc(buildId)})` : ''}.</p>
          </div>
          <div class="sx-segmented" role="tablist" aria-label="Explorer mode">
            <button type="button" role="tab" class="${state.mode === 'interfaces' ? 'active' : ''}" data-ix-mode="interfaces" aria-selected="${state.mode === 'interfaces'}">Interfaces</button>
            <button type="button" role="tab" class="${state.mode === 'vtables' ? 'active' : ''}" data-ix-mode="vtables" aria-selected="${state.mode === 'vtables'}">VTables</button>
          </div>
        </div>

        <div class="stats-row ix-stats">
          <div class="stat-card">
            <div class="stat-label">Interface Tokens</div>
            <div class="stat-val">${esc(totalIfaces.toLocaleString())}</div>
            <div class="stat-sub">${esc(totalMods)} DLLs with exported tokens</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">RTTI VTables</div>
            <div class="stat-val">${esc(totalVts.toLocaleString())}</div>
            <div class="stat-sub">${esc(vtModCount)} DLLs indexed</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">Total VTable Slots</div>
            <div class="stat-val">${esc(totalVtSlots.toLocaleString())}</div>
            <div class="stat-sub">8 bytes per x64 entry</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">Curated Overlays</div>
            <div class="stat-val">${esc((state.curatedVtData?.vtables?.length || 0).toLocaleString())}</div>
            <div class="stat-sub">Annotated key slot symbols</div>
          </div>
        </div>

        <div id="ixBody"></div>
      </div>`;

    root.querySelectorAll('[data-ix-mode]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const next = btn.dataset.ixMode;
        if (next === state.mode) return;
        state.mode = next;
        root.querySelectorAll('[data-ix-mode]').forEach((b) => {
          const active = b.dataset.ixMode === state.mode;
          b.classList.toggle('active', active);
          b.setAttribute('aria-selected', String(active));
        });
        renderBody();
      });
    });

    renderBody();
  }

  function renderBody() {
    if (state.mode === 'vtables') {
      renderVTablesView();
    } else {
      renderInterfacesView();
    }
  }

  // ---------- Interfaces View ----------
  function getFilteredInterfaces() {
    const list = state.ifData?.interfaces || [];
    const q = state.ifSearch.trim().toLowerCase();
    const bin = state.ifBinary;
    return list.filter((it) => {
      if (bin !== 'all' && it.binary !== bin) return false;
      if (!q) return true;
      return `${it.token || ''} ${it.binary || ''} ${it.fn_va || ''}`.toLowerCase().includes(q);
    });
  }

  function renderInterfacesView() {
    const body = document.getElementById('ixBody');
    if (!body) return;

    const options = state.ifBinaries
      .map((b) => `<option value="${esc(b)}" ${state.ifBinary === b ? 'selected' : ''}>${esc(b)} (${state.ifCounts[b] || 0})</option>`)
      .join('');

    body.innerHTML = `
      <div class="toolbar ix-toolbar">
        <input id="ixIfSearch" class="input" placeholder="Search token name, binary, or fn_va..." value="${esc(state.ifSearch)}" autocomplete="off" />
        <select id="ixIfBin" class="select" aria-label="Filter by binary">
          <option value="all" ${state.ifBinary === 'all' ? 'selected' : ''}>All modules (${state.ifBinaries.length})</option>
          ${options}
        </select>
      </div>
      <div class="table-wrap">
        <table class="data-table ix-table">
          <thead>
            <tr>
              <th>Token</th>
              <th>Binary</th>
              <th>fn_va</th>
              <th class="ix-col-actions">Actions</th>
            </tr>
          </thead>
          <tbody id="ixIfRows"></tbody>
        </table>
      </div>
      <div class="pager">
        <span id="ixIfMeta"></span>
        <div style="display:flex;gap:8px;">
          <button id="ixIfPrev" class="btn sm">Prev</button>
          <button id="ixIfNext" class="btn sm">Next</button>
        </div>
      </div>`;

    const searchInput = document.getElementById('ixIfSearch');
    const binSelect = document.getElementById('ixIfBin');
    const prevBtn = document.getElementById('ixIfPrev');
    const nextBtn = document.getElementById('ixIfNext');

    searchInput?.addEventListener('input', (e) => {
      state.ifSearch = e.target.value;
      state.ifPage = 0;
      paintInterfacesRows();
    });
    binSelect?.addEventListener('change', (e) => {
      state.ifBinary = e.target.value;
      state.ifPage = 0;
      paintInterfacesRows();
    });
    prevBtn?.addEventListener('click', () => {
      if (state.ifPage > 0) {
        state.ifPage--;
        paintInterfacesRows();
      }
    });
    nextBtn?.addEventListener('click', () => {
      state.ifPage++;
      paintInterfacesRows();
    });

    paintInterfacesRows();
  }

  function paintInterfacesRows() {
    const tbody = document.getElementById('ixIfRows');
    const meta = document.getElementById('ixIfMeta');
    const prevBtn = document.getElementById('ixIfPrev');
    const nextBtn = document.getElementById('ixIfNext');
    if (!tbody) return;

    const filtered = getFilteredInterfaces();
    const totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
    if (state.ifPage >= totalPages) state.ifPage = totalPages - 1;
    const start = state.ifPage * PAGE_SIZE;
    const slice = filtered.slice(start, start + PAGE_SIZE);

    if (!slice.length) {
      tbody.innerHTML = `<tr><td colspan="4" class="sx-empty-cell">No matching interface tokens.</td></tr>`;
    } else {
      tbody.innerHTML = slice
        .map((it) => {
          const isZero = !it.fn_va || it.fn_va === '0x0';
          const snippet = buildGetInterfaceSnippet(it);
          return `
            <tr>
              <td class="mono-cell ix-token-cell">${esc(it.token)}</td>
              <td class="mono-cell"><span class="pill sky">${esc(it.binary)}</span></td>
              <td class="mono-cell ${isZero ? 'ix-muted' : ''}">${esc(it.fn_va || '0x0')}</td>
              <td class="ix-actions-cell">
                <button type="button" class="btn sm" data-ix-copy="${esc(it.token)}" data-ix-label="Token copied">Copy Token</button>
                <button type="button" class="btn sm" data-ix-copy="${esc(snippet)}" data-ix-label="C++ snippet copied">Copy C++</button>
              </td>
            </tr>`;
        })
        .join('');

      tbody.querySelectorAll('[data-ix-copy]').forEach((btn) => {
        btn.addEventListener('click', () => {
          copyText(btn.dataset.ixCopy, btn.dataset.ixLabel || 'Copied');
        });
      });
    }

    if (meta) {
      meta.textContent = filtered.length
        ? `Showing ${start + 1}–${Math.min(start + PAGE_SIZE, filtered.length)} of ${filtered.length.toLocaleString()} tokens (page ${state.ifPage + 1}/${totalPages})`
        : '0 tokens';
    }
    if (prevBtn) prevBtn.disabled = state.ifPage <= 0;
    if (nextBtn) nextBtn.disabled = state.ifPage + 1 >= totalPages;
  }

  // ---------- VTables View (Sharded RTTI + Curated Overlay) ----------
  function findCurated(binary, clsName, rvaHex) {
    const modKey = String(binary || '').toLowerCase();
    const clsKey = `${modKey}::${String(clsName || '').toLowerCase()}`;
    if (state.curatedByModClass.has(clsKey)) return state.curatedByModClass.get(clsKey);
    const rvaKey = `${modKey}::${String(rvaHex || '').toLowerCase()}`;
    if (state.curatedByModRva.has(rvaKey)) return state.curatedByModRva.get(rvaKey);
    return null;
  }

  function normalizeShard(shard) {
    const binary = shard.module || '';
    const raw = shard.vtables || [];
    return raw.map((row) => {
      const clsName = row[0] || '';
      const rvaHex = row[1] || '0x00000000';
      const rvaInt = parseHexInt(rvaHex);
      const slotCount = Number(row[2] || 0);
      const bases = Array.isArray(row[3]) ? row[3] : [];
      const slots = Array.isArray(row[4]) ? row[4] : [];
      const curated = findCurated(binary, clsName, rvaHex);
      return {
        key: `${binary}:${rvaHex}`,
        class: clsName,
        binary,
        vtable_rva: rvaHex,
        vtable_rva_int: rvaInt,
        vtable_va: formatVaFromRva(rvaInt),
        total_slots: slotCount || slots.length,
        bases,
        slots,
        curated: Boolean(curated),
        description: curated?.description || '',
        key_slots: curated?.key_slots || [],
        _search: `${clsName} ${bases.join(' ')} ${rvaHex} ${curated?.description || ''} ${(curated?.key_slots || []).map((s) => `${s.name} ${s.desc}`).join(' ')}`.toLowerCase(),
      };
    });
  }

  function getCuratedList() {
    return (state.curatedVtData?.vtables || []).map((vt) => {
      const rvaInt = parseHexInt(vt.vtable_rva);
      return {
        key: `curated:${vt.binary}:${vt.class}`,
        class: vt.class || '',
        binary: vt.binary || '',
        vtable_rva: vt.vtable_rva || formatRva(rvaInt),
        vtable_rva_int: rvaInt,
        vtable_va: vt.vtable_va || formatVaFromRva(rvaInt),
        total_slots: Number(vt.total_slots || 0),
        bases: Array.isArray(vt.bases) ? vt.bases : [],
        slots: null,
        curated: true,
        description: vt.description || '',
        key_slots: vt.key_slots || [],
        _search: `${vt.class || ''} ${vt.binary || ''} ${vt.vtable_rva || ''} ${vt.description || ''} ${(vt.key_slots || []).map((s) => `${s.name} ${s.desc}`).join(' ')}`.toLowerCase(),
      };
    });
  }

  async function ensureVtShard(slug) {
    if (slug === CURATED_KEY) return getCuratedList();
    if (state.vtShardCache[slug]) return state.vtShardCache[slug];

    state.vtShardLoading = slug;
    state.vtShardError = null;
    paintVTablesList();

    try {
      const shard = await fetchJson(`api/v1/vtables/${slug}.json`);
      const norm = normalizeShard(shard);
      state.vtShardCache[slug] = norm;
      state.vtShardLoading = null;
      if (state.mode === 'vtables' && state.vtModule === slug) {
        paintVTablesList();
      }
      return norm;
    } catch (err) {
      state.vtShardLoading = null;
      state.vtShardError = err?.message || String(err);
      if (state.mode === 'vtables' && state.vtModule === slug) {
        paintVTablesList();
      }
      return [];
    }
  }

  function getActiveVtList() {
    if (state.vtModule === CURATED_KEY) return getCuratedList();
    return state.vtShardCache[state.vtModule] || [];
  }

  function getFilteredVTables() {
    const list = getActiveVtList();
    const q = state.vtSearch.trim().toLowerCase();
    const filtered = q ? list.filter((vt) => vt._search.includes(q)) : list.slice();

    filtered.sort((a, b) => {
      if (state.vtSort === 'slots') return b.total_slots - a.total_slots || a.class.localeCompare(b.class);
      if (state.vtSort === 'rva') return a.vtable_rva_int - b.vtable_rva_int;
      return a.class.localeCompare(b.class);
    });

    return filtered;
  }

  function buildSlotRows(vt) {
    const curatedMap = new Map();
    for (const ks of vt.key_slots || []) {
      curatedMap.set(Number(ks.slot), ks);
    }

    let rows = [];
    if (vt.slots && vt.slots.length) {
      rows = vt.slots.map((sRva, idx) => {
        const ks = curatedMap.get(idx);
        return {
          slot: idx,
          rvaInt: Number(sRva),
          rva: formatRva(sRva),
          va: formatVaFromRva(sRva),
          name: ks?.name || '',
          desc: ks?.desc || '',
        };
      });
    } else if (vt.key_slots && vt.key_slots.length) {
      rows = vt.key_slots.map((ks) => {
        const rvaInt = parseHexInt(ks.rva);
        return {
          slot: Number(ks.slot ?? 0),
          rvaInt,
          rva: ks.rva || formatRva(rvaInt),
          va: formatVaFromRva(rvaInt),
          name: ks.name || '',
          desc: ks.desc || '',
        };
      });
    }

    const { col, dir } = state.vtSlotSort;
    rows.sort((a, b) => {
      if (col === 'name') return dir * a.name.localeCompare(b.name);
      if (col === 'rva') return dir * (a.rvaInt - b.rvaInt);
      if (col === 'desc') return dir * a.desc.localeCompare(b.desc);
      return dir * (a.slot - b.slot);
    });
    return rows;
  }

  function sortIndicator(col) {
    if (state.vtSlotSort.col !== col) return '';
    return state.vtSlotSort.dir > 0 ? ' ▲' : ' ▼';
  }

  function renderVTablesView() {
    const body = document.getElementById('ixBody');
    if (!body) return;

    const mods = state.vtIndex?.modules || [];
    const curatedCount = state.curatedVtData?.vtables?.length || 0;
    const modOpts = mods
      .map(
        (m) =>
          `<option value="${esc(m.slug)}" ${state.vtModule === m.slug ? 'selected' : ''}>${esc(m.name)} (${Number(m.count).toLocaleString()} vtables)</option>`
      )
      .join('');

    body.innerHTML = `
      <div class="toolbar ix-toolbar">
        <input id="ixVtSearch" class="input" placeholder="Search class name, base class, RVA, or curated symbol..." value="${esc(state.vtSearch)}" autocomplete="off" />
        <select id="ixVtMod" class="select" aria-label="Select module shard">
          <option value="${CURATED_KEY}" ${state.vtModule === CURATED_KEY ? 'selected' : ''}>★ Curated Highlights (${curatedCount})</option>
          ${modOpts}
        </select>
        <select id="ixVtSort" class="select" aria-label="Sort vtables">
          <option value="class" ${state.vtSort === 'class' ? 'selected' : ''}>Sort: Class A–Z</option>
          <option value="slots" ${state.vtSort === 'slots' ? 'selected' : ''}>Sort: Most Slots</option>
          <option value="rva" ${state.vtSort === 'rva' ? 'selected' : ''}>Sort: VTable RVA</option>
        </select>
      </div>
      <div id="ixVtMeta" style="font-size:12px;color:var(--text-3);margin:-6px 0 12px;"></div>
      <div id="ixVtList" class="ix-vt-list"></div>
      <div class="pager" id="ixVtPager" style="display:none;">
        <span id="ixVtPageMeta"></span>
        <div style="display:flex;gap:8px;">
          <button id="ixVtPrev" class="btn sm">Prev</button>
          <button id="ixVtNext" class="btn sm">Next</button>
        </div>
      </div>`;

    document.getElementById('ixVtSearch')?.addEventListener('input', (e) => {
      state.vtSearch = e.target.value;
      state.vtPage = 0;
      paintVTablesList();
    });
    document.getElementById('ixVtMod')?.addEventListener('change', (e) => {
      state.vtModule = e.target.value;
      state.vtPage = 0;
      ensureVtShard(state.vtModule).then(() => {
        if (state.mode === 'vtables') paintVTablesList();
      });
    });
    document.getElementById('ixVtSort')?.addEventListener('change', (e) => {
      state.vtSort = e.target.value;
      state.vtPage = 0;
      paintVTablesList();
    });
    document.getElementById('ixVtPrev')?.addEventListener('click', () => {
      if (state.vtPage > 0) {
        state.vtPage--;
        paintVTablesList();
      }
    });
    document.getElementById('ixVtNext')?.addEventListener('click', () => {
      state.vtPage++;
      paintVTablesList();
    });

    if (state.vtModule !== CURATED_KEY && !state.vtShardCache[state.vtModule]) {
      ensureVtShard(state.vtModule);
    } else {
      paintVTablesList();
    }
  }

  function paintVTablesList() {
    const wrap = document.getElementById('ixVtList');
    const meta = document.getElementById('ixVtMeta');
    const pager = document.getElementById('ixVtPager');
    const pageMeta = document.getElementById('ixVtPageMeta');
    const prevBtn = document.getElementById('ixVtPrev');
    const nextBtn = document.getElementById('ixVtNext');
    if (!wrap) return;

    if (state.vtShardLoading === state.vtModule) {
      const modInfo = (state.vtIndex?.modules || []).find((m) => m.slug === state.vtModule);
      wrap.innerHTML = `
        <div class="loading-box" style="padding:40px;">
          <div class="spinner"></div>
          <span>Loading api/v1/vtables/${esc(state.vtModule)}.json${modInfo ? ` (${modInfo.size_kb} KB)` : ''}&hellip;</span>
        </div>`;
      if (meta) meta.textContent = '';
      if (pager) pager.style.display = 'none';
      return;
    }

    if (state.vtShardError) {
      wrap.innerHTML = `<div class="loading-box" style="padding:36px;">Error loading shard: ${esc(state.vtShardError)}</div>`;
      if (meta) meta.textContent = '';
      if (pager) pager.style.display = 'none';
      return;
    }

    const all = getFilteredVTables();
    const totalPages = Math.max(1, Math.ceil(all.length / VT_PAGE_SIZE));
    if (state.vtPage >= totalPages) state.vtPage = totalPages - 1;
    const start = state.vtPage * VT_PAGE_SIZE;
    const slice = all.slice(start, start + VT_PAGE_SIZE);

    if (meta) {
      const modInfo = (state.vtIndex?.modules || []).find((m) => m.slug === state.vtModule);
      const label = state.vtModule === CURATED_KEY ? 'Curated Highlights' : (modInfo?.name || state.vtModule);
      const extra = modInfo ? ` &middot; ${Number(modInfo.slots).toLocaleString()} total slots &middot; ${modInfo.size_kb} KB shard` : '';
      meta.innerHTML = `<strong style="color:var(--text);">${esc(label)}</strong> &middot; ${all.length.toLocaleString()} matching vtable${all.length === 1 ? '' : 's'}${extra}`;
    }

    if (!slice.length) {
      wrap.innerHTML = `<div class="loading-box" style="padding:36px;">No matching VTables found.</div>`;
      if (pager) pager.style.display = 'none';
      return;
    }

    wrap.innerHTML = slice
      .map((vt, idx) => {
        const isExpanded = state.vtExpanded.has(vt.key) || state.vtModule === CURATED_KEY;
        const sizeBytes = vt.total_slots * 8;
        const baseChain = vt.bases.length ? vt.bases.slice(0, 4).join(' → ') + (vt.bases.length > 4 ? ` (+${vt.bases.length - 4})` : '') : '';

        let slotHtml = '';
        if (isExpanded) {
          const rows = buildSlotRows(vt);
          slotHtml = `
            <div class="table-wrap ix-vt-table-wrap" style="margin-top:10px;">
              <table class="data-table ix-table">
                <thead>
                  <tr>
                    <th class="ix-sortable" data-ix-sort-col="slot">Slot${sortIndicator('slot')}</th>
                    <th>Offset</th>
                    <th class="ix-sortable" data-ix-sort-col="rva">RVA${sortIndicator('rva')}</th>
                    <th>VA</th>
                    <th class="ix-sortable" data-ix-sort-col="name">Symbol${sortIndicator('name')}</th>
                    <th class="ix-sortable" data-ix-sort-col="desc">Role${sortIndicator('desc')}</th>
                  </tr>
                </thead>
                <tbody>
                  ${
                    rows.length
                      ? rows
                          .map(
                            (r) => `
                        <tr>
                          <td class="mono-cell ix-slot-num">${esc(r.slot)}</td>
                          <td class="mono-cell ix-offset">+${esc(hexOffset(r.slot))}</td>
                          <td class="mono-cell">${esc(r.rva)}</td>
                          <td class="mono-cell ix-muted">${esc(r.va)}</td>
                          <td class="mono-cell ix-symbol">${r.name ? esc(r.name) : '<span class="ix-muted">—</span>'}</td>
                          <td>${esc(r.desc || '')}</td>
                        </tr>`
                          )
                          .join('')
                      : `<tr><td colspan="6" class="sx-empty-cell">No slots recorded.</td></tr>`
                  }
                </tbody>
              </table>
            </div>`;
        }

        return `
          <article class="card ix-vt-card">
            <div class="ix-vt-head">
              <div class="ix-vt-title-group">
                <div class="ix-vt-title-row">
                  <h2 class="ix-vt-name mono" style="word-break:break-word;">${esc(vt.class)}</h2>
                  <span class="pill sky">${esc(vt.binary)}</span>
                  <span class="pill amber">${esc(vt.total_slots)} slots &middot; ${esc(sizeBytes.toLocaleString())} B</span>
                  ${vt.curated ? `<span class="pill emerald">Curated</span>` : ''}
                </div>
                <div class="ix-vt-meta mono">
                  <span>VA <strong style="color:var(--text);">${esc(vt.vtable_va)}</strong></span>
                  <span>RVA <strong style="color:var(--text);">${esc(vt.vtable_rva)}</strong></span>
                  ${vt.key_slots.length ? `<span>${vt.key_slots.length} curated symbol${vt.key_slots.length === 1 ? '' : 's'}</span>` : ''}
                </div>
                ${baseChain ? `<div class="mono" style="font-size:11px;color:var(--text-3);margin-top:4px;word-break:break-word;">Inherits: ${esc(baseChain)}</div>` : ''}
                ${vt.description ? `<p class="card-desc ix-vt-desc">${esc(vt.description)}</p>` : ''}
              </div>
              <div class="ix-vt-actions">
                <button type="button" class="btn sm ${isExpanded ? 'primary' : ''}" data-ix-vt-toggle="${idx}">${isExpanded ? 'Hide Slots' : `Show Slots (${vt.total_slots})`}</button>
                <button type="button" class="btn sm" data-ix-vt-stub="${idx}">Copy C++ class</button>
                <button type="button" class="btn sm" data-ix-copy="${esc(vt.vtable_va)}" data-ix-label="VTable VA copied">Copy VA</button>
              </div>
            </div>
            ${slotHtml}
          </article>`;
      })
      .join('');

    wrap.querySelectorAll('[data-ix-vt-toggle]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const vt = slice[Number(btn.dataset.ixVtToggle)];
        if (!vt) return;
        if (state.vtExpanded.has(vt.key)) {
          state.vtExpanded.delete(vt.key);
        } else {
          state.vtExpanded.add(vt.key);
        }
        paintVTablesList();
      });
    });

    wrap.querySelectorAll('[data-ix-vt-stub]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const vt = slice[Number(btn.dataset.ixVtStub)];
        if (vt) copyText(buildVTableCppStub(vt), `${vt.class} C++ stub copied`);
      });
    });

    wrap.querySelectorAll('[data-ix-copy]').forEach((btn) => {
      btn.addEventListener('click', () => {
        copyText(btn.dataset.ixCopy, btn.dataset.ixLabel || 'Copied');
      });
    });

    wrap.querySelectorAll('[data-ix-sort-col]').forEach((th) => {
      th.addEventListener('click', () => {
        const col = th.dataset.ixSortCol;
        if (state.vtSlotSort.col === col) {
          state.vtSlotSort.dir *= -1;
        } else {
          state.vtSlotSort = { col, dir: 1 };
        }
        paintVTablesList();
      });
    });

    if (pager && pageMeta) {
      pager.style.display = totalPages > 1 ? 'flex' : 'none';
      pageMeta.textContent = `Showing ${start + 1}–${Math.min(start + VT_PAGE_SIZE, all.length)} of ${all.length.toLocaleString()} vtables (page ${state.vtPage + 1}/${totalPages})`;
    }
    if (prevBtn) prevBtn.disabled = state.vtPage <= 0;
    if (nextBtn) nextBtn.disabled = state.vtPage + 1 >= totalPages;
  }

  // ---------- Public API ----------
  async function open() {
    if (state.initialized) return;
    if (state.loading) return;

    state.loading = true;
    renderLoading();

    try {
      const [ifJson, curatedJson, vtIndexJson] = await Promise.all([
        fetchJson('api/v1/interfaces.json'),
        fetchJson('api/v1/vtables.json').catch(() => ({ vtables: [] })),
        fetchJson('api/v1/vtables/index.json'),
      ]);

      state.ifData = ifJson || { interfaces: [] };
      state.curatedVtData = curatedJson || { vtables: [] };
      state.vtIndex = vtIndexJson || { total_vtables: 0, total_slots: 0, modules: [] };

      // Build curated overlay lookup maps
      state.curatedByModClass.clear();
      state.curatedByModRva.clear();
      for (const vt of state.curatedVtData.vtables || []) {
        const bin = String(vt.binary || '').toLowerCase();
        const cls = String(vt.class || '').toLowerCase();
        const rva = String(vt.vtable_rva || '').toLowerCase();
        if (bin && cls) state.curatedByModClass.set(`${bin}::${cls}`, vt);
        if (bin && rva) state.curatedByModRva.set(`${bin}::${rva}`, vt);
      }

      // Default VTable module to client.dll if present, else first module
      const mods = state.vtIndex.modules || [];
      if (mods.some((m) => m.slug === 'client')) {
        state.vtModule = 'client';
      } else if (mods.length) {
        state.vtModule = mods[0].slug;
      } else {
        state.vtModule = CURATED_KEY;
      }

      const counts = {};
      for (const it of state.ifData.interfaces || []) {
        const b = it.binary || 'unknown';
        counts[b] = (counts[b] || 0) + 1;
      }
      state.ifCounts = counts;
      state.ifBinaries = Object.keys(counts).sort((a, b) => a.localeCompare(b));

      state.initialized = true;
      state.loading = false;
      renderShell();
    } catch (err) {
      state.loading = false;
      state.error = err;
      renderError(err);
    }
  }

  window.CS2InterfacesExplorer = { open };
})();
