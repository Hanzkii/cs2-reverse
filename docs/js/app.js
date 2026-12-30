/* ==========================================================================
   cs2-reverse — Fast Lazy-Loading SPA Controller (zero 81MB monolith!)
   Loads only small JSON files on demand so pages open instantaneously.
   ========================================================================== */
(() => {
  'use strict';

  const TABS = ['docs', 'diff', 'binaries', 'signatures', 'schemas', 'convars', 'tools', 'api'];
  const PAGE_SIZE = 40;
  const BASE_URL = 'https://hanzkii.github.io/cs2-reverse/docs/';

  const API_ENDPOINTS = [
    ['index.json', 'api/v1/index.json', '~4 KB', 'API manifest, latest build metadata, AI usage guide, and self-update protocol.'],
    ['progress.json', 'api/v1/progress.json', '~20 KB', 'Layer-by-layer reverse engineering coverage and module counts.'],
    ['docs.json', 'api/v1/docs.json', '~30 KB', 'Index of all architecture & reversing specification documents.'],
    ['binaries.json', 'api/v1/binaries.json', '~0.7 MB', '45 core profiled CS2 DLLs (roles, clusters, addresses, sample schemas).'],
    ['schemas.json', 'api/v1/schemas.json', '~0.7 MB', 'SchemaSystem class layouts, member offsets, and curated modding classes.'],
    ['convars.json', 'api/v1/convars.json', '~1.7 MB', '4,802 ConVars & console commands with flags, binaries, and descriptions.'],
    ['interfaces.json', 'api/v1/interfaces.json', '~0.5 MB', 'Exported CreateInterface factory tokens across CS2 DLLs.'],
    ['vtables.json', 'api/v1/vtables.json', '~10 KB', 'Virtual method table slot layouts and dispatch mappings.'],
    ['simulators.json', 'api/v1/simulators.json', '~0.7 MB', '33 clean-room C++20 engine simulators with full source code.'],
    ['sdk.json', 'api/v1/sdk.json', '~2.0 MB', 'Reconstructed C++20 SDK headers & module implementations.'],
    ['latest_diff.json', 'api/v1/latest_diff.json', '~20.5 MB', 'Full binary/schema/signature delta report (27215354 -> 27459479).'],
    ['signatures.json', 'api/v1/signatures.json', '~60.6 MB', 'Wildcarded IDA/Ghidra patterns, RVAs/VAs (lazy download recommended).'],
  ];

  const state = {
    tab: 'docs',
    docs: [],
    docCategory: 'all',
    activeDocId: null,
    progress: null,
    binaries: null,
    binCluster: 'all',
    convars: null,
    cvarCategory: 'all',
    cvarPage: 0,
    schemas: null,
    schemaMode: 'curated',
    schemaBin: 'all',
    schemaPage: 0,
    simulators: null,
    simCategory: 'all',
    diff: null,
    diffLoading: false,
    signatures: null,
    sigLoading: false,
    sigPage: 0,
    sigBinary: 'all',
  };

  const NATIVE_TOOLS = [
    { name: 'scan_signatures.exe', time: '0.41s', detail: 'Scans 21,230 patterns across all 45 CS2 DLLs (100% unique pass on build 27459479).' },
    { name: 'pe_profiler.exe', time: '0.22s', detail: 'Extracts PE metadata, 2,283 schemas, 5,200 interfaces, and 2,897 exported (4,802 cataloged) ConVars across 45 binaries.' },
    { name: 'xref_scan.exe', time: '0.10s', detail: 'Fast RIP-relative .rdata / .text XREF scanner for x64 Source 2 binaries.' },
    { name: 'vtable_diff.exe', time: '0.05s', detail: 'RTTI-based VTable extraction and cross-build diffing across 4,313+ virtual tables.' },
    { name: 'generate_docs_bundle.exe', time: '0.14s', detail: 'Bundles 92 markdown architecture specs into docs/docs-data.js.' },
    { name: 'audit_portal_links.exe', time: '0.44s', detail: 'Audits markdown links, code spans, and tool catalog references.' },
  ];

  const PY_TOOLS = [
    ['cs2_patch_diff.py', 'Automated version profiling, diffing, and Markdown/JSON report generation.'],
    ['generate_portal_data.py', 'Builds API endpoints (`docs/api/v1/*.json`), `llms.txt`, and `README.md` matrix.'],
    ['generate_signature.py', 'Generates unique wildcarded IDA/Ghidra byte patterns from archive DLLs.'],
    ['cs2_demo_analyzer.py', 'Inspects Source 2 `.dem` packets, string tables, and entity deltas.'],
    ['extract_protobuf_schemas.py', 'Reconstructs `.proto` definitions from compiled descriptors.'],
    ['extract_schema_classes.py', 'Dumps SchemaSystem class layouts, offsets, and inheritance.'],
    ['resolve_vtables.py', 'Resolves stripped virtual method tables against RTTI descriptors.'],
    ['dump_interfaces.py', 'Enumerates CreateInterface factory exports across all DLLs.'],
  ];

  const $ = (id) => document.getElementById(id);
  const esc = (s) => String(s ?? '').replace(/[&<>"']/g, (c) => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const stripTicks = (s) => String(s ?? '').replace(/`/g, '');
  const renderTicks = (s) => esc(s).replace(/`([^`]+)`/g, '<code>$1</code>');

  function fmtBytes(n) {
    const num = Number(n);
    if (!Number.isFinite(num) || num < 0) return '-';
    if (num >= 1048576) return `${(num / 1048576).toFixed(2)} MB`;
    if (num >= 1024) return `${(num / 1024).toFixed(1)} KB`;
    return `${Math.round(num)} B`;
  }

  function fmtDelta(oldVal, newVal, explicitDelta) {
    let d = Number(explicitDelta);
    if (!Number.isFinite(d)) {
      const o = Number(oldVal);
      const n = Number(newVal);
      if (Number.isFinite(o) && Number.isFinite(n)) d = n - o;
    }
    if (!Number.isFinite(d)) return { text: '-', cls: '' };
    if (d === 0) return { text: '0 B', cls: 'color:var(--text-3);' };
    const sign = d > 0 ? '+' : '-';
    const abs = Math.abs(d);
    const text = abs >= 1048576 ? `${sign}${(abs / 1048576).toFixed(2)} MB`
      : abs >= 1024 ? `${sign}${(abs / 1024).toFixed(1)} KB`
      : `${sign}${Math.round(abs)} B`;
    return { text, cls: d > 0 ? 'color:var(--emerald);' : 'color:var(--rose);' };
  }

  function fmtBinSize(s) {
    if (!s) return '';
    const m = String(s).trim().match(/^(\d+(?:\.\d+)?)\s*(MB|KB|B)$/i);
    if (!m) return String(s);
    const val = Number(m[1]);
    const unit = m[2].toUpperCase();
    return unit === 'MB' ? `${val.toFixed(2)} MB` : unit === 'KB' ? `${val.toFixed(1)} KB` : `${Math.round(val)} B`;
  }

  function resetPanelScroll(panelId) {
    const p = $(panelId);
    if (p) requestAnimationFrame(() => { p.scrollTop = 0; });
  }

  function showToast(msg) {
    const el = $('toast');
    if (!el) return;
    el.textContent = msg;
    el.classList.add('show');
    clearTimeout(showToast._t);
    showToast._t = setTimeout(() => el.classList.remove('show'), 2200);
  }

  function copyText(text, label = 'Copied to clipboard') {
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(() => showToast(label)).catch(() => showToast(label));
    } else {
      showToast(label);
    }
  }

  async function fetchJson(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error(`HTTP ${res.status} for ${url}`);
    return res.json();
  }

  // ---------- Minimal, fast Markdown renderer ----------
  function renderInline(text) {
    let out = esc(text);
    out = out.replace(/`([^`]+)`/g, '<code>$1</code>');
    out = out.replace(/\*\*([^*]+)\*\*/g, '<strong>$1</strong>');
    out = out.replace(/\*([^*]+)\*/g, '<em>$1</em>');
    out = out.replace(/\[([^\]]+)\]\(([^)]+)\)/g, (_, label, href) => {
      const safe = href.startsWith('http://') || href.startsWith('https://') || href.startsWith('#') || !href.includes(':');
      if (!safe) return label;
      const ext = href.startsWith('http') ? ' target="_blank" rel="noopener noreferrer"' : '';
      return `<a href="${esc(href)}"${ext}>${label}</a>`;
    });
    return out;
  }

  function renderMarkdown(md) {
    const lines = String(md || '').replace(/\r\n/g, '\n').split('\n');
    const html = [];
    let i = 0;

    while (i < lines.length) {
      const line = lines[i];

      // Fenced code block
      if (line.trim().startsWith('```')) {
        const lang = line.trim().slice(3).trim() || 'text';
        const codeLines = [];
        i++;
        while (i < lines.length && !lines[i].trim().startsWith('```')) {
          codeLines.push(lines[i]);
          i++;
        }
        i++;
        const raw = codeLines.join('\n');
        const id = 'cb_' + Math.random().toString(36).slice(2, 9);
        html.push(
          `<div class="code-block"><div class="code-block-head"><span>${esc(lang)}</span>` +
          `<button class="btn sm" data-copy-id="${id}">Copy</button></div>` +
          `<pre><code id="${id}">${esc(raw)}</code></pre></div>`
        );
        continue;
      }

      // Blank line
      if (!line.trim()) { i++; continue; }

      // Horizontal rule
      if (/^---+$/.test(line.trim())) { html.push('<hr>'); i++; continue; }

      // Heading
      const h = line.match(/^(#{1,4})\s+(.*)$/);
      if (h) {
        const lvl = h[1].length;
        html.push(`<h${lvl}>${renderInline(h[2])}</h${lvl}>`);
        i++;
        continue;
      }

      // Blockquote
      if (line.trim().startsWith('>')) {
        const q = [];
        while (i < lines.length && lines[i].trim().startsWith('>')) {
          q.push(renderInline(lines[i].trim().replace(/^>\s?/, '')));
          i++;
        }
        html.push(`<blockquote>${q.join('<br>')}</blockquote>`);
        continue;
      }

      // Table
      if (line.includes('|') && i + 1 < lines.length && /^\s*\|?[\s:-]+\|[\s|:-]+\s*$/.test(lines[i + 1])) {
        const splitRow = (r) => r.trim().replace(/^\|/, '').replace(/\|$/, '').split('|').map((c) => c.trim());
        const head = splitRow(line);
        i += 2;
        const rows = [];
        while (i < lines.length && lines[i].includes('|') && lines[i].trim()) {
          rows.push(splitRow(lines[i]));
          i++;
        }
        html.push(
          `<div class="table-wrap"><table><thead><tr>${head.map((c) => `<th>${renderInline(c)}</th>`).join('')}</tr></thead>` +
          `<tbody>${rows.map((r) => `<tr>${r.map((c) => `<td>${renderInline(c)}</td>`).join('')}</tr>`).join('')}</tbody></table></div>`
        );
        continue;
      }

      // Unordered list
      if (/^\s*[-*]\s+/.test(line)) {
        const items = [];
        while (i < lines.length && /^\s*[-*]\s+/.test(lines[i])) {
          items.push(`<li>${renderInline(lines[i].replace(/^\s*[-*]\s+/, ''))}</li>`);
          i++;
        }
        html.push(`<ul>${items.join('')}</ul>`);
        continue;
      }

      // Ordered list
      if (/^\s*\d+\.\s+/.test(line)) {
        const items = [];
        while (i < lines.length && /^\s*\d+\.\s+/.test(lines[i])) {
          items.push(`<li>${renderInline(lines[i].replace(/^\s*\d+\.\s+/, ''))}</li>`);
          i++;
        }
        html.push(`<ol>${items.join('')}</ol>`);
        continue;
      }

      // Paragraph
      const p = [];
      while (i < lines.length && lines[i].trim() && !lines[i].trim().startsWith('```') && !/^(#{1,4}\s|>|\s*[-*]\s|\s*\d+\.\s|---+$)/.test(lines[i])) {
        p.push(renderInline(lines[i]));
        i++;
      }
      html.push(`<p>${p.join(' ')}</p>`);
    }
    return html.join('\n');
  }

  // ---------- Navigation ----------
  function switchTab(tab, updateHash = true) {
    if (!TABS.includes(tab)) tab = 'docs';
    state.tab = tab;

    TABS.forEach((t) => {
      const panel = $(`panel-${t}`);
      if (panel) panel.classList.toggle('active', t === tab);
      document.querySelectorAll(`[data-tab="${t}"]`).forEach((b) => b.classList.toggle('active', t === tab));
    });

    const sidebar = $('docsSidebar');
    if (sidebar) sidebar.classList.remove('open');
    $('sidebarBackdrop')?.classList.remove('open');
    const activeMob = document.querySelector(`.mobile-nav [data-tab="${tab}"]`);
    if (activeMob && activeMob.scrollIntoView) {
      activeMob.scrollIntoView({ behavior: 'smooth', inline: 'center', block: 'nearest' });
    }

    if (updateHash && location.hash !== `#${tab}`) {
      history.replaceState(null, '', `#${tab}`);
    }

    if (tab !== 'docs') resetPanelScroll(`panel-${tab}`);
    if (tab === 'docs' && !state.activeDocId && state.docs.length) openDoc(state.docs[0].id, false);
    if (tab === 'diff') loadDiff();
    if (tab === 'binaries') loadBinaries();
    if (tab === 'convars') loadConvars();
    if (tab === 'tools') renderTools();
    if (tab === 'signatures') loadSignatures();
    if (tab === 'schemas') loadSchemas();
    if (tab === 'api') loadApiTab();
  }

  // ---------- Docs ----------
  function initDocs() {
    const bundle = Array.isArray(window.CS2_DOCS_BUNDLE) ? window.CS2_DOCS_BUNDLE : [];
    state.docs = bundle.slice().sort((a, b) => (a.order ?? 999) - (b.order ?? 999));
    renderDocCategories();
    renderDocsList();
  }

  function renderDocCategories() {
    const wrap = $('docCats');
    if (!wrap) return;
    const cats = ['all', ...new Set(state.docs.map((d) => d.category || 'General'))];
    wrap.innerHTML = cats.slice(0, 8).map((c) =>
      `<button class="chip ${state.docCategory === c ? 'active' : ''}" data-doc-cat="${esc(c)}">${esc(c === 'all' ? 'All' : c)}</button>`
    ).join('');
    wrap.querySelectorAll('[data-doc-cat]').forEach((b) => {
      b.onclick = () => {
        state.docCategory = b.dataset.docCat;
        renderDocCategories();
        renderDocsList();
      };
    });
  }

  function renderDocsList() {
    const list = $('docsList');
    if (!list) return;
    const q = ($('docSearch')?.value || '').trim().toLowerCase();
    const filtered = state.docs.filter((d) => {
      if (state.docCategory !== 'all' && (d.category || 'General') !== state.docCategory) return false;
      if (!q) return true;
      return `${d.title} ${d.filename} ${d.category} ${d.badge}`.toLowerCase().includes(q);
    });
    if (!filtered.length) {
      list.innerHTML = `<div style="padding:18px;text-align:center;color:var(--text-3);font-size:0.82rem;">No matching docs</div>`;
      return;
    }
    list.innerHTML = filtered.map((d) =>
      `<button class="doc-item ${d.id === state.activeDocId ? 'active' : ''}" data-doc-id="${esc(d.id)}">` +
      `<span class="doc-item-cat">${esc(stripTicks(d.badge || d.category || 'Spec'))}</span>` +
      `<span class="doc-item-title">${esc(stripTicks(d.title || d.filename))}</span></button>`
    ).join('');
    list.querySelectorAll('[data-doc-id]').forEach((b) => {
      b.onclick = () => {
        openDoc(b.dataset.docId);
        $('docsSidebar')?.classList.remove('open');
        $('sidebarBackdrop')?.classList.remove('open');
      };
    });
  }

  function openDoc(docId, scrollToTop = true) {
    const d = state.docs.find((x) => x.id === docId);
    if (!d) return;
    state.activeDocId = d.id;
    renderDocsList();
    const wrap = $('docContent');
    if (!wrap) return;
    wrap.innerHTML =
      `<div class="prose-wrap">` +
      `<div class="prose-meta"><span><span class="pill amber">${esc(d.badge || d.category || 'Doc')}</span></span><span>${esc(d.filename || '')}</span></div>` +
      `<article class="prose">${renderMarkdown(d.markdown)}</article></div>`;
    if (scrollToTop) {
      requestAnimationFrame(() => { wrap.scrollTop = 0; });
    }
  }

  // ---------- Patch Diff (lazy!) ----------
  async function loadDiff() {
    const el = $('diffContent');
    if (!el || state.diffLoading) return;
    if (state.diff) { renderDiff(); return; }
    state.diffLoading = true;
    el.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Loading latest diff telemetry (27215354 &rarr; 27459479)...</span></div>`;
    try {
      state.diff = await fetchJson('api/v1/latest_diff.json');
      renderDiff();
    } catch (e) {
      el.innerHTML = `<div class="loading-box" style="color:var(--rose);">Failed to load latest_diff.json (${esc(e.message)})</div>`;
    } finally {
      state.diffLoading = false;
    }
  }

  function renderDiff() {
    const el = $('diffContent');
    const d = state.diff;
    if (!el || !d) return;
    const ai = d.ai_overview || {};
    const bins = (d.binary_diffs || []).filter((b) => b.status && b.status !== 'UNCHANGED');
    const items = ai.items_added || [];
    el.innerHTML = `
      <div class="hero-card">
        <div style="display:flex;flex-wrap:wrap;gap:8px;align-items:center;">
          <span class="pill amber">Latest Patch</span>
          <span class="pill sky">Patch 1.42.0.2</span>
          <span class="pill emerald">Hidden: z3 v0.9.0 / VCS3</span>
          <span class="pill">SourceRevision 11349698 (CL 2000955)</span>
        </div>
        <h2>${esc(ai.title || `CS2 Build ${d.new_build_id}`)}</h2>
        <p>${esc(ai.executive_summary || '')}</p>
        ${items.length ? `<ul class="highlight-list">${items.map((it) => {
          const isHidden = it.toLowerCase().includes('hidden');
          const cleanText = String(it).replace(/^\s*HIDDEN\s*[:\-–—]?\s*/i, '');
          return `<li><span class="pill ${isHidden ? 'emerald' : 'sky'}">${isHidden ? 'HIDDEN' : 'DELTA'}</span><span>${esc(cleanText)}</span></li>`;
        }).join('')}</ul>` : ''}
        <div style="margin-top:16px;display:flex;gap:10px;flex-wrap:wrap;">
          <a href="z3-lab.html" class="btn primary">Open z3 v0.9.0 Lab &nearr;</a>
          <button class="btn" id="openZ3DocBtn">Read z3 Codec Spec</button>
          <button class="btn" id="openKv3DocBtn">Read KV3 v5 Spec</button>
        </div>
      </div>

      <div class="stats-row">
        <div class="stat-card"><div class="stat-label">Modified Binaries</div><div class="stat-val">${bins.length}</div><div class="stat-sub">tier0 +1.15 MB · matsys2 +128 KB</div></div>
        <div class="stat-card"><div class="stat-label">Schema Shifts</div><div class="stat-val">${d.summary?.schema_offset_shifts ?? 0}</div><div class="stat-sub">Clean ABI stability</div></div>
        <div class="stat-card"><div class="stat-label">New tier0 Exports</div><div class="stat-val">+46</div><div class="stat-sub">V_z3_* APIs (z3text / z3const)</div></div>
        <div class="stat-card"><div class="stat-label">Signatures Passing</div><div class="stat-val">21,230</div><div class="stat-sub">0 broken · 0 ambiguous</div></div>
      </div>

      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>Binary</th><th>Status</th><th>Old Size</th><th>New Size</th><th>Delta</th></tr></thead>
          <tbody>
            ${bins.slice(0, 45).map((b) => {
              const oldTxt = b.old_size_human || (b.old_size !== undefined ? fmtBytes(b.old_size) : '-');
              const newTxt = b.new_size_human || (b.new_size !== undefined ? fmtBytes(b.new_size) : '-');
              const delta = b.size_delta_human
                ? { text: b.size_delta_human, cls: String(b.size_delta_human).startsWith('+') ? 'color:var(--emerald);' : String(b.size_delta_human).startsWith('-') ? 'color:var(--rose);' : '' }
                : fmtDelta(b.old_size, b.new_size, b.size_delta);
              return `
              <tr>
                <td class="mono-cell">${esc(b.name || b.binary)}</td>
                <td><span class="pill amber">${esc(b.status)}</span></td>
                <td class="mono-cell" style="white-space:nowrap;">${esc(oldTxt)}</td>
                <td class="mono-cell" style="white-space:nowrap;">${esc(newTxt)}</td>
                <td class="mono-cell" style="white-space:nowrap;${delta.cls}">${esc(delta.text)}</td>
              </tr>`;
            }).join('')}
          </tbody>
        </table>
      </div>`;

    $('openZ3DocBtn')?.addEventListener('click', () => {
      const hit = state.docs.find((x) => (x.filename || '').includes('z3-compression-codec'));
      switchTab('docs');
      if (hit) openDoc(hit.id);
    });
    $('openKv3DocBtn')?.addEventListener('click', () => {
      const hit = state.docs.find((x) => (x.filename || '').includes('z3-kv3-integration'));
      switchTab('docs');
      if (hit) openDoc(hit.id);
    });
  }

  // ---------- Binaries ----------
  async function loadBinaries() {
    const grid = $('binariesGrid');
    if (!grid) return;
    if (!state.binaries) {
      grid.innerHTML = `<div class="loading-box" style="grid-column:1/-1;"><div class="spinner"></div><span>Loading 45 binary profiles...</span></div>`;
      try {
        const d = await fetchJson('api/v1/binaries.json');
        state.binaries = d.binaries || [];
      } catch (e) {
        grid.innerHTML = `<div class="loading-box" style="grid-column:1/-1;color:var(--rose);">Failed to load binaries.json</div>`;
        return;
      }
    }
    const clusters = ['all', ...new Set(state.binaries.map((b) => b.cluster || 'Core'))];
    const cw = $('binClusters');
    if (cw) {
      cw.innerHTML = clusters.map((c) =>
        `<button class="chip ${state.binCluster === c ? 'active' : ''}" data-cluster="${esc(c)}">${esc(c === 'all' ? 'All' : c)}</button>`
      ).join('');
      cw.querySelectorAll('[data-cluster]').forEach((b) => {
        b.onclick = () => { state.binCluster = b.dataset.cluster; loadBinaries(); };
      });
    }
    const q = ($('binSearch')?.value || '').trim().toLowerCase();
    const list = state.binaries.filter((b) => {
      if (state.binCluster !== 'all' && (b.cluster || 'Core') !== state.binCluster) return false;
      if (!q) return true;
      return `${b.name} ${b.cluster} ${b.role} ${b.description}`.toLowerCase().includes(q);
    });
    grid.innerHTML = list.map((b, idx) => `
      <div class="card clickable" style="animation-delay:${Math.min(idx * 18, 220)}ms" data-bin-name="${esc(b.name)}">
        <div>
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:10px;">
            <span class="pill sky">${esc(b.cluster || 'Core')}</span>
            <span class="mono" style="font-size:0.74rem;color:var(--text-3);">${esc(fmtBinSize(b.size))}</span>
          </div>
          <div class="card-title mono">${esc(b.name)}</div>
          <div class="card-desc" style="margin-top:6px;">${esc(b.role || '')}</div>
        </div>
        <div class="card-meta">
          <span>${esc(b.interfaces_count ?? 0)} interfaces</span>
          <span style="color:var(--amber);font-weight:600;">Inspect &rarr;</span>
        </div>
      </div>`).join('');
    grid.querySelectorAll('[data-bin-name]').forEach((el) => {
      el.onclick = () => openBinaryModal(el.dataset.binName);
    });
  }

  function openBinaryModal(name) {
    const b = (state.binaries || []).find((x) => x.name === name);
    if (!b) return;
    $('detailTitle').textContent = b.name;
    const schemas = Array.isArray(b.schemas) ? b.schemas.slice(0, 20) : [];
    const addrs = Array.isArray(b.addresses) ? b.addresses.slice(0, 16) : [];
    $('detailBody').innerHTML = `
      <div style="display:flex;flex-wrap:wrap;gap:8px;margin-bottom:14px;">
        <span class="pill sky">${esc(b.cluster)}</span>
        <span class="pill emerald">${esc(b.size || '')}</span>
        <span class="pill">${esc(b.path || '')}</span>
      </div>
      <p style="color:var(--text-2);line-height:1.65;margin:0 0 18px;">${esc(b.description || b.role || '')}</p>
      ${addrs.length ? `
        <h4 style="margin:14px 0 8px;color:#fff;font-size:0.9rem;">Key Verified Addresses</h4>
        <div class="table-wrap"><table class="data-table"><thead><tr><th>Symbol</th><th>VA</th><th>Type</th></tr></thead>
        <tbody>${addrs.map((a) => `<tr><td class="mono-cell">${esc(a.symbol || a.name)}</td><td class="mono-cell" style="color:var(--sky);">${esc(a.addr)}</td><td>${esc(a.type || '-')}</td></tr>`).join('')}</tbody></table></div>` : ''}
      ${schemas.length ? `
        <h4 style="margin:14px 0 8px;color:#fff;font-size:0.9rem;">Sample Schema Fields</h4>
        <div class="table-wrap"><table class="data-table"><thead><tr><th>Class</th><th>Field</th><th>Offset</th></tr></thead>
        <tbody>${schemas.map((s) => `<tr><td class="mono-cell">${esc(s.class)}</td><td class="mono-cell">${esc(s.field)}</td><td class="mono-cell" style="color:var(--amber);">${esc(s.offset)}</td></tr>`).join('')}</tbody></table></div>` : ''}`;
    $('detailModal').classList.add('open');
  }

  // ---------- Visualizers & Simulators ----------
  async function loadSimulators() {
    const grid = $('simGrid');
    if (!grid) return;
    if (!state.simulators) {
      grid.innerHTML = `<div class="loading-box" style="grid-column:1/-1;"><div class="spinner"></div><span>Loading C++20 simulators...</span></div>`;
      try {
        const d = await fetchJson('api/v1/simulators.json');
        state.simulators = d.simulators || [];
      } catch (e) {
        grid.innerHTML = `<div class="loading-box" style="grid-column:1/-1;color:var(--rose);">Failed to load simulators.json</div>`;
        return;
      }
    }
    const q = ($('simSearch')?.value || '').trim().toLowerCase();
    const list = state.simulators.filter((s) => {
      const hay = `${s.title} ${s.name} ${s.badge} ${s.target} ${s.category} ${s.checks}`.toLowerCase();
      if (state.simCategory === 'combat' && !/recoil|spread|weapon|damage|penetr|hit|bullet|lag|grenade/.test(hay)) return false;
      if (state.simCategory === 'movement' && !/subtick|sub-tick|move|jump|air|ik|bone|anim|camera|view/.test(hay)) return false;
      if (state.simCategory === 'render' && !/smoke|render|shader|shadow|cull|depth|fire|particle|world/.test(hay)) return false;
      if (state.simCategory === 'network' && !/net|delta|packet|demo|audio|sound|usercmd|event/.test(hay)) return false;
      if (!q) return true;
      return hay.includes(q);
    });
    grid.innerHTML = list.map((s, idx) => `
      <div class="card clickable" style="animation-delay:${Math.min(idx * 16, 220)}ms" data-sim-id="${esc(s.id)}">
        <div>
          <div style="display:flex;justify-content:space-between;align-items:center;gap:8px;margin-bottom:10px;">
            <span class="pill sky">${esc(s.badge || s.category || 'Engine')}</span>
            <span class="mono" style="font-size:0.72rem;color:var(--text-3);">${esc(s.lineCount || 0)} LOC</span>
          </div>
          <div class="card-title">${esc(s.title || s.name)}</div>
          <div class="card-desc" style="margin-top:6px;">${esc(s.checks || s.description || '')}</div>
        </div>
        <div class="card-meta">
          <span style="color:var(--amber);">${esc(s.target || 'Source 2')}</span>
          <span style="color:var(--emerald);font-weight:600;">View Code &rarr;</span>
        </div>
      </div>`).join('');
    grid.querySelectorAll('[data-sim-id]').forEach((el) => {
      el.onclick = () => openSimModal(el.dataset.simId);
    });
  }

  function openSimModal(id) {
    const s = (state.simulators || []).find((x) => String(x.id) === String(id));
    if (!s) return;
    $('detailTitle').textContent = s.title || s.name;
    const cid = 'simcode_' + s.id;
    $('detailBody').innerHTML = `
      <div style="display:flex;flex-wrap:wrap;gap:8px;margin-bottom:12px;">
        <span class="pill amber">${esc(s.target || '')}</span>
        <span class="pill sky">${esc(s.name || '')}</span>
        <span class="pill">${esc(s.runner || '')}</span>
      </div>
      <p style="color:var(--text-2);line-height:1.65;margin:0 0 14px;">${esc(s.description || s.checks || '')}</p>
      <div class="code-block">
        <div class="code-block-head"><span>cpp · ${esc(s.lineCount || 0)} lines</span><button class="btn sm" data-copy-id="${cid}">Copy C++20</button></div>
        <pre><code id="${cid}">${esc(s.code || '')}</code></pre>
      </div>`;
    $('detailModal').classList.add('open');
  }

  // ---------- Schemas ----------
  async function loadSchemas() {
    const wrap = $('schemasContainer');
    if (!wrap) return;
    if (!state.schemas) {
      wrap.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Loading SchemaSystem offsets (0.65 MB)...</span></div>`;
      try {
        state.schemas = await fetchJson('api/v1/schemas.json');
      } catch (e) {
        wrap.innerHTML = `<div class="loading-box" style="color:var(--rose);">Failed to load schemas.json (${esc(e.message)})</div>`;
        return;
      }
      const allMap = state.schemas.all_classes_summary || {};
      const bins = ['all', ...new Set(Object.values(allMap).map((v) => v.module || 'unknown'))].sort();
      const sel = $('schemaBin');
      if (sel) {
        sel.innerHTML = bins.map((b) => `<option value="${esc(b)}">${esc(b === 'all' ? 'All Binaries' : b)}</option>`).join('');
      }
    }
    renderSchemas();
  }

  function renderSchemas() {
    const wrap = $('schemasContainer');
    if (!wrap || !state.schemas) return;
    const q = ($('schemaSearch')?.value || '').trim().toLowerCase();

    if (state.schemaMode === 'curated') {
      const curated = Object.entries(state.schemas.curated_classes || {});
      const filtered = curated.filter(([cls, info]) => {
        if (state.schemaBin !== 'all' && info.binary !== state.schemaBin) return false;
        if (!q) return true;
        if (`${cls} ${info.binary} ${info.base || ''} ${info.size_hex || ''}`.toLowerCase().includes(q)) return true;
        return (info.fields || []).some((f) => `${f.name} ${f.type} ${f.offset_hex}`.toLowerCase().includes(q));
      });
      if (!filtered.length) {
        wrap.innerHTML = `<div class="loading-box">No matching curated schema classes</div>`;
        return;
      }
      wrap.innerHTML = `<div style="display:grid;gap:14px;">` + filtered.map(([cls, info]) => {
        const fields = (info.fields || []).filter((f) => {
          if (!q || `${cls} ${info.binary} ${info.base || ''}`.toLowerCase().includes(q)) return true;
          return `${f.name} ${f.type} ${f.offset_hex}`.toLowerCase().includes(q);
        });
        const shown = fields.slice(0, 80);
        return `
          <div class="card">
            <div style="display:flex;flex-wrap:wrap;justify-content:space-between;align-items:center;gap:10px;">
              <div>
                <div style="display:flex;flex-wrap:wrap;align-items:center;gap:8px;">
                  <span class="mono" style="font-size:1.02rem;font-weight:700;color:#fff;">${esc(cls)}</span>
                  <span class="pill amber">${esc(info.binary)}</span>
                  <span class="pill">${esc(info.size_hex || '')} (${esc(info.size)} B)</span>
                  ${info.base ? `<span class="mono" style="font-size:0.74rem;color:var(--text-3);">: ${esc(info.base)}</span>` : ''}
                </div>
              </div>
              <button class="btn sm" data-copy-schema="${esc(cls)}">Copy JSON</button>
            </div>
            <div class="table-wrap" style="margin:0;">
              <table class="data-table">
                <thead><tr><th>Offset</th><th>Field</th><th>Type</th><th></th></tr></thead>
                <tbody>
                  ${shown.map((f) => `
                    <tr>
                      <td class="mono-cell" style="color:var(--amber);white-space:nowrap;">${esc(f.offset_hex)}</td>
                      <td class="mono-cell" style="color:#fff;">${esc(f.name)}</td>
                      <td class="mono-cell" style="color:var(--sky);">${esc(f.type)}</td>
                      <td style="text-align:right;white-space:nowrap;"><button class="btn sm" data-copy-text="${esc(f.offset_hex)}">Copy</button></td>
                    </tr>`).join('')}
                </tbody>
              </table>
            </div>
            ${fields.length > shown.length ? `<div class="mono" style="font-size:0.74rem;color:var(--text-3);">Showing first ${shown.length} of ${fields.length} fields — download schemas.json for the full layout.</div>` : ''}
          </div>`;
      }).join('') + `</div>`;
      return;
    }

    // All 2,283 classes summary (paginated 40 rows/page)
    const entries = Object.entries(state.schemas.all_classes_summary || {});
    const filtered = entries.filter(([cls, info]) => {
      if (state.schemaBin !== 'all' && info.module !== state.schemaBin) return false;
      if (!q) return true;
      return `${cls} ${info.module} ${info.base || ''} ${info.size_hex || ''}`.toLowerCase().includes(q);
    });
    const totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
    state.schemaPage = Math.min(state.schemaPage, totalPages - 1);
    const slice = filtered.slice(state.schemaPage * PAGE_SIZE, (state.schemaPage + 1) * PAGE_SIZE);
    wrap.innerHTML = `
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>Class</th><th>Module</th><th>Base</th><th>Size</th><th>Fields</th></tr></thead>
          <tbody>
            ${slice.map(([cls, info]) => `
              <tr>
                <td class="mono-cell" style="color:#fff;">${esc(cls)}</td>
                <td class="mono-cell" style="color:var(--amber);">${esc(info.module)}</td>
                <td class="mono-cell">${esc(info.base || '-')}</td>
                <td class="mono-cell" style="color:var(--sky);">${esc(info.size_hex || info.size)}</td>
                <td class="mono-cell">${esc(info.field_count ?? 0)}</td>
              </tr>`).join('') || `<tr><td colspan="5" style="text-align:center;padding:24px;color:var(--text-3);">No matching classes</td></tr>`}
          </tbody>
        </table>
      </div>
      <div class="pager">
        <span>${filtered.length.toLocaleString()} classes &middot; Page ${state.schemaPage + 1} / ${totalPages}</span>
        <div style="display:flex;gap:8px;">
          <button class="btn sm" id="schemaPrev" ${state.schemaPage === 0 ? 'disabled' : ''}>Prev</button>
          <button class="btn sm" id="schemaNext" ${state.schemaPage >= totalPages - 1 ? 'disabled' : ''}>Next</button>
        </div>
      </div>`;
    $('schemaPrev')?.addEventListener('click', () => { if (state.schemaPage > 0) { state.schemaPage--; renderSchemas(); resetPanelScroll('panel-schemas'); } });
    $('schemaNext')?.addEventListener('click', () => { state.schemaPage++; renderSchemas(); resetPanelScroll('panel-schemas'); });
  }

  // ---------- ConVars ----------
  async function loadConvars() {
    const body = $('convarsBody');
    if (!body) return;
    if (!state.convars) {
      body.innerHTML = `<tr><td colspan="4"><div class="loading-box"><div class="spinner"></div><span>Loading 4,802 ConVars...</span></div></td></tr>`;
      try {
        const d = await fetchJson('api/v1/convars.json');
        state.convars = d.convars || [];
      } catch (e) {
        body.innerHTML = `<tr><td colspan="4" style="color:var(--rose);padding:24px;text-align:center;">Failed to load convars.json</td></tr>`;
        return;
      }
      const cats = ['all', ...new Set(state.convars.map((c) => c.category || 'General'))];
      const cw = $('cvarCats');
      if (cw) {
        cw.innerHTML = cats.map((c) =>
          `<button class="chip ${state.cvarCategory === c ? 'active' : ''}" data-cvar-cat="${esc(c)}">${esc(c === 'all' ? 'All' : c)}</button>`
        ).join('');
        cw.querySelectorAll('[data-cvar-cat]').forEach((b) => {
          b.onclick = () => {
            state.cvarCategory = b.dataset.cvarCat;
            state.cvarPage = 0;
            cw.querySelectorAll('.chip').forEach((x) => x.classList.toggle('active', x.dataset.cvarCat === state.cvarCategory));
            renderConvarsPage();
          };
        });
      }
    }
    renderConvarsPage();
  }

  function renderConvarsPage() {
    const body = $('convarsBody');
    if (!body || !state.convars) return;
    const q = ($('cvarSearch')?.value || '').trim().toLowerCase();
    const filtered = state.convars.filter((c) => {
      if (state.cvarCategory !== 'all' && (c.category || 'General') !== state.cvarCategory) return false;
      if (!q) return true;
      return `${c.name} ${c.binary} ${c.category} ${c.description} ${(c.flags || []).join(' ')}`.toLowerCase().includes(q);
    });
    const totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
    state.cvarPage = Math.min(state.cvarPage, totalPages - 1);
    const slice = filtered.slice(state.cvarPage * PAGE_SIZE, (state.cvarPage + 1) * PAGE_SIZE);
    body.innerHTML = slice.map((c) => `
      <tr>
        <td class="mono-cell" style="color:#fff;">${esc(c.name)}</td>
        <td class="mono-cell" style="color:var(--amber);">${esc(c.binary || '-')}</td>
        <td>${esc(c.description || '-')}</td>
        <td><button class="btn sm" data-copy-text="${esc(c.name)}">Copy</button></td>
      </tr>`).join('') || `<tr><td colspan="4" style="text-align:center;padding:28px;color:var(--text-3);">No matching ConVars</td></tr>`;
    $('cvarMeta').textContent = `${filtered.length.toLocaleString()} ConVars · Page ${state.cvarPage + 1} / ${totalPages}`;
    $('cvarPrev').disabled = state.cvarPage === 0;
    $('cvarNext').disabled = state.cvarPage >= totalPages - 1;
  }

  // ---------- Signatures (opt-in lazy load of 60MB JSON so site never freezes!) ----------
  function loadSignatures() {
    const wrap = $('sigContainer');
    if (!wrap) return;
    if (state.signatures) { renderSignaturesPage(); return; }
    wrap.innerHTML = `
      <div class="hero-card" style="text-align:center;">
        <span class="pill emerald">Build 27459479 · 21,230 / 21,230 Passing</span>
        <h2 style="margin-top:14px;">Function Signatures Database</h2>
        <p style="max-width:56ch;margin:0 auto 18px;">
          The full signatures JSON is <strong>60 MB</strong>. To keep this website instant and crash-free, it is only downloaded when you click below.
        </p>
        <button class="btn primary" id="btnFetchSigs">Load Signatures JSON</button>
      </div>`;
    $('btnFetchSigs').onclick = async () => {
      if (state.sigLoading) return;
      state.sigLoading = true;
      wrap.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Downloading &amp; indexing api/v1/signatures.json...</span></div>`;
      try {
        const d = await fetchJson('api/v1/signatures.json');
        state.signatures = d.signatures || [];
        renderSignaturesScaffold();
        renderSignaturesPage();
      } catch (e) {
        wrap.innerHTML = `<div class="loading-box" style="color:var(--rose);">Failed to load signatures.json (${esc(e.message)})</div>`;
      } finally {
        state.sigLoading = false;
      }
    };
  }

  function renderSignaturesScaffold() {
    const bins = ['all', ...new Set(state.signatures.map((s) => s.binary || 'unknown'))];
    $('sigContainer').innerHTML = `
      <div class="toolbar">
        <input id="sigSearch" class="input" placeholder="Search symbol name, RVA, VA, or byte pattern..." />
        <select id="sigBin" class="select">${bins.map((b) => `<option value="${esc(b)}">${esc(b === 'all' ? 'All Binaries' : b)}</option>`).join('')}</select>
      </div>
      <div class="table-wrap"><table class="data-table"><thead><tr><th>Binary</th><th>Symbol</th><th>VA</th><th>Action</th></tr></thead><tbody id="sigBody"></tbody></table></div>
      <div class="pager"><span id="sigMeta"></span><div style="display:flex;gap:8px;"><button class="btn sm" id="sigPrev">Prev</button><button class="btn sm" id="sigNext">Next</button></div></div>`;
    $('sigSearch').oninput = () => { state.sigPage = 0; renderSignaturesPage(); };
    $('sigBin').onchange = (e) => { state.sigBinary = e.target.value; state.sigPage = 0; renderSignaturesPage(); };
    $('sigPrev').onclick = () => { if (state.sigPage > 0) { state.sigPage--; renderSignaturesPage(); resetPanelScroll('panel-signatures'); } };
    $('sigNext').onclick = () => { state.sigPage++; renderSignaturesPage(); resetPanelScroll('panel-signatures'); };
  }

  function renderSignaturesPage() {
    const body = $('sigBody');
    if (!body || !state.signatures) return;
    const q = ($('sigSearch')?.value || '').trim().toLowerCase();
    const filtered = state.signatures.filter((s) => {
      if (state.sigBinary !== 'all' && (s.binary || 'unknown') !== state.sigBinary) return false;
      if (!q) return true;
      return `${s.name || s.symbol} ${s.binary} ${s.current_va || s.va || ''} ${s.pattern || ''}`.toLowerCase().includes(q);
    });
    const totalPages = Math.max(1, Math.ceil(filtered.length / PAGE_SIZE));
    state.sigPage = Math.min(state.sigPage, totalPages - 1);
    const slice = filtered.slice(state.sigPage * PAGE_SIZE, (state.sigPage + 1) * PAGE_SIZE);
    body.innerHTML = slice.map((s) => {
      const sym = s.name || s.symbol || 'unknown';
      const va = s.current_va || s.va || '-';
      return `<tr>
        <td class="mono-cell" style="color:var(--amber);">${esc(s.binary)}</td>
        <td class="mono-cell" style="color:#fff;">${esc(sym)}</td>
        <td class="mono-cell" style="color:var(--sky);">${esc(va)}</td>
        <td><button class="btn sm" data-copy-text="${esc(s.pattern || va)}">Copy Sig</button></td>
      </tr>`;
    }).join('');
    $('sigMeta').textContent = `${filtered.length.toLocaleString()} signatures · Page ${state.sigPage + 1} / ${totalPages}`;
    $('sigPrev').disabled = state.sigPage === 0;
    $('sigNext').disabled = state.sigPage >= totalPages - 1;
  }

  // ---------- Tools ----------
  function renderTools() {
    const ng = $('nativeToolsGrid');
    const pt = $('pyToolsBody');
    if (!ng || ng.dataset.ready) return;
    ng.dataset.ready = '1';
    ng.innerHTML = NATIVE_TOOLS.map((t, idx) => `
      <div class="card" style="animation-delay:${idx * 25}ms">
        <div>
          <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:8px;">
            <span class="pill emerald">C++20 Native</span>
            <span class="mono" style="font-size:0.78rem;color:var(--amber);font-weight:700;">${esc(t.time)}</span>
          </div>
          <div class="card-title mono">${esc(t.name)}</div>
          <div class="card-desc" style="margin-top:6px;">${esc(t.detail)}</div>
        </div>
      </div>`).join('');
    pt.innerHTML = PY_TOOLS.map(([n, d]) => `<tr><td class="mono-cell" style="color:var(--sky);">${esc(n)}</td><td>${renderTicks(d)}</td></tr>`).join('');
  }

  // ---------- Global Search (Ctrl+K) ----------
  function openSearch() {
    $('searchModal').classList.add('open');
    const inp = $('globalSearchInput');
    inp.value = '';
    renderGlobalSearch('');
    setTimeout(() => inp.focus(), 20);
  }

  function renderGlobalSearch(raw) {
    const q = raw.trim().toLowerCase();
    const out = $('globalSearchResults');
    const hits = [];

    for (const d of state.docs) {
      if (!q || `${d.title} ${d.filename} ${d.category}`.toLowerCase().includes(q)) {
        hits.push({ kind: 'DOC', title: d.title || d.filename, sub: d.filename, run: () => { switchTab('docs'); openDoc(d.id); } });
      }
      if (hits.length >= 16) break;
    }
    if (state.binaries) {
      for (const b of state.binaries) {
        if (!q || `${b.name} ${b.role}`.toLowerCase().includes(q)) {
          hits.push({ kind: 'DLL', title: b.name, sub: b.role, run: () => { switchTab('binaries'); openBinaryModal(b.name); } });
        }
        if (hits.length >= 24) break;
      }
    }
    out.innerHTML = hits.slice(0, 18).map((h, idx) =>
      `<button class="search-row" data-hit="${idx}"><div><div style="color:#fff;font-weight:600;font-size:0.88rem;">${esc(h.title)}</div><div class="mono" style="font-size:0.72rem;color:var(--text-3);">${esc(h.sub || '')}</div></div><span class="pill ${h.kind === 'DOC' ? 'amber' : 'sky'}">${h.kind}</span></button>`
    ).join('') || `<div style="padding:20px;text-align:center;color:var(--text-3);font-size:0.84rem;">No results found</div>`;
    out.querySelectorAll('[data-hit]').forEach((b) => {
      b.onclick = () => {
        $('searchModal').classList.remove('open');
        hits[Number(b.dataset.hit)].run();
      };
    });
  }

  // ---------- Modals: Progress & API ----------
  async function openProgress() {
    $('detailTitle').textContent = 'Reverse-Engineering Progress';
    if (!state.progress) {
      try { state.progress = await fetchJson('api/v1/progress.json'); } catch {}
    }
    const p = state.progress || {};
    $('detailBody').innerHTML = `
      <div class="stats-row">
        <div class="stat-card"><div class="stat-label">.pdata Coverage</div><div class="stat-val">${esc(p.full_binary_codebase_percent ?? 99.75)}%</div><div class="stat-sub">${esc((p.total_signatures ?? 551598).toLocaleString())} signatures</div></div>
        <div class="stat-card"><div class="stat-label">Reflection ABI</div><div class="stat-val">${esc(p.reflection_abi_percent ?? 100)}%</div><div class="stat-sub">Schemas, ConVars, VTables</div></div>
        <div class="stat-card"><div class="stat-label">Profiled DLLs</div><div class="stat-val">${esc(p.total_binaries ?? 45)}</div><div class="stat-sub">of ${esc(p.total_shipping_binaries ?? 102)} shipping</div></div>
      </div>
      <p style="color:var(--text-2);font-size:0.88rem;line-height:1.6;">Build <strong>27459479</strong> (Patch <strong>1.42.0.2</strong>): all <strong>21,230 / 21,230</strong> canonical signatures pass with <strong>0 broken</strong> and <strong>0 ambiguous</strong>.</p>`;
    $('detailModal').classList.add('open');
  }

  // ---------- AI Docs, Integration & Static API Tab ----------
  async function loadApiTab() {
    const wrap = $('apiContent');
    if (!wrap || wrap.dataset.ready) return;
    wrap.dataset.ready = '1';

    let meta = null;
    try { meta = await fetchJson('api/v1/index.json'); } catch {}
    const lb = meta?.latest_build || {};
    const buildId = lb.build_id || '27459479';
    const tag = lb.tag || '2026-12-16_27459479';

    const aiPrompt = `You are working on Counter-Strike 2 (Source 2) reverse engineering.
Use the cs2-reverse static API as your authoritative reference (Build ${buildId}, Patch 1.42.0.2):
- Compact index: ${BASE_URL}llms.txt
- Full reference: ${BASE_URL}llms-full.txt
- API manifest: ${BASE_URL}api/v1/index.json
- Schemas & offsets: ${BASE_URL}api/v1/schemas.json
- Signatures (RVAs + wildcard patterns): ${BASE_URL}api/v1/signatures.json
- ConVars: ${BASE_URL}api/v1/convars.json
- SDK C++20 headers: ${BASE_URL}api/v1/sdk.json
- Latest diff: ${BASE_URL}api/v1/latest_diff.json
Always verify offsets/signatures against the active build and cite binary/VA provenance.`;

    const curlSnippet = `curl -s ${BASE_URL}api/v1/index.json | jq '.latest_build'
curl -s ${BASE_URL}api/v1/convars.json | jq '.convars[] | select(.name | test("subtick"))'`;

    const pySnippet = `import urllib.request, json
base = "${BASE_URL}api/v1/"
idx = json.loads(urllib.request.urlopen(base + "index.json").read())
print("Latest build:", idx["latest_build"]["build_id"], idx["latest_build"]["tag"])
bins = json.loads(urllib.request.urlopen(base + "binaries.json").read())["binaries"]
print("Profiled DLLs:", len(bins))`;

    const selfUpdateCmds = `git clone https://github.com/Hanzkii/cs2-reverse.git && cd cs2-reverse
.\\tools\\pe_profiler.exe "<STEAM_CS2_GAME_DIR>" versions/profiles/<DATE>_<BUILD>
.\\tools\\scan_signatures.exe --dir versions/archive/<DATE>_<BUILD> --update-db
.\\tools\\generate_docs_bundle.exe
python tools/generate_portal_data.py`;

    wrap.innerHTML = `
      <div class="hero-card">
        <div style="display:flex;flex-wrap:wrap;gap:8px;align-items:center;">
          <span class="pill emerald">Build ${esc(buildId)}</span>
          <span class="pill sky">${esc(tag)}</span>
        </div>
        <h2>AI Integration &amp; Static API</h2>
        <p>Architecture docs, SchemaSystem offsets, ConVars, interfaces, VTables, C++20 SDK headers, and patch diffs as static JSON and LLM context files.</p>
        <div class="stats-row" style="margin:18px 0 0;">
          <div class="stat-card"><div class="stat-label">Core Binaries</div><div class="stat-val">${esc(lb.binaries_count ?? 45)}</div><div class="stat-sub">Valve Source 2 modules</div></div>
          <div class="stat-card"><div class="stat-label">Schema Classes</div><div class="stat-val">${esc((lb.schema_classes_count ?? 2283).toLocaleString())}</div><div class="stat-sub">100% reflection ABI</div></div>
          <div class="stat-card"><div class="stat-label">ConVars</div><div class="stat-val">${esc((lb.convars_count ?? 4802).toLocaleString())}</div><div class="stat-sub">flags &amp; subsystems</div></div>
          <div class="stat-card"><div class="stat-label">Interfaces</div><div class="stat-val">${esc((lb.interfaces_count ?? 4059).toLocaleString())}</div><div class="stat-sub">CreateInterface tokens</div></div>
        </div>
      </div>

      <h2 style="font-size:1.1rem;font-weight:700;margin:0 0 12px;color:#fff;">LLM Context Files</h2>
      <div class="card-grid" style="margin-bottom:28px;">
        <div class="card">
          <div>
            <div class="mono" style="font-size:0.74rem;color:var(--text-3);margin-bottom:8px;">Compact index &middot; ~9.4 MB</div>
            <div class="card-title mono">llms.txt</div>
            <div class="card-desc" style="margin-top:6px;">Module list, key offsets, API routes, and build metadata.</div>
          </div>
          <div class="card-meta">
            <a href="llms.txt" target="_blank" rel="noopener noreferrer">Open &nearr;</a>
            <button class="btn sm" data-copy-text="${BASE_URL}llms.txt">Copy URL</button>
          </div>
        </div>
        <div class="card">
          <div>
            <div class="mono" style="font-size:0.74rem;color:var(--text-3);margin-bottom:8px;">Full corpus &middot; ~46.7 MB</div>
            <div class="card-title mono">llms-full.txt</div>
            <div class="card-desc" style="margin-top:6px;">Full concatenated documentation and reference dump for RAG.</div>
          </div>
          <div class="card-meta">
            <a href="llms-full.txt" target="_blank" rel="noopener noreferrer">Open &nearr;</a>
            <button class="btn sm" data-copy-text="${BASE_URL}llms-full.txt">Copy URL</button>
          </div>
        </div>
      </div>

      <h2 style="font-size:1.1rem;font-weight:700;margin:0 0 12px;color:#fff;">Static JSON API v1 Endpoints</h2>
      <div class="table-wrap" style="margin-bottom:28px;">
        <table class="data-table">
          <thead><tr><th>Endpoint</th><th>Size</th><th>Contents</th><th>Actions</th></tr></thead>
          <tbody>
            ${API_ENDPOINTS.map(([label, rel, size, desc]) => `
              <tr>
                <td class="mono-cell" style="color:var(--sky);"><a href="${esc(rel)}" target="_blank" rel="noopener noreferrer">${esc(label)}</a></td>
                <td class="mono-cell" style="white-space:nowrap;">${esc(size)}</td>
                <td>${esc(desc)}</td>
                <td style="white-space:nowrap;"><button class="btn sm" data-copy-text="${BASE_URL}${esc(rel)}">Copy URL</button></td>
              </tr>`).join('')}
          </tbody>
        </table>
      </div>

      <h2 style="font-size:1.1rem;font-weight:700;margin:0 0 12px;color:#fff;">Ready-to-Use AI System Prompt</h2>
      <div class="code-block" style="margin-bottom:24px;">
        <div class="code-block-head"><span>prompt &middot; ChatGPT / Claude / Cursor / Antigravity</span><button class="btn sm" data-copy-id="aiPromptBlock">Copy Prompt</button></div>
        <pre><code id="aiPromptBlock">${esc(aiPrompt)}</code></pre>
      </div>

      <div class="code-grid-2" style="margin-bottom:24px;">
        <div class="code-block" style="margin:0;">
          <div class="code-block-head"><span>bash &middot; curl + jq</span><button class="btn sm" data-copy-id="aiCurlBlock">Copy</button></div>
          <pre><code id="aiCurlBlock">${esc(curlSnippet)}</code></pre>
        </div>
        <div class="code-block" style="margin:0;">
          <div class="code-block-head"><span>python &middot; zero dependencies</span><button class="btn sm" data-copy-id="aiPyBlock">Copy</button></div>
          <pre><code id="aiPyBlock">${esc(pySnippet)}</code></pre>
        </div>
      </div>

      <h2 style="font-size:1.1rem;font-weight:700;margin:0 0 12px;color:#fff;">Self-Update Protocol (After Any New CS2 Patch)</h2>
      <div class="code-block">
        <div class="code-block-head"><span>native C++20 + python pipeline</span><button class="btn sm" data-copy-id="aiUpdateBlock">Copy Commands</button></div>
        <pre><code id="aiUpdateBlock">${esc(selfUpdateCmds)}</code></pre>
      </div>`;
  }

  function openApi() {
    switchTab('api');
  }

  // ---------- Wire Events ----------
  document.addEventListener('DOMContentLoaded', () => {
    document.querySelectorAll('[data-tab]').forEach((b) => {
      b.onclick = () => switchTab(b.dataset.tab);
    });
    $('sidebarToggle')?.addEventListener('click', () => {
      if (state.tab !== 'docs') {
        switchTab('docs');
        requestAnimationFrame(() => {
          $('docsSidebar')?.classList.add('open');
          $('sidebarBackdrop')?.classList.add('open');
        });
        return;
      }
      const open = $('docsSidebar')?.classList.toggle('open');
      $('sidebarBackdrop')?.classList.toggle('open', !!open);
    });
    $('sidebarBackdrop')?.addEventListener('click', () => {
      $('docsSidebar')?.classList.remove('open');
      $('sidebarBackdrop')?.classList.remove('open');
    });
    $('docSearch')?.addEventListener('input', renderDocsList);
    $('binSearch')?.addEventListener('input', loadBinaries);
    $('simSearch')?.addEventListener('input', loadSimulators);
    $('cvarSearch')?.addEventListener('input', () => { state.cvarPage = 0; renderConvarsPage(); });
    $('schemaSearch')?.addEventListener('input', () => { state.schemaPage = 0; renderSchemas(); });
    $('schemaBin')?.addEventListener('change', (e) => { state.schemaBin = e.target.value; state.schemaPage = 0; renderSchemas(); });
    document.querySelectorAll('[data-schema-mode]').forEach((b) => {
      b.onclick = () => {
        state.schemaMode = b.dataset.schemaMode;
        state.schemaPage = 0;
        document.querySelectorAll('[data-schema-mode]').forEach((x) => x.classList.toggle('active', x.dataset.schemaMode === state.schemaMode));
        renderSchemas();
      };
    });
    $('cvarPrev')?.addEventListener('click', () => { if (state.cvarPage > 0) { state.cvarPage--; renderConvarsPage(); resetPanelScroll('panel-convars'); } });
    $('cvarNext')?.addEventListener('click', () => { state.cvarPage++; renderConvarsPage(); resetPanelScroll('panel-convars'); });

    document.querySelectorAll('[data-sim-cat]').forEach((b) => {
      b.onclick = () => {
        state.simCategory = b.dataset.simCat;
        document.querySelectorAll('[data-sim-cat]').forEach((x) => x.classList.toggle('active', x.dataset.simCat === state.simCategory));
        loadSimulators();
      };
    });

    $('btnToggleLab')?.addEventListener('click', () => {
      const wrap = $('labEmbedWrap');
      const hidden = wrap.style.display === 'none';
      wrap.style.display = hidden ? 'block' : 'none';
      $('btnToggleLab').textContent = hidden ? 'Collapse' : 'Expand';
    });

    $('btnSearch')?.addEventListener('click', openSearch);
    $('globalSearchInput')?.addEventListener('input', (e) => renderGlobalSearch(e.target.value));
    $('btnProgress')?.addEventListener('click', openProgress);
    $('btnApi')?.addEventListener('click', openApi);
    $('btnShare')?.addEventListener('click', () => copyText(location.href, 'Page link copied'));

    document.querySelectorAll('[data-close]').forEach((b) => {
      b.onclick = () => $(b.dataset.close)?.classList.remove('open');
    });
    document.querySelectorAll('.modal-backdrop').forEach((m) => {
      m.onclick = (e) => { if (e.target === m) m.classList.remove('open'); };
    });

    document.body.addEventListener('click', (e) => {
      const copySchema = e.target.closest?.('[data-copy-schema]')?.dataset.copySchema;
      if (copySchema && state.schemas?.curated_classes?.[copySchema]) {
        copyText(JSON.stringify(state.schemas.curated_classes[copySchema], null, 2), `${copySchema} JSON copied`);
        return;
      }
      const copyId = e.target.closest?.('[data-copy-id]')?.dataset.copyId;
      if (copyId) { copyText($(copyId)?.textContent || '', 'Code copied'); return; }
      const copyRaw = e.target.closest?.('[data-copy-text]')?.dataset.copyText;
      if (copyRaw !== undefined) copyText(copyRaw, 'Copied');
    });

    document.addEventListener('keydown', (e) => {
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'k') { e.preventDefault(); openSearch(); }
      if (e.key === 'Escape') {
        document.querySelectorAll('.modal-backdrop.open').forEach((m) => m.classList.remove('open'));
      }
    });

    window.addEventListener('message', (e) => {
      if (e.data && e.data.type === 'z3lab-height' && Number.isFinite(e.data.height)) {
        const ifr = $('z3LabIframe');
        if (ifr) ifr.style.height = Math.max(460, Math.min(1800, Math.ceil(e.data.height))) + 'px';
      }
    });

    initDocs();

    const hash = location.hash.replace('#', '').toLowerCase();
    const initialTab = TABS.includes(hash) ? hash : 'docs';
    switchTab(initialTab, false);
  });
})();
