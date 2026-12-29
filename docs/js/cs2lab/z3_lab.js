/* z3 v0.9.0 / Z3D1-Z3D2 / VCS3 / KV3 v5 Interactive Lab
 * Grounded strictly in verified CS2 Build 27459479 static analysis:
 *   tier0.dll:           0x1800c7cf0, 0x1800ca200, 0x1800c7a60, 0x1800c2b94,
 *                        0x18022b7e0, 0x18022b980, 0x18022ce00, 0x18022cfb0,
 *                        0x180276f70, 0x18027b410, 0x18027d0d0, 0x1802dc140
 *   materialsystem2.dll: 0x1800aaaf0 (Mode 6 @ 0x18011f050, Mode 7 @ 0x18012efc0)
 */
(() => {
  'use strict';

  const $ = (sel, root = document) => root.querySelector(sel);
  const $$ = (sel, root = document) => Array.from(root.querySelectorAll(sel));

  function fmtBytes(n) {
    if (!Number.isFinite(n)) return '—';
    const abs = Math.abs(n);
    if (abs >= 1048576) return `${(n / 1048576).toFixed(2)} MiB`;
    if (abs >= 1024) return `${(n / 1024).toFixed(abs >= 10240 ? 1 : 2)} KiB`;
    return `${n.toLocaleString('en-US')} B`;
  }

  function hexByte(b) {
    return b.toString(16).padStart(2, '0').toUpperCase();
  }

  function hex32(v) {
    return '0x' + (v >>> 0).toString(16).padStart(8, '0');
  }

  function escHtml(s) {
    return String(s)
      .replace(/&/g, '&amp;')
      .replace(/</g, '&lt;')
      .replace(/>/g, '&gt;')
      .replace(/"/g, '&quot;');
  }

  /* ------------------------------------------------------------------ */
  /* Tabs                                                               */
  /* ------------------------------------------------------------------ */
  $$('.tab-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      const target = btn.dataset.tab;
      $$('.tab-btn').forEach((b) => {
        const active = b === btn;
        b.classList.toggle('active', active);
        b.setAttribute('aria-selected', String(active));
      });
      $$('.panel').forEach((p) => p.classList.toggle('active', p.id === `tab-${target}`));
    });
  });

  /* ------------------------------------------------------------------ */
  /* Tab 1: Frame & Block Inspector                                     */
  /* ------------------------------------------------------------------ */
  const FRAME_PRESETS = {
    'nodict-chk': {
      hex: '27 05 80 48 65 6c 6c 6f 78 56 34 12',
      label: 'No-Dict + Checksum (b0=0x27, content=5 B "Hello", trailing 4 B XXH3-64 low-32)'
    },
    'dict-1mb': {
      hex: '17 81 80 40 80 02 6c 54 0c e6 cc 0c 03',
      label: 'Dict-ID > 1 MiB (b0=0x17, content=0x100001, extra varint=0x100, dict_id=0xe60c546c)'
    },
    'raw-multi': {
      hex: '07 0b 00 05 43 53 32 2d 7a 80 33 2d 4c 41 42 21',
      label: 'Raw Multi-Block Frame (b0=0x07, content=11 B across 2 raw blocks: "CS2-z" + "3-LAB!")'
    }
  };

  function parseHexString(input) {
    const cleaned = input.replace(/0x/gi, '').replace(/[^0-9a-fA-F]/g, '');
    if (!cleaned.length) return { bytes: [], error: 'Enter at least 1 byte of hex data.' };
    if (cleaned.length % 2 !== 0) return { bytes: [], error: 'Odd number of hex nibbles — pad each byte to 2 hex digits.' };
    const bytes = [];
    for (let i = 0; i < cleaned.length; i += 2) {
      bytes.push(parseInt(cleaned.slice(i, i + 2), 16));
    }
    return { bytes, error: null };
  }

  function decodeLeb128(bytes, start) {
    let val = 0n;
    let shift = 0n;
    let pos = start;
    while (pos < bytes.length) {
      const b = bytes[pos];
      if (pos - start >= 10 || (shift > 62n && b > 1)) {
        return { ok: false, error: `LEB128 overflow at offset ${pos} (shift=${shift}, byte=0x${hexByte(b)})`, end: pos + 1, bytesUsed: pos - start + 1 };
      }
      val |= BigInt(b & 0x7f) << shift;
      pos += 1;
      if ((b & 0x80) === 0) {
        return { ok: true, value: val, end: pos, bytesUsed: pos - start };
      }
      shift += 7n;
    }
    return { ok: false, error: `Truncated LEB128 varint starting at offset ${start}`, end: pos, bytesUsed: pos - start };
  }

  function toAsciiPreview(arr) {
    return arr.map((b) => (b >= 0x20 && b <= 0x7e ? String.fromCharCode(b) : '.')).join('');
  }

  function inspectFrame() {
    const hexEl = $('#hex-input');
    const statusEl = $('#frame-status');
    const stripEl = $('#byte-strip');
    const statsEl = $('#frame-stats');
    const b0HexEl = $('#b0-hex');
    const b0BitsEl = $('#b0-bits');
    const b0NotesEl = $('#b0-notes');
    const blkEl = $('#block-preview');
    const countEl = $('#frame-byte-count');

    const parsed = parseHexString(hexEl.value);
    if (parsed.error) {
      statusEl.className = 'callout err';
      statusEl.textContent = parsed.error;
      stripEl.innerHTML = '';
      statsEl.innerHTML = '';
      b0BitsEl.innerHTML = '';
      b0NotesEl.textContent = '';
      blkEl.textContent = '';
      countEl.textContent = '0 bytes';
      return;
    }

    const bytes = parsed.bytes;
    countEl.textContent = `${bytes.length} byte${bytes.length === 1 ? '' : 's'}`;
    const tags = bytes.map(() => ({ cls: 't-data', tag: 'data' }));
    const errors = [];
    const warnings = [];

    const b0 = bytes[0];
    const magicNibble = b0 & 0x0f;
    const hasDictId = (b0 & 0x10) !== 0;
    const hasChecksum = (b0 & 0x20) !== 0;
    const presetIdx = (b0 >> 6) & 0x03;

    tags[0] = { cls: magicNibble === 7 && !(hasDictId && b0 >= 0x40) ? 't-b0' : 't-err', tag: 'b0' };

    if (magicNibble !== 7) {
      errors.push(`Invalid magic nibble: (b0 & 0x0F) == ${magicNibble}, expected 7.`);
    }
    if (hasDictId && b0 >= 0x40) {
      errors.push(`Invalid descriptor: has_dict_id (0x10) requires b0 < 0x40 (bits 6–7 must be 0), got 0x${hexByte(b0)}.`);
    }

    // b0 bit diagram
    b0HexEl.textContent = `0x${hexByte(b0)} (0b${b0.toString(2).padStart(8, '0')})`;
    const bitMeta = [
      { bit: 7, name: 'preset[1]', color: hasDictId ? '#fb7185' : '#cbd5e1' },
      { bit: 6, name: 'preset[0]', color: hasDictId ? '#fb7185' : '#cbd5e1' },
      { bit: 5, name: 'checksum', color: '#fde68a' },
      { bit: 4, name: 'dict_id', color: '#fb7185' },
      { bit: 3, name: 'magic[3]', color: '#f59e0b' },
      { bit: 2, name: 'magic[2]', color: '#f59e0b' },
      { bit: 1, name: 'magic[1]', color: '#f59e0b' },
      { bit: 0, name: 'magic[0]', color: '#f59e0b' }
    ];
    b0BitsEl.innerHTML = bitMeta.map((m) => {
      const v = (b0 >> m.bit) & 1;
      return `<div class="bit-cell" style="border-color:${v ? m.color : 'var(--border)'}">
        <div class="b-idx">bit ${m.bit}</div>
        <div class="b-val" style="color:${v ? m.color : 'var(--text-mute)'}">${v}</div>
        <div class="b-name">${m.name}</div>
      </div>`;
    }).join('');

    b0NotesEl.innerHTML = `
      <div>Magic nibble: <code>${magicNibble}</code> (${magicNibble === 7 ? 'valid == 7' : 'INVALID != 7'})</div>
      <div><code>has_dict_id</code> (0x10): <strong>${hasDictId ? 'YES' : 'NO'}</strong> &middot; <code>has_checksum</code> (0x20): <strong>${hasChecksum ? 'YES (XXH3-64 low-32)' : 'NO'}</strong></div>
      <div>Preset slot (<code>b0 &gt;&gt; 6</code>): <strong>${hasDictId ? 'must be 0 when has_dict_id=1' : `${presetIdx} (0x1804c1590[${presetIdx}])`}</strong></div>
    `;

    let pos = 1;
    let contentSize = null;
    let extraVarint = null;
    let dictId = null;
    let checksumVal = null;

    // 1. content_size LEB128
    const cs = decodeLeb128(bytes, pos);
    for (let i = pos; i < Math.min(cs.end, bytes.length); i++) {
      tags[i] = { cls: cs.ok ? 't-size' : 't-err', tag: 'size' };
    }
    if (cs.ok) {
      contentSize = cs.value;
      pos = cs.end;
    } else {
      errors.push(cs.error);
      pos = bytes.length;
    }

    // 2. optional extra varint when content_size > 0x100000 (and has_dict_id for get_dict_id_from_frame)
    if (cs.ok && hasDictId && contentSize > 0x100000n) {
      const ex = decodeLeb128(bytes, pos);
      for (let i = pos; i < Math.min(ex.end, bytes.length); i++) {
        tags[i] = { cls: ex.ok && ex.value >= 0x10n ? 't-extra' : 't-err', tag: 'extra' };
      }
      if (ex.ok) {
        extraVarint = ex.value;
        if (ex.value < 0x10n) errors.push(`Optional second varint must be >= 0x10 (16), got ${ex.value.toString()}.`);
        pos = ex.end;
      } else {
        errors.push(`Missing/invalid optional varint for content_size > 1 MiB: ${ex.error}`);
        pos = bytes.length;
      }
    }

    // 3. optional dict_id (4 B LE)
    if (cs.ok && hasDictId && pos < bytes.length) {
      if (pos + 4 <= bytes.length) {
        dictId = (bytes[pos] | (bytes[pos + 1] << 8) | (bytes[pos + 2] << 16) | (bytes[pos + 3] << 24)) >>> 0;
        for (let i = pos; i < pos + 4; i++) tags[i] = { cls: 't-dict', tag: 'dict_id' };
        pos += 4;
      } else {
        for (let i = pos; i < bytes.length; i++) tags[i] = { cls: 't-err', tag: 'dict_id' };
        errors.push('Truncated 4-byte LE dict_id.');
        pos = bytes.length;
      }
    } else if (cs.ok && hasDictId) {
      errors.push('Expected 4-byte LE dict_id after varints.');
    }

    // Reserve trailing checksum bytes if flagged
    const dataEnd = hasChecksum ? Math.max(pos, bytes.length - 4) : bytes.length;
    if (hasChecksum) {
      if (bytes.length - pos >= 4) {
        const cOff = bytes.length - 4;
        checksumVal = (bytes[cOff] | (bytes[cOff + 1] << 8) | (bytes[cOff + 2] << 16) | (bytes[cOff + 3] << 24)) >>> 0;
        for (let i = cOff; i < bytes.length; i++) tags[i] = { cls: 't-chk', tag: 'xxh3' };
      } else {
        errors.push('Frame sets has_checksum (0x20) but fewer than 4 trailing bytes remain.');
      }
    }

    // 4. Parse blocks inside [pos, dataEnd)
    const blocks = [];
    let remaining = contentSize !== null ? Number(contentSize) : 0;
    let blkIdx = 0;
    while (cs.ok && pos < dataEnd && blkIdx < 16) {
      const hdrOff = pos;
      const bh = bytes[pos++];
      const isLast = (bh & 0x80) !== 0;
      const isComp = (bh & 0x40) !== 0;
      tags[hdrOff] = { cls: 't-blk', tag: isLast ? 'last_blk' : `blk_${blkIdx}` };

      if (!isComp) {
        const low6 = bh & 0x3f;
        if (low6 !== 0) {
          tags[hdrOff] = { cls: 't-err', tag: 'bad_raw' };
          errors.push(`Raw block #${blkIdx} at offset ${hdrOff} has non-zero low 6 bits (0x${hexByte(low6)}).`);
        }
        let uSize = remaining;
        if (!isLast) {
          const bs = decodeLeb128(bytes, pos);
          for (let i = pos; i < Math.min(bs.end, dataEnd); i++) tags[i] = { cls: bs.ok ? 't-size' : 't-err', tag: 'blk_sz' };
          if (!bs.ok) {
            errors.push(`Block #${blkIdx} uncompressed size error: ${bs.error}`);
            break;
          }
          uSize = Number(bs.value);
          pos = bs.end;
        }
        if (uSize > 0x40000) {
          errors.push(`Block #${blkIdx} uncompressed size ${uSize} exceeds max block size 0x40000 (256 KiB).`);
        }
        const avail = Math.min(uSize, Math.max(0, dataEnd - pos));
        const slice = bytes.slice(pos, pos + avail);
        for (let i = pos; i < pos + avail; i++) tags[i] = { cls: 't-data', tag: 'raw' };
        pos += avail;
        remaining = Math.max(0, remaining - uSize);
        if (avail < uSize) {
          warnings.push(`Raw block #${blkIdx} declares ${uSize} B payload, ${avail} B present in input.`);
        }
        blocks.push({ idx: blkIdx, type: 'Raw', isLast, uSize, ascii: toAsciiPreview(slice), hdr: bh, cfg: null, cSize: null, nSeq: null });
      } else {
        const flag5 = (bh >> 5) & 1;
        const cfgIdx = (bh >> 2) & 7;
        const low2 = bh & 3;
        let uSize = remaining;
        if (!isLast) {
          const bs = decodeLeb128(bytes, pos);
          for (let i = pos; i < Math.min(bs.end, dataEnd); i++) tags[i] = { cls: bs.ok ? 't-size' : 't-err', tag: 'blk_sz' };
          if (!bs.ok) { errors.push(`Compressed block #${blkIdx} uSize error: ${bs.error}`); break; }
          uSize = Number(bs.value);
          pos = bs.end;
        }
        const cSz = decodeLeb128(bytes, pos);
        for (let i = pos; i < Math.min(cSz.end, dataEnd); i++) tags[i] = { cls: cSz.ok ? 't-size' : 't-err', tag: 'cmp_sz' };
        let cSizeVal = null;
        if (cSz.ok) { cSizeVal = Number(cSz.value); pos = cSz.end; }
        else { errors.push(`Compressed block #${blkIdx} compressed_size error: ${cSz.error}`); break; }

        const nSeq = decodeLeb128(bytes, pos);
        for (let i = pos; i < Math.min(nSeq.end, dataEnd); i++) tags[i] = { cls: nSeq.ok ? 't-extra' : 't-err', tag: 'n_seq' };
        let nSeqVal = null;
        if (nSeq.ok) { nSeqVal = Number(nSeq.value); pos = nSeq.end; }
        else { warnings.push(`Compressed block #${blkIdx} truncated before num_sequences.`); }

        const avail = Math.min(cSizeVal, Math.max(0, dataEnd - pos));
        for (let i = pos; i < pos + avail; i++) tags[i] = { cls: 't-data', tag: 'stream' };
        pos += avail;
        if (avail < cSizeVal) {
          warnings.push(`Compressed block #${blkIdx} header lists ${cSizeVal} B compressed payload (${avail} B shown in preview).`);
        }
        blocks.push({ idx: blkIdx, type: 'Compressed', isLast, uSize, hdr: bh, cfg: cfgIdx, flag5, low2, cSize: cSizeVal, nSeq: nSeqVal });
      }

      blkIdx++;
      if (isLast) break;
    }

    // Status banner
    if (errors.length) {
      statusEl.className = 'callout err';
      statusEl.innerHTML = `<strong>Validation Error:</strong> ${errors.map(escHtml).join(' ')}`;
    } else if (warnings.length) {
      statusEl.className = 'callout warn';
      statusEl.innerHTML = `<strong>Header Valid (Partial Payload):</strong> ${warnings.map(escHtml).join(' ')}`;
    } else {
      statusEl.className = 'callout ok';
      statusEl.innerHTML = `<strong>Valid z3 Frame Header &amp; Blocks</strong> — decoded ${blocks.length} block${blocks.length === 1 ? '' : 's'} cleanly.`;
    }

    // Stats cards
    statsEl.innerHTML = `
      <div class="stat amber">
        <div class="label">content_size</div>
        <div class="val">${contentSize !== null ? contentSize.toLocaleString('en-US') + ' B' : 'Invalid'}</div>
        <div class="hint">${contentSize !== null ? fmtBytes(Number(contentSize)) : 'LEB128 error'}</div>
      </div>
      <div class="stat cyan">
        <div class="label">Extra Varint (&gt; 1 MiB)</div>
        <div class="val">${extraVarint !== null ? '0x' + extraVarint.toString(16) : 'None'}</div>
        <div class="hint">${extraVarint !== null ? `${extraVarint.toString()} B (&gt;= 0x10)` : 'Only when dict &amp; &gt; 1 MiB'}</div>
      </div>
      <div class="stat ${hasDictId ? 'rose' : ''}">
        <div class="label">dict_id (u32 LE)</div>
        <div class="val">${dictId !== null ? hex32(dictId) : (hasDictId ? 'Missing' : `Preset #${presetIdx}`)}</div>
        <div class="hint">${dictId === 0xe60c546c ? 'Matches VCS3 Mode 6' : dictId === 0xc832b0cc ? 'Matches VCS3 Mode 7' : (hasDictId ? 'External Z3D2 ID' : '0x1804c1590 lazy slot')}</div>
      </div>
      <div class="stat emerald">
        <div class="label">Checksum (XXH3-64)</div>
        <div class="val">${checksumVal !== null ? hex32(checksumVal) : (hasChecksum ? 'Missing' : 'Disabled')}</div>
        <div class="hint">${hasChecksum ? 'Low 32-bit LE trailer (mismatch &rarr; -12)' : 'b0 &amp; 0x20 == 0'}</div>
      </div>
    `;

    // Byte strip
    stripEl.innerHTML = bytes.map((b, i) => `
      <div class="byte-chip ${tags[i].cls}" title="Offset +0x${i.toString(16)} (${i})">
        <span class="off">+${i}</span>
        <span class="hex">${hexByte(b)}</span>
        <span class="tag">${tags[i].tag}</span>
      </div>
    `).join('');

    // Block preview
    if (!blocks.length) {
      blkEl.innerHTML = `<div class="sub">No block header decoded after frame header.</div>`;
    } else {
      blkEl.innerHTML = blocks.map((bk) => {
        if (bk.type === 'Raw') {
          return `<div class="stat" style="margin-bottom:8px;">
            <div class="label">Block #${bk.idx} &middot; RAW &middot; ${bk.isLast ? 'is_last=1' : 'is_last=0'} &middot; hdr=0x${hexByte(bk.hdr)}</div>
            <div class="val" style="font-size:0.9rem; color:var(--emerald);">"${escHtml(bk.ascii)}"</div>
            <div class="hint">Declared uncompressed size: ${bk.uSize.toLocaleString('en-US')} B (copies verbatim)</div>
          </div>`;
        }
        return `<div class="stat" style="margin-bottom:8px;">
          <div class="label">Block #${bk.idx} &middot; COMPRESSED &middot; ${bk.isLast ? 'is_last=1' : 'is_last=0'} &middot; hdr=0x${hexByte(bk.hdr)}</div>
          <div class="val" style="font-size:0.86rem; color:var(--cyan);">cfg[${bk.cfg}] (table 0x1803f86e0) &middot; flag5=${bk.flag5} &middot; low2=${bk.low2}</div>
          <div class="hint">uSize: ${bk.uSize.toLocaleString('en-US')} B &middot; compressed_size: ${bk.cSize !== null ? bk.cSize.toLocaleString('en-US') + ' B' : '—'} &middot; num_sequences: ${bk.nSeq !== null ? bk.nSeq.toLocaleString('en-US') : '—'}</div>
        </div>`;
      }).join('');
    }
  }

  $$('#tab-frame .preset-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      $$('#tab-frame .preset-btn').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      $('#hex-input').value = FRAME_PRESETS[btn.dataset.preset].hex;
      inspectFrame();
    });
  });
  $('#hex-input').addEventListener('input', inspectFrame);
  $('#hex-input').value = FRAME_PRESETS['nodict-chk'].hex;
  inspectFrame();

  /* ------------------------------------------------------------------ */
  /* Tab 2: Z3D1 / Z3D2 & VCS3 Map                                      */
  /* ------------------------------------------------------------------ */
  const TABLE_BYTES = 17 * 257; // 0x1111 = 4,369 B
  const DICT_PRESETS = {
    mode6: { fmt: 'Z3D2', id: '0xe60c546c', contentLen: 65377 - 8 - TABLE_BYTES - 4, addr: '0x18011f050', row: 'vcs-row-6' },
    mode7: { fmt: 'Z3D2', id: '0xc832b0cc', contentLen: 65365 - 8 - TABLE_BYTES - 4, addr: '0x18012efc0', row: 'vcs-row-7' },
    z3d1: { fmt: 'Z3D1', id: '0x00000000', contentLen: 16384, addr: 'custom', row: null }
  };
  let activeSeg = 'tbl';

  const SEG_INFO = {
    hdr: (fmt, hdrLen, id) => `<strong>Header (${hdrLen} B):</strong> Magic <code>${fmt === 'Z3D2' ? '0x3244335a ("Z3D2")' : '0x3144335a ("Z3D1")'}</code>${fmt === 'Z3D2' ? ` + 4-byte LE <code>dict_id = ${escHtml(id)}</code> (must be non-zero).` : ' — no <code>dict_id</code> field (<code>dict_id == 0</code>).'}`,
    tbl: () => `<strong>Codebook / Table Section (4,369 B / 0x1111):</strong> <code>17</code> (<code>0x11</code>) sequential entries of <code>257</code> (<code>0x101</code>) bytes each: <code>uint8_t enabled</code> (normalized to <code>0/1</code>) + <code>uint8_t data[256]</code>.`,
    len: (fmt, hdrLen, _id, contentLen) => `<strong><code>content_len</code> (4 B LE uint32):</strong> Located at offset <code>0x${(hdrLen + TABLE_BYTES).toString(16)}</code> (${hdrLen + TABLE_BYTES}). Value = <code>${contentLen.toLocaleString('en-US')}</code> (<code>0x${contentLen.toString(16)}</code>). Parser enforces <code>(content_len &amp; 3) == 0</code>.`,
    pay: (_fmt, _hdrLen, _id, contentLen) => `<strong>Content / History Buffer (${contentLen.toLocaleString('en-US')} B):</strong> Raw dictionary history bytes starting immediately after <code>content_len</code>.`
  };

  function renderDict() {
    const fmt = $('#dict-format').value;
    const hdrLen = fmt === 'Z3D2' ? 8 : 4;
    const idRaw = $('#dict-id-input').value.trim();
    const contentLen = Math.max(0, parseInt($('#dict-content-len').value, 10) || 0);
    const total = hdrLen + TABLE_BYTES + 4 + contentLen;

    if (fmt === 'Z3D1') {
      $('#dict-id-input').value = '0x00000000';
      $('#dict-id-input').disabled = true;
    } else {
      $('#dict-id-input').disabled = false;
    }

    const idNum = parseInt(idRaw, 16);
    const idValid = fmt === 'Z3D1' || (Number.isFinite(idNum) && (idNum >>> 0) !== 0);
    const alignOk = (contentLen & 3) === 0;
    const exactMatch = (total - hdrLen) - 0x1115 === contentLen;

    const pHdr = (hdrLen / total) * 100;
    const pTbl = (TABLE_BYTES / total) * 100;
    const pLen = (4 / total) * 100;
    const pPay = (contentLen / total) * 100;

    // Enforce visual floor with flex-grow proportional weights while preserving clear labels
    const segs = [
      { key: 'hdr', cls: 'seg-hdr', label: `Hdr`, sub: `${hdrLen} B`, w: Math.max(pHdr, 6) },
      { key: 'tbl', cls: 'seg-tbl', label: `17×257 Table`, sub: `4,369 B`, w: Math.max(pTbl, 18) },
      { key: 'len', cls: 'seg-len', label: `len`, sub: `4 B`, w: Math.max(pLen, 5) },
      { key: 'pay', cls: 'seg-pay', label: `Content Payload`, sub: `${contentLen.toLocaleString('en-US')} B (${pPay.toFixed(1)}%)`, w: Math.max(pPay, 12) }
    ];

    $('#dict-bar').innerHTML = segs.map((s) => `
      <div class="mem-seg ${s.cls} ${activeSeg === s.key ? 'active' : ''}" data-seg="${s.key}" style="flex:${s.w} 1 0;">
        <span>${s.label}</span>
        <span style="font-size:0.63rem; opacity:0.86;">${s.sub}</span>
      </div>
    `).join('');

    $$('#dict-bar .mem-seg').forEach((el) => {
      el.addEventListener('click', () => {
        activeSeg = el.dataset.seg;
        renderDict();
      });
    });

    $('#dict-seg-detail').innerHTML = SEG_INFO[activeSeg](fmt, hdrLen, fmt === 'Z3D1' ? '0x00000000' : idRaw, contentLen);

    $('#dict-stats').innerHTML = `
      <div class="stat amber">
        <div class="label">Total Container Size</div>
        <div class="val">${total.toLocaleString('en-US')} B</div>
        <div class="hint">0x${total.toString(16)} (${fmtBytes(total)})</div>
      </div>
      <div class="stat cyan">
        <div class="label">Table Section (17&times;257)</div>
        <div class="val">4,369 B</div>
        <div class="hint">0x1111 bytes at offset +${hdrLen}</div>
      </div>
      <div class="stat ${idValid ? 'emerald' : 'rose'}">
        <div class="label">Header &amp; dict_id</div>
        <div class="val">${fmt === 'Z3D1' ? '0x00000000' : escHtml(idRaw)}</div>
        <div class="hint">${idValid ? `${hdrLen}-byte header valid` : 'Z3D2 requires dict_id != 0'}</div>
      </div>
      <div class="stat ${alignOk ? 'emerald' : 'rose'}">
        <div class="label">4-Byte Alignment</div>
        <div class="val">${alignOk ? 'PASS' : 'FAIL'}</div>
        <div class="hint">content_len &amp; 3 == ${contentLen & 3}</div>
      </div>
    `;

    $('#dict-verify').innerHTML = `
      <div class="stat" style="margin-bottom:8px;">
        <div class="label">Length Check</div>
        <div class="val" style="font-size:0.86rem; color:${exactMatch ? 'var(--emerald)' : 'var(--rose)'};">
          (${total} - ${hdrLen}) - 0x1115 = ${total - hdrLen - 0x1115} == ${contentLen}
        </div>
        <div class="hint">0x1115 = 4,369 B (table) + 4 B (content_len)</div>
      </div>
      <div class="stat">
        <div class="label">Parser Result (<code>V_z3_get_dict_id</code>)</div>
        <div class="val" style="font-size:0.86rem; color:${idValid && alignOk ? 'var(--emerald)' : 'var(--rose)'};">
          ${idValid && alignOk ? `OK — returns ${fmt === 'Z3D1' ? '0 (Z3D1)' : escHtml(idRaw)}` : 'REJECTED — returns 0'}
        </div>
        <div class="hint">VCS3 pre-checks both <code>V_z3_get_frame_content_size</code> and <code>V_z3_get_dict_id_from_frame</code> before decompressing.</div>
      </div>
    `;
  }

  $$('#tab-dict .preset-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      $$('#tab-dict .preset-btn').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      const p = DICT_PRESETS[btn.dataset.dict];
      $('#dict-format').value = p.fmt;
      $('#dict-id-input').value = p.id;
      $('#dict-content-len').value = String(p.contentLen);
      ['vcs-row-6', 'vcs-row-7'].forEach((id) => $(`#${id}`).classList.toggle('hl', id === p.row));
      renderDict();
    });
  });
  $('#vcs-row-6').classList.add('hl');
  $('#dict-format').addEventListener('change', renderDict);
  $('#dict-id-input').addEventListener('input', renderDict);
  $('#dict-content-len').addEventListener('input', renderDict);
  renderDict();

  /* ------------------------------------------------------------------ */
  /* Tab 3: Command Token Unpacker                                      */
  /* ------------------------------------------------------------------ */
  function buildMatrix() {
    const mx = $('#token-matrix');
    let html = `<div class="mx-hdr">ll \\ ml</div>`;
    for (let ml = 0; ml < 12; ml++) {
      html += `<div class="mx-hdr">${ml === 11 ? 'ml=11*' : `ml=${ml}`}</div>`;
    }
    for (let ll = 0; ll < 4; ll++) {
      html += `<div class="mx-hdr" style="justify-content:flex-start;">${ll === 3 ? 'll=3*' : `ll=${ll}`}</div>`;
      for (let ml = 0; ml < 12; ml++) {
        const c = ll * 12 + ml;
        const popLL = ll === 3;
        const popML = ml === 11;
        const cls = popLL && popML ? 'pop-both' : popLL ? 'pop-ll' : popML ? 'pop-ml' : '';
        const sub = `${popLL ? 'LL*' : ll}/${popML ? 'ML*' : ml + 3}`;
        html += `<button class="mx-cell ${cls}" data-c="${c}" title="c=${c} (0x${hexByte(c)})">
          <span class="c-num">${c}</span>
          <span class="c-sub">${sub}</span>
        </button>`;
      }
    }
    mx.innerHTML = html;
    $$('.mx-cell', mx).forEach((cell) => {
      cell.addEventListener('click', () => selectToken(parseInt(cell.dataset.c, 10)));
    });
  }

  function selectToken(c) {
    c = Math.max(0, Math.min(47, c | 0));
    $('#token-slider').value = String(c);
    const ll = Math.floor(c / 12) & 3;
    const ml = c % 12;
    const popLL = ll === 3;
    const popML = ml === 11;

    $('#token-readout').textContent = `c = ${c} (0x${hexByte(c)})`;
    $('#tok-hex-bin').textContent = `0x${hexByte(c)} / 0b${c.toString(2).padStart(8, '0')}`;
    $('#tok-ll-code').textContent = String(ll);
    $('#tok-ll-desc').textContent = popLL ? 'Pop extra litlen array' : `Inline literal length = ${ll} B`;
    $('#tok-ml-code').textContent = String(ml);
    $('#tok-ml-desc').textContent = popML ? 'Pop extra matchlen array' : `Inline match length = ${ml + 3} B (ml + 3)`;

    $('#tok-formula').innerHTML = `
      <div style="line-height:1.85;">
        <div><span class="tag-inline">ll_code</span> = (<code>${c}</code> / 12) &amp; 3 = <code>${Math.floor(c / 12)}</code> &amp; 3 = <strong>${ll}</strong></div>
        <div><span class="tag-inline">ml_code</span> = <code>${c}</code> % 12 = <strong>${ml}</strong></div>
        <div><span class="tag-inline">matchlen</span> = ${popML ? '<strong>pop(extra_matchlen)</strong>' : `<code>${ml} + 3</code> = <strong>${ml + 3}</strong> bytes`}</div>
        <div><span class="tag-inline">litlen</span> = ${popLL ? '<strong>pop(extra_litlen)</strong>' : `<strong>${ll}</strong> bytes inline`}</div>
      </div>
    `;

    $('#tok-pops').innerHTML = `
      <div class="stat ${popLL ? 'amber' : ''}">
        <div class="label">extra_litlen Pop</div>
        <div class="val">${popLL ? 'YES (pop)' : 'NO (inline)'}</div>
        <div class="hint">Triggered when ll_code == 3 (c &ge; 36)</div>
      </div>
      <div class="stat ${popML ? 'cyan' : ''}">
        <div class="label">extra_matchlen Pop</div>
        <div class="val">${popML ? 'YES (pop)' : 'NO (inline)'}</div>
        <div class="hint">Triggered when ml_code == 11 (c % 12 == 11)</div>
      </div>
    `;

    $$('#token-matrix .mx-cell').forEach((cell) => {
      cell.classList.toggle('selected', parseInt(cell.dataset.c, 10) === c);
    });
  }

  buildMatrix();
  $('#token-slider').addEventListener('input', (e) => selectToken(parseInt(e.target.value, 10)));
  $$('#tab-token .preset-btn').forEach((btn) => {
    btn.addEventListener('click', () => selectToken(parseInt(btn.dataset.tok, 10)));
  });
  selectToken(15);

  /* ------------------------------------------------------------------ */
  /* Tab 4: KV3 v5 Codec Selector                                       */
  /* ------------------------------------------------------------------ */
  const GUIDS = {
    auto: { name: 'Auto / Default', uuid: '6eb109e6-6b85-4583-a312-703a6e04068c', raw: 'e609b16e856b8345a312703a6e04068c' },
    lz4:  { name: 'LZ4',            uuid: '6847348a-63a1-4f5c-a197-53806fd9b119', raw: '8a344768a1635c4fa19753806fd9b119' },
    zstd: { name: 'ZSTD',           uuid: '6f620a00-fef0-4305-a35f-042346b1db29', raw: '000a626ff0fe0543a35f042346b1db29' },
    z3:   { name: 'z3',             uuid: '324eb283-c66b-47be-8f88-b0d13caad190', raw: '83b24e326bc6be478f88b0d13caad190' }
  };

  const kv3State = { guid: 'auto', size: 2097152, cpu: 2, ver: 5, savings: 28 };

  function renderKv3() {
    const g = GUIDS[kv3State.guid];
    $('#kv3-guid-uuid').textContent = g.uuid;
    $('#kv3-guid-raw').textContent = g.raw;
    $('#kv3-size-label').textContent = `${fmtBytes(kv3State.size)} (${kv3State.size.toLocaleString('en-US')} B)`;
    $('#kv3-savings-label').textContent = `${kv3State.savings}%`;

    const steps = [];
    let effective = kv3State.guid;
    let flag = '0x00';
    let hdr06 = '0';
    let writerFn = '—';
    let readerFn = 'FUN_1800c2910';

    steps.push({
      cls: 'cyan',
      title: `Input Encoding GUID: ${g.name}`,
      desc: `<code>FUN_1800c7cf0</code> compares 16-byte GUID (<code>${g.uuid}</code>) for payload of ${fmtBytes(kv3State.size)}.`
    });

    if (effective === 'auto') {
      if (kv3State.size < 0x80001) {
        effective = 'lz4';
        steps.push({ cls: 'pass', title: 'Auto-Dispatch → LZ4', desc: `Payload &lt; <code>0x80001</code> (512 KiB) threshold selects LZ4.` });
      } else {
        effective = 'zstd';
        steps.push({ cls: 'pass', title: 'Auto-Dispatch → ZSTD', desc: `Payload &ge; <code>0x80001</code> (512 KiB) threshold selects ZSTD.` });
      }
    }

    if (effective === 'z3') {
      if (kv3State.cpu !== 2 || kv3State.size < 0x1800) {
        const why = kv3State.cpu !== 2
          ? `<code>cpu_level == ${kv3State.cpu}</code> (requires <code>2</code>: AVX2/BMI/OSXSAVE)`
          : `<code>size == ${kv3State.size.toLocaleString('en-US')} B</code> (&lt; <code>0x1800</code> / 6 KiB)`;
        effective = 'zstd';
        steps.push({
          cls: 'warn',
          title: 'Fallback Override: z3 → ZSTD',
          desc: `<code>FUN_1800c7cf0</code> overrides GUID to ZSTD because ${why}.`
        });
      } else {
        steps.push({
          cls: 'pass',
          title: 'z3 Eligible (AVX2 + &ge; 6 KiB)',
          desc: `Enters <code>FUN_1800ca200</code> with CCtx <code>param 203 = 1</code>.`
        });
      }
    }

    if (effective === 'lz4') {
      flag = '0x01'; hdr06 = '0x4000 (16,384 B)'; writerFn = 'FUN_1800c92d0'; readerFn = 'FUN_1800c23a0';
    } else if (effective === 'zstd') {
      flag = '0x02'; hdr06 = '0'; writerFn = 'FUN_1800c98c0'; readerFn = 'FUN_1800c2510';
    } else if (effective === 'z3') {
      flag = '0x04'; hdr06 = '0'; writerFn = 'FUN_1800ca200'; readerFn = 'FUN_1800c26f0';
    }

    // z3 internal thresholds
    let threadMode = 'N/A';
    let lvlDesc = '—';
    if (effective === 'z3') {
      if (kv3State.size < 0x100) {
        steps.push({ cls: 'fail', title: 'Early Exit (&lt; 256 B)', desc: `<code>buf1_size + buf2_size &lt; 0x100</code> — returns <code>false</code> (uncompressed).` });
      }
      if (kv3State.size > 0x800000) {
        lvlDesc = 'p100=8, p101=400, p201=0';
        steps.push({ cls: 'cyan', title: 'Level Profile: &gt; 8 MiB (0x800000)', desc: `Sets <code>param 100 = 8</code>, <code>param 101 = 400</code>, <code>param 201 = 0</code>.` });
      } else if (kv3State.size > 0x100000) {
        lvlDesc = 'p100=6, p101=0, p201=1024';
        steps.push({ cls: 'cyan', title: 'Level Profile: 1–8 MiB', desc: `Sets <code>param 100 = 6</code>, <code>param 101 = 0</code>, <code>param 201 = 1024</code> (0x400).` });
      } else {
        lvlDesc = 'p100=6, p101=0';
        steps.push({ cls: 'cyan', title: 'Level Profile: &le; 1 MiB', desc: `Sets <code>param 100 = 6</code>, <code>param 101 = 0</code>.` });
      }

      if (kv3State.size > 0x100000) {
        threadMode = '4-Worker Job';
        steps.push({ cls: 'pass', title: 'Parallel Compress: 4 Workers', desc: `<code>src_size &gt; 0x100000</code> (1 MiB) → <code>V_z3_create_cjob(..., 4)</code> dispatched on <code>g_pThreadPool</code> (priority 2).` });
      } else {
        threadMode = 'Single-Thread';
        steps.push({ cls: 'pass', title: 'Single-Threaded Compress', desc: `<code>src_size &le; 0x100000</code> (1 MiB) → calls <code>V_z3_compress2</code> (<code>0x18022c400</code>).` });
      }
    }

    // Savings gate
    const savingsPass = kv3State.savings >= 5;
    if (savingsPass) {
      steps.push({
        cls: 'pass',
        title: `Savings Gate PASS (${kv3State.savings}% &ge; 5%)`,
        desc: `Commits <code>header[0x00] |= ${flag}</code> via <code>${writerFn}</code>.`
      });
    } else {
      steps.push({
        cls: 'fail',
        title: `Savings Gate FAIL (${kv3State.savings}% &lt; 5%)`,
        desc: `<code>(total_in - total_out) &lt; (total_in / 20)</code> → returns <code>false</code>, stores uncompressed (<code>0x00</code>).`
      });
      flag = '0x00';
      hdr06 = '0';
      readerFn = 'FUN_1800c2910';
    }

    // Reader v5 version gate
    if (flag === '0x04' && kv3State.ver < 5) {
      steps.push({
        cls: 'fail',
        title: 'Reader Abort (KV3 &lt; v5)',
        desc: `At <code>0x1800c2b94</code>: flag <code>0x04</code> requires magic <code>0x4b563305</code> (v5). Logs <code>"z3 compression on a KV3 binary older than v5"</code>.`
      });
    } else {
      steps.push({
        cls: 'pass',
        title: `Reader Ready (${readerFn})`,
        desc: flag === '0x04'
          ? `Decompresses frames 1 &amp; 2 via TLS <code>dctx (+0x1f0)</code>, <code>dict_id = 0</code>.`
          : `Standard KV3 binary reader path for flag <code>${flag}</code>.`
      });
    }

    $('#kv3-pipeline').innerHTML = steps.map((s, i) => `
      <div class="pipe-step ${s.cls}">
        <div class="step-num">${i + 1}</div>
        <div>
          <div class="step-title">${s.title}</div>
          <div class="step-desc">${s.desc}</div>
        </div>
      </div>
    `).join('');

    $('#kv3-stats').innerHTML = `
      <div class="stat ${flag === '0x04' ? 'emerald' : 'amber'}">
        <div class="label">header[0x00] Flag</div>
        <div class="val">${flag}</div>
        <div class="hint">${savingsPass ? effective.toUpperCase() : 'UNCOMPRESSED'}</div>
      </div>
      <div class="stat cyan">
        <div class="label">header[0x04] / [0x06]</div>
        <div class="val">0 / ${hdr06}</div>
        <div class="hint">dict_id / window size</div>
      </div>
      <div class="stat">
        <div class="label">z3 Thread Mode</div>
        <div class="val">${threadMode}</div>
        <div class="hint">Threshold: 0x100000 (1 MiB)</div>
      </div>
      <div class="stat">
        <div class="label">z3 CCtx Params</div>
        <div class="val" style="font-size:0.86rem;">${lvlDesc}</div>
        <div class="hint">param 203 = 1 when active</div>
      </div>
    `;
  }

  $$('#kv3-guid-btns .pill-btn').forEach((btn) => {
    btn.addEventListener('click', () => {
      $$('#kv3-guid-btns .pill-btn').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      kv3State.guid = btn.dataset.guid;
      renderKv3();
    });
  });

  $('#kv3-size-slider').addEventListener('input', (e) => {
    kv3State.size = Math.round(Math.pow(2, parseFloat(e.target.value)));
    renderKv3();
  });

  $$('#tab-kv3 .preset-btn[data-size]').forEach((btn) => {
    btn.addEventListener('click', () => {
      const sz = parseInt(btn.dataset.size, 10);
      kv3State.size = sz;
      $('#kv3-size-slider').value = String(Math.log2(sz));
      renderKv3();
    });
  });

  $$('#tab-kv3 .pill-btn[data-cpu]').forEach((btn) => {
    btn.addEventListener('click', () => {
      $$('#tab-kv3 .pill-btn[data-cpu]').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      kv3State.cpu = parseInt(btn.dataset.cpu, 10);
      renderKv3();
    });
  });

  $$('#tab-kv3 .pill-btn[data-ver]').forEach((btn) => {
    btn.addEventListener('click', () => {
      $$('#tab-kv3 .pill-btn[data-ver]').forEach((b) => b.classList.remove('active'));
      btn.classList.add('active');
      kv3State.ver = parseInt(btn.dataset.ver, 10);
      renderKv3();
    });
  });

  $('#kv3-savings-slider').addEventListener('input', (e) => {
    kv3State.savings = parseInt(e.target.value, 10);
    renderKv3();
  });

  renderKv3();
})();
