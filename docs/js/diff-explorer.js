/* ==========================================================================
   cs2-reverse — Patch Diff & Archived Patches Explorer
   Loads api/v1/diffs/index.json + sharded pair JSONs on demand.
   Falls back gracefully to api/v1/latest_diff.json if diffs/index.json
   is not yet available. Zero external dependencies.
   ========================================================================== */
(() => {
  'use strict';

  const DEFAULT_Z3_BUILD = '27459479';
  const SIG_STATUS_CLS = {
    SHIFTED: 'amber',
    BROKEN: 'rose',
    ADDED: 'emerald',
    RESTORED: 'emerald',
    REMOVED: 'rose',
    UNCHANGED: 'sky',
  };

  const hooks = {
    onOpenDoc: null,
    toast: null,
    copy: null,
  };

  const state = {
    index: null,
    indexLoaded: false,
    fallbackMode: false,
    loading: false,
    error: null,
    cache: new Map(), // pairId -> normalized diff object
    builds: [],       // sorted newest first
    pairs: [],
    pairById: new Map(),
    pairByKey: new Map(), // `${old_tag}->${new_tag}` and `${old_build}->${new_build}`
    activePairId: null,
    fromTag: '',
    toTag: '',
    activeTab: 'binaries', // binaries | exports | schemas | interfaces | signatures
    binSearch: '',
    binStatus: 'MODIFIED', // ALL | MODIFIED | ADDED | REMOVED | UNCHANGED
    binExpanded: new Set(),
    expSearch: '',
    expMode: 'all', // all | added | removed
    schemaSearch: '',
    icSearch: '',
    sigSearch: '',
    sigStatus: 'ALL', // ALL | SHIFTED | BROKEN | ADDED | REMOVED | RESTORED
    missingPairInfo: null, // { fromTag, toTag, suggestions: [] }
  };

  const $ = (id) => document.getElementById(id);
  const esc = (s) =>
    String(s ?? '').replace(/[&<>"']/g, (c) => ({
      '&': '&amp;',
      '<': '&lt;',
      '>': '&gt;',
      '"': '&quot;',
      "'": '&#39;',
    }[c]));

  function notify(msg) {
    if (typeof hooks.toast === 'function') {
      hooks.toast(msg);
      return;
    }
    const el = $('toast');
    if (!el) return;
    el.textContent = msg;
    el.classList.add('show');
    clearTimeout(notify._t);
    notify._t = setTimeout(() => el.classList.remove('show'), 2200);
  }

  function copyText(text, label = 'Copied to clipboard') {
    if (typeof hooks.copy === 'function') {
      hooks.copy(text, label);
      return;
    }
    if (navigator.clipboard && navigator.clipboard.writeText) {
      navigator.clipboard.writeText(text).then(() => notify(label)).catch(() => notify(label));
    } else {
      notify(label);
    }
  }

  function openDoc(ref) {
    if (typeof hooks.onOpenDoc === 'function') {
      hooks.onOpenDoc(ref);
      return;
    }
    notify(`Open doc: ${ref}`);
  }

  function scrollPanelTop() {
    const panel = $('panel-diff');
    if (panel) {
      if (typeof panel.scrollTo === 'function') {
        panel.scrollTo({ top: 0, behavior: 'smooth' });
      } else {
        panel.scrollTop = 0;
      }
    }
  }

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
    if (d === 0) return { text: '0 B', cls: 'dx-delta-flat' };
    const sign = d > 0 ? '+' : '-';
    const abs = Math.abs(d);
    const text = abs >= 1048576
      ? `${sign}${(abs / 1048576).toFixed(2)} MB`
      : abs >= 1024
        ? `${sign}${(abs / 1024).toFixed(1)} KB`
        : `${sign}${Math.round(abs)} B`;
    return { text, cls: d > 0 ? 'dx-delta-pos' : 'dx-delta-neg' };
  }

  function fmtHexOrText(v) {
    if (v === null || v === undefined || v === '') return '-';
    if (typeof v === 'number' && Number.isFinite(v)) {
      return `0x${v.toString(16).toUpperCase()}`;
    }
    return String(v);
  }

  function fmtSigDelta(v) {
    if (v === null || v === undefined || v === '') return '-';
    if (typeof v === 'number' && Number.isFinite(v)) {
      if (v === 0) return '0';
      const sign = v > 0 ? '+' : '-';
      return `${sign}0x${Math.abs(v).toString(16).toUpperCase()}`;
    }
    return String(v);
  }

  function fmtNum(n) {
    const v = Number(n);
    return Number.isFinite(v) ? v.toLocaleString() : '0';
  }

  function stripHiddenPrefix(s) {
    return String(s ?? '').replace(/^\s*(?:HIDDEN\s*[:\-–—]?\s*)+/i, '').trim();
  }

  function buildMetaForTag(tag) {
    if (!tag) return null;
    const s = String(tag);
    return state.builds.find((b) => b.tag === s || String(b.build_id) === s) || null;
  }

  function buildLabel(b) {
    if (!b) return '-';
    const patch = b.patch ? ` · ${b.patch}` : '';
    const date = b.date ? ` (${b.date})` : '';
    return `${b.build_id}${patch}${date}`;
  }

  function pairIdOrKey(fromTag, toTag) {
    if (!fromTag || !toTag) return null;
    const direct = state.pairByKey.get(`${fromTag}->${toTag}`);
    if (direct) return direct;
    const fb = buildMetaForTag(fromTag);
    const tb = buildMetaForTag(toTag);
    if (fb && tb) {
      return state.pairByKey.get(`${fb.build_id}->${tb.build_id}`) || null;
    }
    return null;
  }

  function getSuggestionsForPair(fromTag, toTag) {
    const fb = buildMetaForTag(fromTag);
    const tb = buildMetaForTag(toTag);
    const matchTags = new Set([fromTag, toTag, fb?.tag, tb?.tag, fb?.build_id, tb?.build_id].filter(Boolean).map(String));
    const list = state.pairs.filter((p) =>
      matchTags.has(String(p.old_tag)) ||
      matchTags.has(String(p.new_tag)) ||
      matchTags.has(String(p.old_build)) ||
      matchTags.has(String(p.new_build))
    );
    return list.slice(0, 10);
  }

  function sortBuildsNewestFirst(builds) {
    return (builds || []).slice().sort((a, b) => {
      const da = String(a.date || a.tag || '');
      const db = String(b.date || b.tag || '');
      if (da !== db) return db.localeCompare(da);
      return Number(b.build_id || 0) - Number(a.build_id || 0);
    });
  }

  async function fetchJson(url) {
    const res = await fetch(url);
    if (!res.ok) throw new Error(`HTTP ${res.status} for ${url}`);
    return res.json();
  }

  // ---------- Normalization helpers (supports both sharded & legacy latest_diff.json) ----------
  function normalizeBinaryDiff(b) {
    const name = b.name || b.binary || 'unknown';
    const oldSize = Number(b.old_size ?? 0);
    const newSize = Number(b.new_size ?? 0);
    const delta = b.delta !== undefined ? Number(b.delta) : (b.size_delta !== undefined ? Number(b.size_delta) : (newSize - oldSize));
    const addedSample = Array.isArray(b.exports_added_sample) ? b.exports_added_sample
      : Array.isArray(b.exports_added) ? b.exports_added : [];
    const removedSample = Array.isArray(b.exports_removed_sample) ? b.exports_removed_sample
      : Array.isArray(b.exports_removed) ? b.exports_removed : [];
    const addedCount = b.exports_added_count !== undefined ? Number(b.exports_added_count)
      : (Array.isArray(b.exports_added) ? b.exports_added.length : addedSample.length);
    const removedCount = b.exports_removed_count !== undefined ? Number(b.exports_removed_count)
      : (Array.isArray(b.exports_removed) ? b.exports_removed.length : removedSample.length);
    const sections = Array.isArray(b.sections_changed) ? b.sections_changed : [];
    return {
      name,
      status: String(b.status || (delta !== 0 ? 'MODIFIED' : 'UNCHANGED')).toUpperCase(),
      old_size: oldSize,
      new_size: newSize,
      delta,
      old_size_human: b.old_size_human || null,
      new_size_human: b.new_size_human || null,
      size_delta_human: b.size_delta_human || null,
      exports_added_count: addedCount,
      exports_removed_count: removedCount,
      exports_added_sample: addedSample,
      exports_removed_sample: removedSample,
      sections_changed: sections,
    };
  }

  function normalizeSigDiffs(raw) {
    const s = raw.sig_diffs || raw.signatures || {};
    const sum = raw.summary || {};
    const samples = [];
    if (Array.isArray(s.samples)) {
      for (const r of s.samples) {
        if (Array.isArray(r)) {
          samples.push(r);
        } else if (r && typeof r === 'object') {
          samples.push([
            r.binary || r.module || '',
            r.name || r.symbol || '',
            r.old_rva ?? r.old ?? '-',
            r.new_rva ?? r.new ?? '-',
            r.delta ?? '-',
            String(r.status || 'SHIFTED').toUpperCase(),
          ]);
        }
      }
    } else if (s && typeof s === 'object') {
      // Legacy latest_diff.json may have shifted / broken / added / removed arrays
      const pushFrom = (arr, status) => {
        if (!Array.isArray(arr)) return;
        for (const r of arr.slice(0, 120)) {
          if (samples.length >= 250) break;
          samples.push([
            r.binary || r.module || '',
            r.name || r.symbol || '',
            r.old_rva ?? r.baseline_rva ?? '-',
            r.new_rva ?? r.current_rva ?? '-',
            r.delta ?? r.delta_str ?? '-',
            String(r.status || status).toUpperCase(),
          ]);
        }
      };
      pushFrom(s.shifted, 'SHIFTED');
      pushFrom(s.broken, 'BROKEN');
      pushFrom(s.added || s.restored, 'ADDED');
      pushFrom(s.removed, 'REMOVED');
    }
    return {
      shifted: Number(s.shifted_count ?? (typeof s.shifted === 'number' ? s.shifted : (Array.isArray(s.shifted) ? s.shifted.length : (sum.signatures_shifted_count ?? 0)))),
      added: Number(s.added_count ?? (typeof s.added === 'number' ? s.added : (Array.isArray(s.added) ? s.added.length : (sum.signatures_restored_count ?? 0)))),
      removed: Number(s.removed_count ?? (typeof s.removed === 'number' ? s.removed : (Array.isArray(s.removed) ? s.removed.length : 0))),
      broken: Number(s.broken_count ?? (typeof s.broken === 'number' ? s.broken : (Array.isArray(s.broken) ? s.broken.length : (sum.signatures_broken_count ?? 0)))),
      unchanged: Number(s.unchanged_count ?? (typeof s.unchanged === 'number' ? s.unchanged : (sum.signatures_unchanged_count ?? 0))),
      total: Number(s.total ?? sum.signatures_total_count ?? 0),
      samples,
    };
  }

  function normalizeSchemaDiffs(raw) {
    const s = raw.schema_diffs || raw.schemas || {};
    const sum = raw.summary || {};
    const shifted = Array.isArray(s.shifted) ? s.shifted
      : Array.isArray(s.modified) ? s.modified
      : Array.isArray(s.classes_modified) ? s.classes_modified : [];
    const added = Array.isArray(s.added) ? s.added
      : Array.isArray(s.classes_added) ? s.classes_added : [];
    const removed = Array.isArray(s.removed) ? s.removed
      : Array.isArray(s.classes_removed) ? s.classes_removed : [];
    return {
      shifted_count: Number(s.shifted_count ?? s.fields_shifted_total ?? sum.fields_shifted_total ?? sum.schema_offset_shifts ?? shifted.length),
      added_count: Number(s.added_count ?? sum.classes_added_count ?? added.length),
      removed_count: Number(s.removed_count ?? sum.classes_removed_count ?? removed.length),
      modified_count: Number(s.modified_count ?? sum.classes_modified_count ?? shifted.length),
      shifted,
      added,
      removed,
    };
  }

  function normalizeInterfaceAndCvarDiffs(raw) {
    const iDiff = raw.interface_diffs || raw.interfaces || {};
    const cDiff = raw.cvar_diffs || raw.cvars || {};
    const sum = raw.summary || {};
    const toList = (v) => (Array.isArray(v) ? v : []);
    return {
      ifAdded: toList(iDiff.added),
      ifRemoved: toList(iDiff.removed),
      ifAddedCount: Number(iDiff.added_count ?? sum.interfaces_added_count ?? toList(iDiff.added).length),
      ifRemovedCount: Number(iDiff.removed_count ?? sum.interfaces_removed_count ?? toList(iDiff.removed).length),
      cvAdded: toList(cDiff.added),
      cvRemoved: toList(cDiff.removed),
      cvAddedCount: Number(cDiff.added_count ?? sum.cvars_added_count ?? toList(cDiff.added).length),
      cvRemovedCount: Number(cDiff.removed_count ?? sum.cvars_removed_count ?? toList(cDiff.removed).length),
    };
  }

  function normalizeDiff(raw, idFallback) {
    const oldBuild = String(raw.old_build || raw.old_build_id || '');
    const newBuild = String(raw.new_build || raw.new_build_id || '');
    const oldTag = String(raw.old_tag || oldBuild);
    const newTag = String(raw.new_tag || newBuild);
    const binaryDiffs = (raw.binary_diffs || []).map(normalizeBinaryDiff);
    const exportsAddedTotal = binaryDiffs.reduce((acc, b) => acc + (b.exports_added_count || 0), 0);
    const exportsRemovedTotal = binaryDiffs.reduce((acc, b) => acc + (b.exports_removed_count || 0), 0);
    return {
      id: raw.id || idFallback || `${oldBuild}_to_${newBuild}`,
      old_tag: oldTag,
      new_tag: newTag,
      old_build: oldBuild,
      new_build: newBuild,
      old_date: raw.old_date || buildMetaForTag(oldTag)?.date || '',
      new_date: raw.new_date || buildMetaForTag(newTag)?.date || '',
      ai_overview: raw.ai_overview || {},
      summary: raw.summary || {},
      binary_diffs: binaryDiffs,
      exports_added_total: exportsAddedTotal,
      exports_removed_total: exportsRemovedTotal,
      schema_diffs: normalizeSchemaDiffs(raw),
      ic_diffs: normalizeInterfaceAndCvarDiffs(raw),
      sig_diffs: normalizeSigDiffs(raw),
    };
  }

  // ---------- Index & Data Loading ----------
  function registerPairs(pairs) {
    state.pairs = Array.isArray(pairs) ? pairs : [];
    state.pairById.clear();
    state.pairByKey.clear();
    for (const p of state.pairs) {
      if (!p || !p.id) continue;
      state.pairById.set(p.id, p);
      if (p.old_tag && p.new_tag) state.pairByKey.set(`${p.old_tag}->${p.new_tag}`, p);
      if (p.old_build && p.new_build) state.pairByKey.set(`${p.old_build}->${p.new_build}`, p);
    }
  }

  function findPresetLatestVsPrev() {
    const latest = state.builds[0];
    if (latest?.prev_diff && state.pairById.has(latest.prev_diff)) {
      return state.pairById.get(latest.prev_diff);
    }
    if (state.builds.length >= 2) {
      const p = pairIdOrKey(state.builds[1].tag, state.builds[0].tag);
      if (p) return p;
    }
    return state.pairs[0] || null;
  }

  function findPresetLatestVsBase() {
    const latest = state.builds[0];
    if (latest?.base_diff && state.pairById.has(latest.base_diff)) {
      return state.pairById.get(latest.base_diff);
    }
    const baseTag = state.index?.baseline_build;
    if (latest && baseTag) {
      const baseMeta = buildMetaForTag(baseTag);
      const p = pairIdOrKey(baseMeta?.tag || baseTag, latest.tag);
      if (p) return p;
    }
    if (state.builds.length >= 2) {
      const oldest = state.builds[state.builds.length - 1];
      const p = pairIdOrKey(oldest.tag, latest.tag);
      if (p) return p;
    }
    return state.pairs[state.pairs.length - 1] || null;
  }

  async function ensureIndex() {
    if (state.indexLoaded) return;
    try {
      const idx = await fetchJson('api/v1/diffs/index.json');
      state.index = idx;
      state.fallbackMode = false;
      state.builds = sortBuildsNewestFirst(idx.builds || []);
      registerPairs(idx.pairs || []);
      state.indexLoaded = true;
    } catch (_) {
      // Graceful fallback to legacy latest_diff.json
      state.fallbackMode = true;
      const legacy = await fetchJson('api/v1/latest_diff.json');
      const norm = normalizeDiff(legacy, 'latest');
      state.cache.set(norm.id, norm);
      state.builds = [
        {
          tag: norm.new_tag,
          build_id: norm.new_build,
          date: norm.new_date || '',
          patch: '1.42.0.2',
          revision: '11349698',
          cl: '2000955',
          title: norm.ai_overview?.title || `CS2 Build ${norm.new_build}`,
          modified: norm.binary_diffs.filter((b) => b.status !== 'UNCHANGED').length,
          prev_diff: norm.id,
          base_diff: norm.id,
        },
        {
          tag: norm.old_tag,
          build_id: norm.old_build,
          date: norm.old_date || '',
          patch: '',
          title: `CS2 Build ${norm.old_build}`,
          modified: 0,
          prev_diff: null,
          base_diff: null,
        },
      ];
      registerPairs([{
        id: norm.id,
        old_tag: norm.old_tag,
        new_tag: norm.new_tag,
        old_build: norm.old_build,
        new_build: norm.new_build,
        modified: norm.binary_diffs.filter((b) => b.status !== 'UNCHANGED').length,
        schema_shifts: norm.schema_diffs.shifted_count,
        sig_shifted: norm.sig_diffs.shifted,
        exports_added: norm.exports_added_total,
      }]);
      state.activePairId = norm.id;
      state.fromTag = norm.old_tag;
      state.toTag = norm.new_tag;
      state.indexLoaded = true;
    }
  }

  async function selectPair(pairId, opts = {}) {
    if (!pairId) return;
    const meta = state.pairById.get(pairId);
    state.missingPairInfo = null;
    state.activePairId = pairId;
    if (meta) {
      state.fromTag = meta.old_tag;
      state.toTag = meta.new_tag;
    }
    state.binExpanded.clear();
    state.error = null;

    if (opts.scroll) scrollPanelTop();

    if (state.cache.has(pairId)) {
      const cached = state.cache.get(pairId);
      state.fromTag = cached.old_tag;
      state.toTag = cached.new_tag;
      render();
      return;
    }

    state.loading = true;
    render();
    try {
      const raw = await fetchJson(`api/v1/diffs/${encodeURIComponent(pairId)}.json`);
      const norm = normalizeDiff(raw, pairId);
      state.cache.set(pairId, norm);
      state.fromTag = norm.old_tag;
      state.toTag = norm.new_tag;
    } catch (e) {
      state.error = `Failed to load diff shard "${pairId}" (${e.message})`;
    } finally {
      state.loading = false;
      render();
    }
  }

  async function open(pairIdOverride = null) {
    const el = $('diffContent');
    if (!el) return;

    if (!state.indexLoaded) {
      el.innerHTML = `<div class="loading-box"><div class="spinner"></div><span>Loading patch diff archive index...</span></div>`;
      try {
        await ensureIndex();
      } catch (e) {
        el.innerHTML = `<div class="loading-box" style="color:var(--rose);">Failed to load patch diff data (${esc(e.message)})</div>`;
        return;
      }
    }

    if (pairIdOverride && state.pairById.has(pairIdOverride)) {
      await selectPair(pairIdOverride);
      return;
    }

    if (!state.activePairId) {
      const initial = findPresetLatestVsPrev();
      if (initial) {
        await selectPair(initial.id);
        return;
      }
    }

    render();
  }

  // ---------- Briefing Export ----------
  function buildBriefingMarkdown(d) {
    const ai = d.ai_overview || {};
    const toMeta = buildMetaForTag(d.new_tag);
    const modBins = d.binary_diffs.filter((b) => b.status !== 'UNCHANGED');
    const lines = [];
    lines.push(`# ${ai.title || `CS2 Build ${d.old_build} -> ${d.new_build}`}`);
    lines.push(`- Range: \`${d.old_tag}\` -> \`${d.new_tag}\``);
    if (toMeta?.patch) lines.push(`- Patch: ${toMeta.patch}`);
    if (toMeta?.revision) lines.push(`- SourceRevision: ${toMeta.revision}${toMeta.cl ? ` (CL ${toMeta.cl})` : ''}`);
    lines.push(`- Modified binaries: ${modBins.length}`);
    lines.push(`- Schema shifts: ${d.schema_diffs.shifted_count} (added: ${d.schema_diffs.added_count}, removed: ${d.schema_diffs.removed_count})`);
    lines.push(`- Exports: +${d.exports_added_total} / -${d.exports_removed_total}`);
    lines.push(`- Signatures: ${d.sig_diffs.shifted} shifted, ${d.sig_diffs.broken} broken`);
    if (ai.executive_summary) {
      lines.push('');
      lines.push(ai.executive_summary);
    }
    const items = ai.items_added || [];
    if (items.length) {
      lines.push('');
      lines.push('## Highlights');
      for (const it of items) {
        const isHidden = String(it).toLowerCase().includes('hidden');
        const clean = stripHiddenPrefix(it);
        lines.push(`- ${isHidden ? '[HIDDEN] ' : ''}${clean}`);
      }
    }
    if (modBins.length) {
      lines.push('');
      lines.push('## Top Binary Deltas');
      for (const b of modBins.slice(0, 15)) {
        const dt = b.size_delta_human || fmtDelta(b.old_size, b.new_size, b.delta).text;
        lines.push(`- \`${b.name}\`: ${b.status} (${dt})`);
      }
    }
    return lines.join('\n');
  }

  // ---------- Render Sections ----------
  function renderComparator() {
    const prevPair = findPresetLatestVsPrev();
    const basePair = findPresetLatestVsBase();
    const isPrevActive = prevPair && state.activePairId === prevPair.id && !state.missingPairInfo;
    const isBaseActive = basePair && state.activePairId === basePair.id && !state.missingPairInfo;

    const options = (selectedTag) => state.builds.map((b) =>
      `<option value="${esc(b.tag)}"${b.tag === selectedTag ? ' selected' : ''}>${esc(buildLabel(b))}</option>`
    ).join('');

    return `
      <div class="dx-comparator">
        <div class="dx-comp-selects">
          <label class="dx-field">
            <span class="dx-field-label">From Build</span>
            <select id="dxFromSelect" class="select dx-select">${options(state.fromTag)}</select>
          </label>
          <span class="dx-arrow" aria-hidden="true">&rarr;</span>
          <label class="dx-field">
            <span class="dx-field-label">To Build</span>
            <select id="dxToSelect" class="select dx-select">${options(state.toTag)}</select>
          </label>
        </div>
        <div class="dx-comp-presets">
          <button class="btn sm ${isPrevActive ? 'primary' : ''}" id="dxPresetPrev"${prevPair ? '' : ' disabled'}>Latest vs Previous</button>
          <button class="btn sm ${isBaseActive ? 'primary' : ''}" id="dxPresetBase"${basePair ? '' : ' disabled'}>Latest vs Baseline</button>
          ${state.fallbackMode ? `<span class="pill amber" title="Showing legacy latest_diff.json fallback">Fallback Mode</span>` : `<span class="pill">${state.pairs.length} precomputed pairs</span>`}
        </div>
      </div>`;
  }

  function renderMissingPairCard() {
    const info = state.missingPairInfo;
    if (!info) return '';
    return `
      <div class="dx-empty-card">
        <div class="dx-empty-title">No direct precomputed diff shard for <code>${esc(info.fromTag)}</code> &rarr; <code>${esc(info.toTag)}</code></div>
        <p class="dx-empty-sub">Static diffs are precomputed to stay fast and lightweight. Pick one of the available comparisons for these builds:</p>
        <div class="dx-suggest-grid">
          ${info.suggestions.map((p) => `
            <button class="dx-suggest-btn" data-dx-pair="${esc(p.id)}">
              <span class="mono">${esc(p.old_build || p.old_tag)} &rarr; ${esc(p.new_build || p.new_tag)}</span>
              <span class="dx-suggest-meta">${fmtNum(p.modified)} mod &middot; ${fmtNum(p.sig_shifted)} sig shifted</span>
            </button>`).join('') || `<span class="dx-muted">No matching shards found.</span>`}
        </div>
      </div>`;
  }

  function renderHero(d) {
    const ai = d.ai_overview || {};
    const toMeta = buildMetaForTag(d.new_tag);
    const latestBuild = state.index?.latest_build || state.builds[0]?.build_id || DEFAULT_Z3_BUILD;
    const isLatest = String(d.new_build) === String(latestBuild) || String(d.new_build) === DEFAULT_Z3_BUILD;
    const isZ3Build = String(d.new_build) === DEFAULT_Z3_BUILD;
    const items = Array.isArray(ai.items_added) ? ai.items_added : [];
    const subsystems = Array.isArray(ai.subsystems) ? ai.subsystems : [];

    return `
      <div class="hero-card dx-hero">
        <div class="dx-badge-row">
          ${isLatest ? `<span class="pill amber">Latest Patch</span>` : `<span class="pill">Archived Comparison</span>`}
          ${toMeta?.patch ? `<span class="pill sky">Patch ${esc(toMeta.patch)}</span>` : ''}
          <span class="pill">${esc(d.old_build || d.old_tag)} &rarr; ${esc(d.new_build || d.new_tag)}</span>
          ${toMeta?.revision ? `<span class="pill">SourceRevision ${esc(toMeta.revision)}${toMeta.cl ? ` (CL ${esc(toMeta.cl)})` : ''}</span>` : ''}
          ${isZ3Build ? `<span class="pill emerald">Hidden: z3 v0.9.0 / VCS3</span>` : ''}
        </div>
        <h2>${esc(ai.title || `CS2 Build ${d.old_build} -> ${d.new_build}`)}</h2>
        ${ai.executive_summary ? `<p>${esc(ai.executive_summary)}</p>` : `<p>Structural PE, export, schema, interface, ConVar, and signature comparison between builds <code>${esc(d.old_build)}</code> and <code>${esc(d.new_build)}</code>.</p>`}
        ${subsystems.length ? `
          <div class="dx-subsystems">
            ${subsystems.slice(0, 8).map((s) => `<span class="pill sky">${esc(typeof s === 'string' ? s : (s.name || s.label || ''))}</span>`).join('')}
          </div>` : ''}
        ${items.length ? `
          <ul class="highlight-list">
            ${items.map((it) => {
              const raw = String(it ?? '');
              const isHidden = /\bhidden\b/i.test(raw);
              const clean = stripHiddenPrefix(raw);
              return `<li><span class="pill ${isHidden ? 'emerald' : 'sky'}">${isHidden ? 'HIDDEN' : 'DELTA'}</span><span>${esc(clean)}</span></li>`;
            }).join('')}
          </ul>` : ''}
        <div class="dx-hero-actions">
          <button class="btn primary" id="dxCopyBriefing">Copy Briefing</button>
          ${isZ3Build ? `
            <a href="z3-lab.html" class="btn">Open z3 v0.9.0 Lab &nearr;</a>
            <button class="btn" id="dxOpenZ3Doc">Read z3 Spec</button>
            <button class="btn" id="dxOpenKv3Doc">Read KV3 v5 Spec</button>` : ''}
        </div>
      </div>`;
  }

  function renderStats(d) {
    const modBins = d.binary_diffs.filter((b) => b.status !== 'UNCHANGED');
    const addedBins = d.binary_diffs.filter((b) => b.status === 'ADDED').length;
    const removedBins = d.binary_diffs.filter((b) => b.status === 'REMOVED').length;
    const sc = d.schema_diffs;
    const sg = d.sig_diffs;
    const topBins = modBins
      .slice()
      .sort((a, b) => Math.abs(b.delta || 0) - Math.abs(a.delta || 0))
      .slice(0, 2)
      .map((b) => `${b.name.replace(/\.dll$/i, '')} ${fmtDelta(b.old_size, b.new_size, b.delta).text}`)
      .join(' · ');

    return `
      <div class="stats-row dx-stats">
        <div class="stat-card">
          <div class="stat-label">Modified Binaries</div>
          <div class="stat-val">${fmtNum(modBins.length)}</div>
          <div class="stat-sub">${topBins || `${addedBins} added · ${removedBins} removed`}</div>
        </div>
        <div class="stat-card">
          <div class="stat-label">Schema Shifts</div>
          <div class="stat-val">${fmtNum(sc.shifted_count)}</div>
          <div class="stat-sub">${sc.shifted_count === 0 && sc.added_count === 0 && sc.removed_count === 0 ? 'Clean ABI stability' : `+${fmtNum(sc.added_count)} added · -${fmtNum(sc.removed_count)} removed`}</div>
        </div>
        <div class="stat-card">
          <div class="stat-label">Exports Delta</div>
          <div class="stat-val dx-split-val"><span class="dx-delta-pos">+${fmtNum(d.exports_added_total)}</span><span class="dx-split-sep">/</span><span class="dx-delta-neg">-${fmtNum(d.exports_removed_total)}</span></div>
          <div class="stat-sub">Exported C/C++ symbols</div>
        </div>
        <div class="stat-card">
          <div class="stat-label">Signature Shifts</div>
          <div class="stat-val">${fmtNum(sg.shifted)}</div>
          <div class="stat-sub">${sg.broken > 0 ? `<span class="dx-delta-neg">${fmtNum(sg.broken)} broken</span>` : '0 broken'} · ${fmtNum(sg.unchanged)} unchanged</div>
        </div>
      </div>`;
  }

  function renderTabsBar(d) {
    const modCount = d.binary_diffs.filter((b) => b.status !== 'UNCHANGED').length;
    const expCount = d.exports_added_total + d.exports_removed_total;
    const schemaCount = d.schema_diffs.shifted_count + d.schema_diffs.added_count + d.schema_diffs.removed_count;
    const ic = d.ic_diffs;
    const icCount = ic.ifAddedCount + ic.ifRemovedCount + ic.cvAddedCount + ic.cvRemovedCount;
    const sigCount = d.sig_diffs.shifted + d.sig_diffs.broken + d.sig_diffs.added + d.sig_diffs.removed;

    const tabs = [
      ['binaries', `Binaries (${modCount})`],
      ['exports', `Exports (${fmtNum(expCount)})`],
      ['schemas', `Schemas (${schemaCount})`],
      ['interfaces', `Interfaces & ConVars (${icCount})`],
      ['signatures', `Signatures (${fmtNum(sigCount)})`],
    ];
    return `
      <div class="dx-tabs" role="tablist" aria-label="Diff detail sections">
        ${tabs.map(([id, label]) => `
          <button class="dx-tab ${state.activeTab === id ? 'active' : ''}" role="tab" aria-selected="${state.activeTab === id}" data-dx-tab="${id}">${esc(label)}</button>`).join('')}
      </div>`;
  }

  function renderBinariesTab(d) {
    const q = state.binSearch.trim().toLowerCase();
    const list = d.binary_diffs.filter((b) => {
      if (state.binStatus !== 'ALL' && b.status !== state.binStatus) return false;
      if (!q) return true;
      return `${b.name} ${b.status}`.toLowerCase().includes(q);
    });

    const statuses = ['MODIFIED', 'ALL', 'ADDED', 'REMOVED', 'UNCHANGED'];
    const rowsHtml = list.map((b) => {
      const oldTxt = b.old_size_human || fmtBytes(b.old_size);
      const newTxt = b.new_size_human || fmtBytes(b.new_size);
      const delta = b.size_delta_human
        ? {
            text: b.size_delta_human,
            cls: String(b.size_delta_human).startsWith('+') ? 'dx-delta-pos' : String(b.size_delta_human).startsWith('-') ? 'dx-delta-neg' : 'dx-delta-flat',
          }
        : fmtDelta(b.old_size, b.new_size, b.delta);
      const hasDetails = b.exports_added_count > 0 || b.exports_removed_count > 0 || b.sections_changed.length > 0;
      const expanded = state.binExpanded.has(b.name);
      const statusCls = b.status === 'ADDED' ? 'emerald' : b.status === 'REMOVED' ? 'rose' : b.status === 'MODIFIED' ? 'amber' : '';

      let detailRow = '';
      if (expanded && hasDetails) {
        detailRow = `
          <tr class="dx-detail-row">
            <td colspan="6">
              <div class="dx-detail-grid">
                ${b.sections_changed.length ? `
                  <div class="dx-detail-block">
                    <div class="dx-detail-label">Changed PE Sections</div>
                    <div class="dx-chip-wrap">${b.sections_changed.map((s) => `<span class="pill sky mono">${esc(typeof s === 'string' ? s : `${s.name || s.section}: ${s.delta || ''}`)}</span>`).join('')}</div>
                  </div>` : ''}
                ${b.exports_added_count > 0 ? `
                  <div class="dx-detail-block">
                    <div class="dx-detail-label">Added Exports (+${fmtNum(b.exports_added_count)})</div>
                    <div class="dx-sym-list">${b.exports_added_sample.slice(0, 16).map((s) => `<code class="dx-sym-add">${esc(s)}</code>`).join('') || '<span class="dx-muted">No sample recorded</span>'}</div>
                  </div>` : ''}
                ${b.exports_removed_count > 0 ? `
                  <div class="dx-detail-block">
                    <div class="dx-detail-label">Removed Exports (-${fmtNum(b.exports_removed_count)})</div>
                    <div class="dx-sym-list">${b.exports_removed_sample.slice(0, 16).map((s) => `<code class="dx-sym-rem">${esc(s)}</code>`).join('') || '<span class="dx-muted">No sample recorded</span>'}</div>
                  </div>` : ''}
              </div>
            </td>
          </tr>`;
      }

      return `
        <tr class="${hasDetails ? 'dx-row-expandable' : ''}"${hasDetails ? ` data-dx-bin="${esc(b.name)}"` : ''}>
          <td class="mono-cell dx-bin-name">${hasDetails ? `<span class="dx-caret">${expanded ? '&#9662;' : '&#9656;'}</span>` : '<span class="dx-caret-spacer"></span>'}${esc(b.name)}</td>
          <td><span class="pill ${statusCls}">${esc(b.status)}</span></td>
          <td class="mono-cell dx-nowrap">${esc(oldTxt)}</td>
          <td class="mono-cell dx-nowrap">${esc(newTxt)}</td>
          <td class="mono-cell dx-nowrap ${delta.cls}">${esc(delta.text)}</td>
          <td class="mono-cell dx-nowrap">
            ${b.exports_added_count || b.exports_removed_count
              ? `<span class="dx-delta-pos">+${b.exports_added_count}</span> <span class="dx-muted">/</span> <span class="dx-delta-neg">-${b.exports_removed_count}</span>`
              : `<span class="dx-muted">-</span>`}
          </td>
        </tr>${detailRow}`;
    }).join('');

    return `
      <div class="dx-toolbar">
        <input id="dxBinSearch" class="input" placeholder="Search binary name..." value="${esc(state.binSearch)}" autocomplete="off" />
        <div class="dx-filter-pills">
          ${statuses.map((st) => `<button class="chip ${state.binStatus === st ? 'active' : ''}" data-dx-bin-status="${st}">${st}</button>`).join('')}
        </div>
      </div>
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>Binary</th><th>Status</th><th>Old Size</th><th>New Size</th><th>Delta</th><th>Exports</th></tr></thead>
          <tbody>${rowsHtml || `<tr><td colspan="6" class="dx-empty-cell">No binaries match the current filter.</td></tr>`}</tbody>
        </table>
      </div>`;
  }

  function renderExportsTab(d) {
    const q = state.expSearch.trim().toLowerCase();
    const withExports = d.binary_diffs.filter((b) =>
      b.exports_added_count > 0 || b.exports_removed_count > 0 ||
      b.exports_added_sample.length > 0 || b.exports_removed_sample.length > 0
    );

    const blocks = [];
    for (const b of withExports) {
      const added = state.expMode === 'removed' ? [] : b.exports_added_sample.filter((s) => !q || `${b.name} ${s}`.toLowerCase().includes(q));
      const removed = state.expMode === 'added' ? [] : b.exports_removed_sample.filter((s) => !q || `${b.name} ${s}`.toLowerCase().includes(q));
      if (q && !added.length && !removed.length && !b.name.toLowerCase().includes(q)) continue;
      if (!added.length && !removed.length) continue;

      blocks.push(`
        <div class="dx-exp-card">
          <div class="dx-exp-head">
            <span class="mono dx-exp-bin">${esc(b.name)}</span>
            <div class="dx-exp-counts">
              ${b.exports_added_count ? `<span class="pill emerald">+${fmtNum(b.exports_added_count)} added</span>` : ''}
              ${b.exports_removed_count ? `<span class="pill rose">-${fmtNum(b.exports_removed_count)} removed</span>` : ''}
            </div>
          </div>
          ${added.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Added Sample (${added.length})</div><div class="dx-sym-list">${added.map((s) => `<code class="dx-sym-add">${esc(s)}</code>`).join('')}</div></div>` : ''}
          ${removed.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Removed Sample (${removed.length})</div><div class="dx-sym-list">${removed.map((s) => `<code class="dx-sym-rem">${esc(s)}</code>`).join('')}</div></div>` : ''}
        </div>`);
    }

    return `
      <div class="dx-toolbar">
        <input id="dxExpSearch" class="input" placeholder="Search exported symbol or binary..." value="${esc(state.expSearch)}" autocomplete="off" />
        <div class="dx-filter-pills">
          ${[['all', 'ALL'], ['added', 'ADDED'], ['removed', 'REMOVED']].map(([k, label]) =>
            `<button class="chip ${state.expMode === k ? 'active' : ''}" data-dx-exp-mode="${k}">${label}</button>`
          ).join('')}
        </div>
      </div>
      ${blocks.length ? `<div class="dx-exp-grid">${blocks.join('')}</div>` : `<div class="dx-empty-card"><div class="dx-empty-title">No export symbol samples match</div><p class="dx-empty-sub">${withExports.length ? 'Try clearing your search filter.' : 'No exported symbol additions or removals were recorded for this build pair.'}</p></div>`}`;
  }

  function renderSchemasTab(d) {
    const sc = d.schema_diffs;
    const total = sc.shifted_count + sc.added_count + sc.removed_count;
    if (total === 0 && !sc.shifted.length && !sc.added.length && !sc.removed.length) {
      return `
        <div class="dx-stable-card">
          <span class="pill emerald">ABI Stable</span>
          <h3>0 Schema Shifts</h3>
          <p>All SchemaSystem class layouts, field offsets, and inheritance chains remain unchanged between <code>${esc(d.old_build)}</code> and <code>${esc(d.new_build)}</code>.</p>
        </div>`;
    }
    const q = state.schemaSearch.trim().toLowerCase();
    const rows = [];
    for (const r of sc.shifted) rows.push({ kind: 'SHIFTED', raw: r });
    for (const r of sc.added) rows.push({ kind: 'ADDED', raw: r });
    for (const r of sc.removed) rows.push({ kind: 'REMOVED', raw: r });
    const filtered = rows.filter(({ kind, raw }) => {
      if (!q) return true;
      return `${kind} ${typeof raw === 'string' ? raw : JSON.stringify(raw)}`.toLowerCase().includes(q);
    });

    return `
      <div class="dx-toolbar">
        <input id="dxSchemaSearch" class="input" placeholder="Search schema module, class, or field..." value="${esc(state.schemaSearch)}" autocomplete="off" />
        <div class="dx-filter-pills">
          <span class="pill amber">${fmtNum(sc.shifted_count)} shifted</span>
          <span class="pill emerald">+${fmtNum(sc.added_count)} added</span>
          <span class="pill rose">-${fmtNum(sc.removed_count)} removed</span>
        </div>
      </div>
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>Status</th><th>Module / Class</th><th>Field / Detail</th><th>Delta</th></tr></thead>
          <tbody>
            ${filtered.slice(0, 150).map(({ kind, raw }) => {
              const cls = kind === 'ADDED' ? 'emerald' : kind === 'REMOVED' ? 'rose' : 'amber';
              if (typeof raw === 'string') {
                return `<tr><td><span class="pill ${cls}">${kind}</span></td><td class="mono-cell" colspan="2">${esc(raw)}</td><td class="dx-muted">-</td></tr>`;
              }
              const modCls = [raw.module || raw.binary, raw.class || raw.name].filter(Boolean).join('::') || '-';
              const detail = raw.field || raw.detail || (Array.isArray(raw.fields) ? `${raw.fields.length} fields` : '-');
              const deltaTxt = raw.delta !== undefined ? fmtSigDelta(raw.delta)
                : (raw.old_offset !== undefined && raw.new_offset !== undefined ? `${fmtHexOrText(raw.old_offset)} -> ${fmtHexOrText(raw.new_offset)}` : '-');
              return `<tr>
                <td><span class="pill ${cls}">${kind}</span></td>
                <td class="mono-cell">${esc(modCls)}</td>
                <td class="mono-cell">${esc(detail)}</td>
                <td class="mono-cell dx-nowrap">${esc(deltaTxt)}</td>
              </tr>`;
            }).join('') || `<tr><td colspan="4" class="dx-empty-cell">No sample rows recorded for this build pair (${fmtNum(sc.shifted_count)} shifts reported in summary).</td></tr>`}
          </tbody>
        </table>
      </div>`;
  }

  function renderInterfacesTab(d) {
    const ic = d.ic_diffs;
    const total = ic.ifAddedCount + ic.ifRemovedCount + ic.cvAddedCount + ic.cvRemovedCount;
    if (total === 0 && !ic.ifAdded.length && !ic.ifRemoved.length && !ic.cvAdded.length && !ic.cvRemoved.length) {
      return `
        <div class="dx-stable-card">
          <span class="pill emerald">Stable Surface</span>
          <h3>No Interface or ConVar Changes</h3>
          <p>Zero exported <code>CreateInterface</code> tokens or ConVars were added or removed between <code>${esc(d.old_build)}</code> and <code>${esc(d.new_build)}</code>.</p>
        </div>`;
    }

    const q = state.icSearch.trim().toLowerCase();
    const renderEntryList = (arr, kindCls, emptyMsg) => {
      const f = arr.filter((x) => !q || (typeof x === 'string' ? x : JSON.stringify(x)).toLowerCase().includes(q));
      if (!f.length) return `<div class="dx-muted dx-small">${esc(emptyMsg)}</div>`;
      return `<div class="dx-sym-list">${f.slice(0, 120).map((x) => {
        const label = typeof x === 'string' ? x : [x.binary || x.module, x.name || x.token].filter(Boolean).join(' · ');
        return `<code class="${kindCls}">${esc(label)}</code>`;
      }).join('')}</div>`;
    };

    return `
      <div class="dx-toolbar">
        <input id="dxIcSearch" class="input" placeholder="Search interface tokens or ConVars..." value="${esc(state.icSearch)}" autocomplete="off" />
      </div>
      <div class="dx-ic-grid">
        <div class="dx-exp-card">
          <div class="dx-exp-head">
            <span class="dx-exp-bin">Interfaces</span>
            <div class="dx-exp-counts">
              <span class="pill emerald">+${fmtNum(ic.ifAddedCount)}</span>
              <span class="pill rose">-${fmtNum(ic.ifRemovedCount)}</span>
            </div>
          </div>
          ${ic.ifAdded.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Added Tokens</div>${renderEntryList(ic.ifAdded, 'dx-sym-add', 'None match')}</div>` : ''}
          ${ic.ifRemoved.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Removed Tokens</div>${renderEntryList(ic.ifRemoved, 'dx-sym-rem', 'None match')}</div>` : ''}
          ${!ic.ifAdded.length && !ic.ifRemoved.length ? `<div class="dx-muted dx-small">No interface token changes in sample.</div>` : ''}
        </div>
        <div class="dx-exp-card">
          <div class="dx-exp-head">
            <span class="dx-exp-bin">ConVars</span>
            <div class="dx-exp-counts">
              <span class="pill emerald">+${fmtNum(ic.cvAddedCount)}</span>
              <span class="pill rose">-${fmtNum(ic.cvRemovedCount)}</span>
            </div>
          </div>
          ${ic.cvAdded.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Added ConVars</div>${renderEntryList(ic.cvAdded, 'dx-sym-add', 'None match')}</div>` : ''}
          ${ic.cvRemoved.length ? `<div class="dx-exp-group"><div class="dx-detail-label">Removed ConVars</div>${renderEntryList(ic.cvRemoved, 'dx-sym-rem', 'None match')}</div>` : ''}
          ${!ic.cvAdded.length && !ic.cvRemoved.length ? `<div class="dx-muted dx-small">No ConVar changes in sample.</div>` : ''}
        </div>
      </div>`;
  }

  function renderSignaturesTab(d) {
    const sg = d.sig_diffs;
    const q = state.sigSearch.trim().toLowerCase();
    const filtered = sg.samples.filter((r) => {
      const status = String(r[5] || '').toUpperCase();
      if (state.sigStatus !== 'ALL' && status !== state.sigStatus) return false;
      if (!q) return true;
      return `${r[0]} ${r[1]} ${r[2]} ${r[3]} ${r[4]} ${status}`.toLowerCase().includes(q);
    });
    const statuses = ['ALL', 'SHIFTED', 'BROKEN', 'ADDED', 'REMOVED'];

    return `
      <div class="dx-sig-summary">
        <span class="pill amber">${fmtNum(sg.shifted)} shifted</span>
        <span class="pill ${sg.broken > 0 ? 'rose' : 'emerald'}">${fmtNum(sg.broken)} broken</span>
        <span class="pill emerald">+${fmtNum(sg.added)} added</span>
        <span class="pill rose">-${fmtNum(sg.removed)} removed</span>
        <span class="pill">${fmtNum(sg.unchanged)} unchanged</span>
      </div>
      <div class="dx-toolbar">
        <input id="dxSigSearch" class="input" placeholder="Search binary, symbol, or RVA..." value="${esc(state.sigSearch)}" autocomplete="off" />
        <div class="dx-filter-pills">
          ${statuses.map((st) => `<button class="chip ${state.sigStatus === st ? 'active' : ''}" data-dx-sig-status="${st}">${st}</button>`).join('')}
        </div>
      </div>
      <div class="table-wrap">
        <table class="data-table">
          <thead><tr><th>Binary</th><th>Symbol</th><th>Old RVA</th><th>New RVA</th><th>Delta</th><th>Status</th></tr></thead>
          <tbody>
            ${filtered.slice(0, 200).map((r) => {
              const [bin, sym, oldRva, newRva, delta, status] = r;
              const stUpper = String(status || 'SHIFTED').toUpperCase();
              const cls = SIG_STATUS_CLS[stUpper] || 'sky';
              return `<tr>
                <td class="mono-cell dx-nowrap">${esc(bin || '-')}</td>
                <td class="mono-cell dx-sym-cell">${esc(sym || 'unknown')}</td>
                <td class="mono-cell dx-nowrap">${esc(fmtHexOrText(oldRva))}</td>
                <td class="mono-cell dx-nowrap dx-sky">${esc(fmtHexOrText(newRva))}</td>
                <td class="mono-cell dx-nowrap">${esc(fmtSigDelta(delta))}</td>
                <td><span class="pill ${cls}">${esc(stUpper)}</span></td>
              </tr>`;
            }).join('') || `<tr><td colspan="6" class="dx-empty-cell">${sg.samples.length ? 'No signature samples match the filter.' : 'No signature delta samples recorded for this build pair.'}</td></tr>`}
          </tbody>
        </table>
      </div>`;
  }

  function renderTimeline() {
    if (!state.builds.length) return '';
    return `
      <section class="dx-timeline" aria-label="Archived patches timeline">
        <div class="dx-timeline-head">
          <h2>Archived Patches (${state.builds.length})</h2>
          <span class="dx-muted dx-small">Newest first &middot; Click any card action to load its precomputed diff</span>
        </div>
        <div class="dx-timeline-grid">
          ${state.builds.map((b, idx) => {
            const isLatest = idx === 0;
            const prevId = b.prev_diff && state.pairById.has(b.prev_diff) ? b.prev_diff : null;
            const baseId = b.base_diff && state.pairById.has(b.base_diff) ? b.base_diff : null;
            const isActivePrev = prevId && prevId === state.activePairId;
            const isActiveBase = baseId && baseId === state.activePairId;
            return `
              <article class="dx-patch-card ${isLatest ? 'is-latest' : ''}">
                <div>
                  <div class="dx-patch-top">
                    <div class="dx-patch-pills">
                      ${isLatest ? `<span class="pill amber">Latest</span>` : ''}
                      <span class="pill sky">Build ${esc(b.build_id)}</span>
                      ${b.patch ? `<span class="pill">${esc(b.patch)}</span>` : ''}
                      ${b.revision ? `<span class="pill">Rev ${esc(b.revision)}</span>` : ''}
                      ${b.cl ? `<span class="pill">CL ${esc(b.cl)}</span>` : ''}
                    </div>
                    <span class="mono dx-patch-date">${esc(b.date || '')}</span>
                  </div>
                  <h3 class="dx-patch-title">${esc(b.title || `CS2 Build ${b.build_id}`)}</h3>
                  <div class="dx-patch-meta">
                    <span>${fmtNum(b.modified ?? 0)} modified DLLs</span>
                    ${b.binaries ? `<span>&middot; ${fmtNum(b.binaries)} binaries</span>` : ''}
                  </div>
                </div>
                <div class="dx-patch-actions">
                  ${prevId
                    ? `<button class="btn sm ${isActivePrev ? 'primary' : ''}" data-dx-load="${esc(prevId)}">Compare w/ Previous</button>`
                    : `<span class="dx-muted dx-small">Baseline archive</span>`}
                  ${baseId && baseId !== prevId
                    ? `<button class="btn sm ${isActiveBase ? 'primary' : ''}" data-dx-load="${esc(baseId)}">Compare w/ Baseline</button>`
                    : ''}
                </div>
              </article>`;
          }).join('')}
        </div>
      </section>`;
  }

  function renderActiveTabContent(d) {
    if (state.activeTab === 'exports') return renderExportsTab(d);
    if (state.activeTab === 'schemas') return renderSchemasTab(d);
    if (state.activeTab === 'interfaces') return renderInterfacesTab(d);
    if (state.activeTab === 'signatures') return renderSignaturesTab(d);
    return renderBinariesTab(d);
  }

  function bindInputKeepFocus(id, prop) {
    const el = $(id);
    if (!el) return;
    el.oninput = (e) => {
      state[prop] = e.target.value;
      const pos = e.target.selectionStart;
      renderTabPaneOnly();
      const next = $(id);
      if (next) {
        next.focus();
        try { next.setSelectionRange(pos, pos); } catch (_) { /* ignore */ }
      }
    };
  }

  function renderTabPaneOnly() {
    const pane = $('dxTabPane');
    const d = state.activePairId ? state.cache.get(state.activePairId) : null;
    if (!pane || !d) return;
    pane.innerHTML = renderActiveTabContent(d);
    bindTabPaneEvents();
  }

  function bindTabPaneEvents() {
    bindInputKeepFocus('dxBinSearch', 'binSearch');
    bindInputKeepFocus('dxExpSearch', 'expSearch');
    bindInputKeepFocus('dxSchemaSearch', 'schemaSearch');
    bindInputKeepFocus('dxIcSearch', 'icSearch');
    bindInputKeepFocus('dxSigSearch', 'sigSearch');

    document.querySelectorAll('[data-dx-bin-status]').forEach((btn) => {
      btn.onclick = () => {
        state.binStatus = btn.dataset.dxBinStatus;
        renderTabPaneOnly();
      };
    });
    document.querySelectorAll('[data-dx-bin]').forEach((row) => {
      row.onclick = () => {
        const name = row.dataset.dxBin;
        if (state.binExpanded.has(name)) state.binExpanded.delete(name);
        else state.binExpanded.add(name);
        renderTabPaneOnly();
      };
    });
    document.querySelectorAll('[data-dx-exp-mode]').forEach((btn) => {
      btn.onclick = () => {
        state.expMode = btn.dataset.dxExpMode;
        renderTabPaneOnly();
      };
    });
    document.querySelectorAll('[data-dx-sig-status]').forEach((btn) => {
      btn.onclick = () => {
        state.sigStatus = btn.dataset.dxSigStatus;
        renderTabPaneOnly();
      };
    });
  }

  function bindEvents(d) {
    const onSelectChange = () => {
      const fromTag = $('dxFromSelect')?.value || state.fromTag;
      const toTag = $('dxToSelect')?.value || state.toTag;
      state.fromTag = fromTag;
      state.toTag = toTag;
      if (fromTag === toTag) {
        state.missingPairInfo = { fromTag, toTag, suggestions: getSuggestionsForPair(fromTag, toTag) };
        render();
        return;
      }
      const match = pairIdOrKey(fromTag, toTag);
      if (match) {
        selectPair(match.id);
      } else {
        state.missingPairInfo = { fromTag, toTag, suggestions: getSuggestionsForPair(fromTag, toTag) };
        render();
      }
    };

    $('dxFromSelect')?.addEventListener('change', onSelectChange);
    $('dxToSelect')?.addEventListener('change', onSelectChange);

    $('dxPresetPrev')?.addEventListener('click', () => {
      const p = findPresetLatestVsPrev();
      if (p) selectPair(p.id, { scroll: true });
    });
    $('dxPresetBase')?.addEventListener('click', () => {
      const p = findPresetLatestVsBase();
      if (p) selectPair(p.id, { scroll: true });
    });

    document.querySelectorAll('[data-dx-pair]').forEach((btn) => {
      btn.onclick = () => selectPair(btn.dataset.dxPair, { scroll: true });
    });
    document.querySelectorAll('[data-dx-load]').forEach((btn) => {
      btn.onclick = () => selectPair(btn.dataset.dxLoad, { scroll: true });
    });
    document.querySelectorAll('[data-dx-tab]').forEach((btn) => {
      btn.onclick = () => {
        state.activeTab = btn.dataset.dxTab;
        document.querySelectorAll('[data-dx-tab]').forEach((b) => {
          const active = b.dataset.dxTab === state.activeTab;
          b.classList.toggle('active', active);
          b.setAttribute('aria-selected', String(active));
        });
        renderTabPaneOnly();
      };
    });

    if (d) {
      $('dxCopyBriefing')?.addEventListener('click', () => {
        copyText(buildBriefingMarkdown(d), 'Patch briefing copied');
      });
      $('dxOpenZ3Doc')?.addEventListener('click', () => openDoc('z3-compression-codec'));
      $('dxOpenKv3Doc')?.addEventListener('click', () => openDoc('z3-kv3-integration'));
    }

    bindTabPaneEvents();
  }

  function render() {
    const el = $('diffContent');
    if (!el) return;

    const d = state.activePairId ? state.cache.get(state.activePairId) : null;
    let body = '';

    if (state.loading) {
      body = `<div class="loading-box"><div class="spinner"></div><span>Loading diff shard <code>${esc(state.activePairId)}</code>...</span></div>`;
    } else if (state.error) {
      body = `<div class="loading-box" style="color:var(--rose);">${esc(state.error)}</div>`;
    } else if (state.missingPairInfo) {
      body = renderMissingPairCard();
    } else if (d) {
      body = `
        ${renderHero(d)}
        ${renderStats(d)}
        ${renderTabsBar(d)}
        <div id="dxTabPane" class="dx-tab-pane">${renderActiveTabContent(d)}</div>`;
    }

    el.innerHTML = `${renderComparator()}${body}${renderTimeline()}`;
    bindEvents(d);
  }

  window.CS2DiffExplorer = {
    configure(opts = {}) {
      if (typeof opts.onOpenDoc === 'function') hooks.onOpenDoc = opts.onOpenDoc;
      if (typeof opts.toast === 'function') hooks.toast = opts.toast;
      if (typeof opts.copy === 'function') hooks.copy = opts.copy;
    },
    open,
  };
})();
