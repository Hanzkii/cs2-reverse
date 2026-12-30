/* ==========================================================================
   cs2-reverse — Interfaces & VTables Explorer
   Lazy-loads api/v1/interfaces.json & api/v1/vtables.json on first visit.
   Zero external dependencies.
   ========================================================================== */
(() => {
  'use strict';

  const PAGE_SIZE = 60;

  const state = {
    initialized: false,
    loading: false,
    error: null,
    mode: 'interfaces', // 'interfaces' | 'vtables'
    ifData: null,
    vtData: null,
    ifBinaries: [],
    ifCounts: {},
    ifSearch: '',
    ifBinary: 'all',
    ifPage: 0,
    vtBinaries: [],
    vtSearch: '',
    vtBinary: 'all',
    vtSort: 'class', // 'class' | 'slots' | 'binary' | 'rva'
    vtSlotSort: { col: 'slot', dir: 1 },
    totalVtSlots: 0,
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

  function buildGetInterfaceSnippet(item) {
    const bin = item.binary || 'client.dll';
    const tok = item.token || '';
    const va = item.fn_va && item.fn_va !== '0x0' ? ` // fn_va ${item.fn_va}` : '';
    return `auto* pIface = GetInterface<void>("${bin}", "${tok}");${va}`;
  }

  function buildVTableCppStub(vt) {
    const cls = vt.class || 'UnknownClass';
    const slots = (vt.key_slots || []).slice().sort((a, b) => (a.slot ?? 0) - (b.slot ?? 0));
    const lines = [
      `// ${vt.binary} @ ${vt.vtable_va} (RVA ${vt.vtable_rva})`,
      `// Total VTable slots: ${vt.total_slots ?? 0} (${(vt.total_slots ?? 0) * 8} bytes)`,
    ];
    if (vt.description) lines.push(`// ${vt.description}`);
    lines.push(`class ${cls} {`, 'public:');
    if (!slots.length) {
      lines.push('    // No key slots mapped yet');
    } else {
      for (const s of slots) {
        const off = hexOffset(s.slot);
        const name = String(s.name || `Slot_${s.slot}`).trim();
        const isDtor = name.startsWith('~');
        const sig = isDtor ? `virtual ${name} = 0;` : `virtual void ${name.endsWith(')') ? name : `${name}()`} = 0;`;
        const desc = s.desc ? ` - ${s.desc}` : '';
        lines.push(`    ${sig} // [${s.slot}] +${off} RVA ${s.rva || '?'}${desc}`);
      }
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
            <p>Exported Source 2 <code>CreateInterface</code> factory tokens and virtual method table layouts.</p>
          </div>
        </div>
        <div class="loading-box">
          <div class="spinner"></div>
          <span>Loading api/v1/interfaces.json &amp; api/v1/vtables.json&hellip;</span>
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
            <p>Exported Source 2 <code>CreateInterface</code> factory tokens and virtual method table layouts.</p>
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
    const totalVts = state.vtData?.count ?? (state.vtData?.vtables?.length || 0);
    const buildId = state.ifData?.build_id || state.vtData?.build_id || '';

    root.innerHTML = `
      <div class="container">
        <div class="page-head">
          <div>
            <h1>Interfaces &amp; VTables</h1>
            <p>Exported <code>CreateInterface</code> factory tokens across CS2 DLLs and resolved virtual method table slot layouts${buildId ? ` (Build ${esc(buildId)})` : ''}.</p>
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
            <div class="stat-sub">CreateInterface registry</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">Modules</div>
            <div class="stat-val">${esc(totalMods)}</div>
            <div class="stat-sub">DLLs with exported tokens</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">VTables</div>
            <div class="stat-val">${esc(totalVts)}</div>
            <div class="stat-sub">Resolved class dispatch tables</div>
          </div>
          <div class="stat-card">
            <div class="stat-label">Total Slots</div>
            <div class="stat-val">${esc(state.totalVtSlots.toLocaleString())}</div>
            <div class="stat-sub">8 bytes per x64 entry</div>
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

  // ---------- VTables View ----------
  function getFilteredVTables() {
    const list = state.vtData?.vtables || [];
    const q = state.vtSearch.trim().toLowerCase();
    const bin = state.vtBinary;

    const filtered = list.filter((vt) => {
      if (bin !== 'all' && vt.binary !== bin) return false;
      if (!q) return true;
      const slotBlob = (vt.key_slots || []).map((s) => `${s.slot} ${s.name} ${s.rva} ${s.desc}`).join(' ');
      return `${vt.class || ''} ${vt.binary || ''} ${vt.vtable_va || ''} ${vt.vtable_rva || ''} ${vt.description || ''} ${slotBlob}`
        .toLowerCase()
        .includes(q);
    });

    filtered.sort((a, b) => {
      if (state.vtSort === 'slots') return (b.total_slots ?? 0) - (a.total_slots ?? 0);
      if (state.vtSort === 'binary') return `${a.binary}:${a.class}`.localeCompare(`${b.binary}:${b.class}`);
      if (state.vtSort === 'rva') return parseInt(a.vtable_rva || '0', 16) - parseInt(b.vtable_rva || '0', 16);
      return String(a.class || '').localeCompare(String(b.class || ''));
    });

    return filtered;
  }

  function sortSlots(slots) {
    const { col, dir } = state.vtSlotSort;
    return slots.slice().sort((a, b) => {
      if (col === 'name') return dir * String(a.name || '').localeCompare(String(b.name || ''));
      if (col === 'rva') return dir * (parseInt(a.rva || '0', 16) - parseInt(b.rva || '0', 16));
      if (col === 'desc') return dir * String(a.desc || '').localeCompare(String(b.desc || ''));
      return dir * ((a.slot ?? 0) - (b.slot ?? 0));
    });
  }

  function sortIndicator(col) {
    if (state.vtSlotSort.col !== col) return '';
    return state.vtSlotSort.dir > 0 ? ' ▲' : ' ▼';
  }

  function renderVTablesView() {
    const body = document.getElementById('ixBody');
    if (!body) return;

    const binOpts = state.vtBinaries
      .map((b) => `<option value="${esc(b)}" ${state.vtBinary === b ? 'selected' : ''}>${esc(b)}</option>`)
      .join('');

    body.innerHTML = `
      <div class="toolbar ix-toolbar">
        <input id="ixVtSearch" class="input" placeholder="Search class name, slot symbol, RVA, or role..." value="${esc(state.vtSearch)}" autocomplete="off" />
        <select id="ixVtBin" class="select" aria-label="Filter vtables by binary">
          <option value="all" ${state.vtBinary === 'all' ? 'selected' : ''}>All modules (${state.vtBinaries.length})</option>
          ${binOpts}
        </select>
        <select id="ixVtSort" class="select" aria-label="Sort vtables">
          <option value="class" ${state.vtSort === 'class' ? 'selected' : ''}>Sort: Class A–Z</option>
          <option value="slots" ${state.vtSort === 'slots' ? 'selected' : ''}>Sort: Most Slots</option>
          <option value="binary" ${state.vtSort === 'binary' ? 'selected' : ''}>Sort: Binary</option>
          <option value="rva" ${state.vtSort === 'rva' ? 'selected' : ''}>Sort: VTable RVA</option>
        </select>
      </div>
      <div id="ixVtList" class="ix-vt-list"></div>`;

    document.getElementById('ixVtSearch')?.addEventListener('input', (e) => {
      state.vtSearch = e.target.value;
      paintVTablesList();
    });
    document.getElementById('ixVtBin')?.addEventListener('change', (e) => {
      state.vtBinary = e.target.value;
      paintVTablesList();
    });
    document.getElementById('ixVtSort')?.addEventListener('change', (e) => {
      state.vtSort = e.target.value;
      paintVTablesList();
    });

    paintVTablesList();
  }

  function paintVTablesList() {
    const wrap = document.getElementById('ixVtList');
    if (!wrap) return;

    const list = getFilteredVTables();
    if (!list.length) {
      wrap.innerHTML = `<div class="loading-box" style="padding:36px;">No matching VTables found.</div>`;
      return;
    }

    wrap.innerHTML = list
      .map((vt, idx) => {
        const slots = sortSlots(vt.key_slots || []);
        const totalSlots = vt.total_slots ?? 0;
        const sizeBytes = totalSlots * 8;
        const stub = buildVTableCppStub(vt);
        return `
          <article class="card ix-vt-card">
            <div class="ix-vt-head">
              <div class="ix-vt-title-group">
                <div class="ix-vt-title-row">
                  <h2 class="ix-vt-name mono">${esc(vt.class)}</h2>
                  <span class="pill sky">${esc(vt.binary)}</span>
                  <span class="pill amber">${esc(totalSlots)} slots &middot; ${esc(sizeBytes.toLocaleString())} B</span>
                </div>
                <div class="ix-vt-meta mono">
                  <span>VA <strong style="color:var(--text);">${esc(vt.vtable_va)}</strong></span>
                  <span>RVA <strong style="color:var(--text);">${esc(vt.vtable_rva)}</strong></span>
                  <span>${slots.length} key slot${slots.length === 1 ? '' : 's'} mapped</span>
                </div>
                ${vt.description ? `<p class="card-desc ix-vt-desc">${esc(vt.description)}</p>` : ''}
              </div>
              <div class="ix-vt-actions">
                <button type="button" class="btn sm" data-ix-vt-stub="${idx}">Copy C++ class</button>
                <button type="button" class="btn sm" data-ix-copy="${esc(vt.vtable_va)}" data-ix-label="VTable VA copied">Copy VA</button>
              </div>
            </div>
            <div class="table-wrap ix-vt-table-wrap">
              <table class="data-table ix-table">
                <thead>
                  <tr>
                    <th class="ix-sortable" data-ix-sort-col="slot">Slot${sortIndicator('slot')}</th>
                    <th>Offset</th>
                    <th class="ix-sortable" data-ix-sort-col="name">Symbol${sortIndicator('name')}</th>
                    <th class="ix-sortable" data-ix-sort-col="rva">RVA${sortIndicator('rva')}</th>
                    <th class="ix-sortable" data-ix-sort-col="desc">Role${sortIndicator('desc')}</th>
                  </tr>
                </thead>
                <tbody>
                  ${
                    slots.length
                      ? slots
                          .map(
                            (s) => `
                        <tr>
                          <td class="mono-cell ix-slot-num">${esc(s.slot)}</td>
                          <td class="mono-cell ix-offset">+${esc(hexOffset(s.slot))}</td>
                          <td class="mono-cell ix-symbol">${esc(s.name)}</td>
                          <td class="mono-cell">${esc(s.rva || '-')}</td>
                          <td>${esc(s.desc || '')}</td>
                        </tr>`
                          )
                          .join('')
                      : `<tr><td colspan="5" class="sx-empty-cell">No key slots recorded.</td></tr>`
                  }
                </tbody>
              </table>
            </div>
          </article>`;
      })
      .join('');

    wrap.querySelectorAll('[data-ix-vt-stub]').forEach((btn) => {
      btn.addEventListener('click', () => {
        const vt = list[Number(btn.dataset.ixVtStub)];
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
  }

  // ---------- Public API ----------
  async function open() {
    if (state.initialized) return;
    if (state.loading) return;

    state.loading = true;
    renderLoading();

    try {
      const [ifJson, vtJson] = await Promise.all([
        fetchJson('api/v1/interfaces.json'),
        fetchJson('api/v1/vtables.json'),
      ]);

      state.ifData = ifJson || { interfaces: [] };
      state.vtData = vtJson || { vtables: [] };

      const counts = {};
      for (const it of state.ifData.interfaces || []) {
        const b = it.binary || 'unknown';
        counts[b] = (counts[b] || 0) + 1;
      }
      state.ifCounts = counts;
      state.ifBinaries = Object.keys(counts).sort((a, b) => a.localeCompare(b));

      const vtBins = new Set();
      let totalSlots = 0;
      for (const vt of state.vtData.vtables || []) {
        if (vt.binary) vtBins.add(vt.binary);
        totalSlots += Number(vt.total_slots || 0);
      }
      state.vtBinaries = Array.from(vtBins).sort((a, b) => a.localeCompare(b));
      state.totalVtSlots = totalSlots;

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
