#pragma once

// Clean-room parser for CS2 Build 27459479 tier0.dll z3 v0.9.0 frame headers,
// Z3D1/Z3D2 dictionary containers, and materialsystem2.dll VCS3 DATA blocks.
//
// Binary provenance (docs/z3-compression-codec-27459479.md, image base 0x180000000):
//   - tier0.dll @ 0x18022d0a0 (V_z3_version_number): returns 900 (0x384)
//   - tier0.dll @ 0x18022d0b0 (V_z3_version_string): returns "0.9.0"
//   - tier0.dll @ 0x18022cfb0 (V_z3_get_frame_content_size): header byte 0 check + LEB128 content size
//   - tier0.dll @ 0x18022ce00 (V_z3_get_dict_id_from_frame): optional second LEB128 + 4-byte LE dict_id
//   - tier0.dll @ 0x18022cd30 (V_z3_get_dict_id): calls dictionary parser FUN_18022b980
//   - tier0.dll @ 0x18022b980 (FUN_18022b980): Z3D1/Z3D2 dictionary container parser
//   - tier0.dll @ 0x1802dc140 (FUN_1802dc140): Z3D1/Z3D2 dictionary container writer
//   - tier0.dll @ 0x180276f30 (FUN_180276f30): trailing 4-byte LE low 32-bit checksum verifier (returns 5 on mismatch)
//   - tier0.dll @ 0x180289f90 (FUN_180289f90): 8-way interleaved bitstream initializer (cursor pos>>3, pos&7, sentinel 1ULL<<63)
//   - materialsystem2.dll @ 0x1800b7510 (FUN_1800b7510): VCS3 header validation + DATA lookup (FUN_180084fe0)
//   - materialsystem2.dll @ 0x18011f050: embedded Z3D2 dict (65,377 B, dict_id 0xe60c546c)
//   - materialsystem2.dll @ 0x18012efc0: embedded Z3D2 dict (65,365 B, dict_id 0xc832b0cc)

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace cs2::tier0::z3 {

inline constexpr uint32_t kZ3VersionNumber = 900;            // 0x384 (tier0.dll @ 0x18022d0a0)
inline constexpr const char* kZ3VersionString = "0.9.0";     // tier0.dll @ 0x18022d0b0
inline constexpr uint64_t kZ3FrameErrorSize = 0xfffffffffffffffeULL; // -2 (tier0.dll @ 0x18022cfb0)

inline constexpr uint8_t kZ3FrameMagicNibble = 0x07;
inline constexpr uint8_t kZ3FrameFlagHasDictId = 0x10;
inline constexpr uint8_t kZ3FrameFlagHasChecksum = 0x20;    // trailing 4-byte LE low 32-bit XXH3-64 digest (FUN_180276f30)
inline constexpr uint8_t kZ3FrameDictMaxHeaderByte = 0x40;   // enforced as b0 < 0x40 when flag 0x10 is set
inline constexpr uint64_t kZ3SecondVarintThreshold = 0x100000ULL; // 1 MiB
inline constexpr uint32_t kZ3MaxBlockSize = 0x40000U;       // 256 KiB max uncompressed block size (FUN_180276f70)
inline constexpr uint64_t kZ3BitSentinel = 0x8000000000000000ULL; // tier0.dll @ 0x180289f90
inline constexpr std::array<uint32_t, 4> kZ3InitialRepeatOffsets = {1U, 4U, 8U, 16U}; // tier0.dll @ 0x1803f92f0

inline constexpr uint8_t kZ3BlockFlagIsLast = 0x80;
inline constexpr uint8_t kZ3BlockFlagIsCompressed = 0x40;
inline constexpr uint8_t kZ3BlockFlagExtra = 0x20;
inline constexpr uint8_t kZ3BlockConfigShift = 2;
inline constexpr uint8_t kZ3BlockConfigMask = 0x07;
// 8-entry 2-byte config table at tier0.dll @ 0x1803f86e0
inline constexpr std::array<std::array<uint8_t, 2>, 8> kZ3BlockConfigTable = {{
    {0, 0}, {2, 1}, {2, 0}, {3, 0}, {4, 0}, {5, 0}, {3, 1}, {4, 1}
}};

inline constexpr uint32_t kZ3DictMagicZ3D1 = 0x3144335aU;    // "Z3D1" (4-byte header, dict_id == 0)
inline constexpr uint32_t kZ3DictMagicZ3D2 = 0x3244335aU;    // "Z3D2" (8-byte header, dict_id != 0)
inline constexpr size_t kZ3DictTableEntryCount = 0x11;       // 17 entries
inline constexpr size_t kZ3DictTableEntrySize = 0x101;       // 1 enabled byte + 256 data bytes
inline constexpr size_t kZ3DictTableBytes = kZ3DictTableEntryCount * kZ3DictTableEntrySize; // 4369 (0x1111)
inline constexpr size_t kZ3DictBodyHeaderBytes = kZ3DictTableBytes + sizeof(uint32_t);      // 4373 (0x1115)

inline constexpr uint16_t kVcs3HeaderVersion = 0x000c;       // 12 (materialsystem2.dll @ 0x1800b7510)
inline constexpr uint16_t kVcs3HeaderFlagsOrSize = 0x0048;   // 72 (materialsystem2.dll @ 0x1800b7510)
inline constexpr uint32_t kVcs3FourCCData = 0x41544144U;     // "DATA"

namespace detail {

[[nodiscard]] inline uint16_t ReadU16LE(const uint8_t* p) noexcept {
    return static_cast<uint16_t>(p[0]) |
           static_cast<uint16_t>(static_cast<uint16_t>(p[1]) << 8);
}

[[nodiscard]] inline uint32_t ReadU32LE(const uint8_t* p) noexcept {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

[[nodiscard]] inline uint64_t ReadU64LEPartial(const uint8_t* p, size_t available) noexcept {
    uint64_t v = 0;
    const size_t n = available < sizeof(uint64_t) ? available : sizeof(uint64_t);
    if (n > 0) {
        std::memcpy(&v, p, n);
    }
    return v;
}

// Decodes an unsigned LEB128 varint (up to 64 bits).
// Matches tier0.dll @ 0x18022cfb0 / 0x18022ce00 overflow rule:
// rejects if shift > 0x3e (62) and byte > 1.
[[nodiscard]] inline bool ReadULEB128(const uint8_t* data, size_t size,
                                      size_t& offset, uint64_t& value) noexcept {
    uint64_t result = 0;
    unsigned shift = 0;
    while (offset < size) {
        const uint8_t byte = data[offset++];
        if (shift > 62U && byte > 1U) {
            return false;
        }
        result |= static_cast<uint64_t>(byte & 0x7fU) << shift;
        if ((byte & 0x80U) == 0U) {
            value = result;
            return true;
        }
        shift += 7U;
        if (shift >= 64U) {
            return false;
        }
    }
    return false;
}

} // namespace detail

struct Z3FrameHeader {
    uint8_t flags = 0;
    bool has_dict_id = false;
    bool has_checksum = false;
    uint8_t preset_dict_idx = 0;      // valid (0..3) when !has_dict_id
    uint64_t content_size = 0;
    uint64_t extra_window_varint = 0; // present when content_size > 0x100000
    uint32_t dict_id = 0;
    size_t header_size = 0;
};

// Parses a z3 v0.9.0 frame header.
// Provenance: tier0.dll @ 0x18022cfb0 (V_z3_get_frame_content_size)
//             tier0.dll @ 0x18022ce00 (V_z3_get_dict_id_from_frame)
//             tier0.dll @ 0x18027d0d0 (frame parser)
[[nodiscard]] inline bool ParseZ3FrameHeader(const uint8_t* data, size_t size,
                                             Z3FrameHeader& out) noexcept {
    if (data == nullptr || size == 0) {
        return false;
    }

    const uint8_t b0 = data[0];
    if ((b0 & 0x0fU) != kZ3FrameMagicNibble) {
        return false;
    }
    const bool has_dict_id = (b0 & kZ3FrameFlagHasDictId) != 0U;
    const bool has_checksum = (b0 & kZ3FrameFlagHasChecksum) != 0U;
    if (has_dict_id && b0 >= kZ3FrameDictMaxHeaderByte) {
        return false;
    }

    size_t offset = 1;
    uint64_t content_size = 0;
    if (!detail::ReadULEB128(data, size, offset, content_size)) {
        return false;
    }

    uint64_t extra_window_varint = 0;
    uint32_t dict_id = 0;
    if (has_dict_id) {
        if (content_size > kZ3SecondVarintThreshold) {
            if (!detail::ReadULEB128(data, size, offset, extra_window_varint)) {
                return false;
            }
        }
        if (size - offset < sizeof(uint32_t)) {
            return false;
        }
        dict_id = detail::ReadU32LE(data + offset);
        offset += sizeof(uint32_t);
    }

    out.flags = b0;
    out.has_dict_id = has_dict_id;
    out.has_checksum = has_checksum;
    out.preset_dict_idx = has_dict_id ? 0 : static_cast<uint8_t>(b0 >> 6);
    out.content_size = content_size;
    out.extra_window_varint = extra_window_varint;
    out.dict_id = dict_id;
    out.header_size = offset;
    return true;
}

struct Z3BlockHeader {
    bool is_last = false;
    bool is_compressed = false;
    bool extra_flag = false;
    uint8_t config_index = 0;
    uint64_t uncompressed_size = 0;
    uint64_t compressed_size = 0;
    uint64_t num_sequences = 0;
    size_t header_size = 0;
};

// Parses a z3 v0.9.0 block header.
// Provenance: tier0.dll @ 0x180276f70 (baseline block decoder)
[[nodiscard]] inline bool ParseZ3BlockHeader(const uint8_t* data, size_t size,
                                             uint64_t remaining_content_size,
                                             Z3BlockHeader& out) noexcept {
    if (data == nullptr || size == 0) {
        return false;
    }
    const uint8_t b = data[0];
    const bool is_last = (b & kZ3BlockFlagIsLast) != 0U;
    const bool is_compressed = (b & kZ3BlockFlagIsCompressed) != 0U;
    size_t offset = 1;

    uint64_t uncomp_size = remaining_content_size;
    if (!is_last) {
        if (!detail::ReadULEB128(data, size, offset, uncomp_size)) {
            return false;
        }
        if (uncomp_size >= remaining_content_size) {
            return false;
        }
    }
    if (uncomp_size == 0 || uncomp_size > kZ3MaxBlockSize) {
        return false;
    }

    uint64_t comp_size = 0;
    uint64_t num_seqs = 0;
    bool extra_flag = false;
    uint8_t cfg_idx = 0;
    if (!is_compressed) {
        if ((b & 0x3fU) != 0U) {
            return false;
        }
    } else {
        extra_flag = (b & kZ3BlockFlagExtra) != 0U;
        cfg_idx = static_cast<uint8_t>((b >> kZ3BlockConfigShift) & kZ3BlockConfigMask);
        if (!detail::ReadULEB128(data, size, offset, comp_size)) {
            return false;
        }
        if (!detail::ReadULEB128(data, size, offset, num_seqs)) {
            return false;
        }
        if (num_seqs > uncomp_size / 3ULL) {
            return false;
        }
    }

    out.is_last = is_last;
    out.is_compressed = is_compressed;
    out.extra_flag = extra_flag;
    out.config_index = cfg_idx;
    out.uncompressed_size = uncomp_size;
    out.compressed_size = comp_size;
    out.num_sequences = num_seqs;
    out.header_size = offset;
    return true;
}

struct Z3CommandToken {
    uint8_t ll_code = 0;     // 0..2 inline literal length, 3 = pop extra litlen
    uint8_t ml_code = 0;     // 0..10 => match_len = ml_code + 3, 11 = pop extra matchlen
    bool has_extra_ll = false;
    bool has_extra_ml = false;
    uint8_t inline_match_len = 0;
};

// Unpacks a z3 v0.9.0 command byte.
// Provenance: tier0.dll @ 0x18027b410
[[nodiscard]] constexpr Z3CommandToken UnpackZ3Command(uint8_t cmd) noexcept {
    const uint8_t ll = static_cast<uint8_t>((cmd / 12U) & 3U);
    const uint8_t ml = static_cast<uint8_t>(cmd % 12U);
    return Z3CommandToken{
        ll,
        ml,
        ll == 3U,
        ml == 11U,
        ml < 11U ? static_cast<uint8_t>(ml + 3U) : uint8_t{0}
    };
}

// Expands z3 v0.9.0 command bytes into final (literal_len, match_len) arrays in-place,
// matching the backward expansion loop in tier0.dll @ 0x18027b410.
// On entry: lit_lens holds extra literal lengths at [0..extra_ll_count)
//           match_lens holds extra match lengths at [0..extra_ml_count)
// On exit:  lit_lens[0..num_seqs) and match_lens[0..num_seqs) contain expanded lengths.
[[nodiscard]] inline bool ExpandZ3Commands(std::span<const uint8_t> cmds,
                                           std::span<uint32_t> lit_lens,
                                           size_t extra_ll_count,
                                           std::span<uint32_t> match_lens,
                                           size_t extra_ml_count) noexcept {
    const size_t n = cmds.size();
    if (lit_lens.size() < n || match_lens.size() < n) {
        return false;
    }
    if (extra_ll_count > n || extra_ml_count > n) {
        return false;
    }
    size_t ll_idx = extra_ll_count;
    size_t ml_idx = extra_ml_count;
    for (size_t i = n; i > 0; --i) {
        const size_t idx = i - 1;
        const Z3CommandToken tok = UnpackZ3Command(cmds[idx]);
        if (tok.has_extra_ll) {
            if (ll_idx == 0) return false;
            lit_lens[idx] = lit_lens[--ll_idx];
        } else {
            lit_lens[idx] = tok.ll_code;
        }
        if (tok.has_extra_ml) {
            if (ml_idx == 0) return false;
            match_lens[idx] = match_lens[--ml_idx];
        } else {
            match_lens[idx] = tok.inline_match_len;
        }
    }
    return true;
}

struct Z3MultiStreamLayout {
    uint32_t stream_count = 0;
    uint32_t single_stream_bit_offset = 0; // non-zero only when stream_count == 1
    uint32_t total_end_offset = 0;
    std::array<uint32_t, 17> offsets{};    // offsets[0..stream_count] byte boundaries
};

// Parses a z3 v0.9.0 multi-stream split header from a bit cursor.
// Provenance: tier0.dll @ 0x18027cd80 (FUN_18027cd80)
[[nodiscard]] inline bool ParseZ3MultiStreamHeader(const uint8_t* data,
                                                   uint32_t data_size,
                                                   uint64_t& bit_pos,
                                                   uint32_t max_out_streams,
                                                   int32_t min_streams,
                                                   int32_t max_streams,
                                                   bool implicit_total_size,
                                                   Z3MultiStreamLayout& out) noexcept {
    if (data == nullptr || data_size == 0 || max_streams < 1 || max_streams > 16) {
        return false;
    }

    auto read_bits = [&](uint32_t nbits, uint64_t& val) noexcept -> bool {
        if (nbits == 0) {
            val = 0;
            return true;
        }
        if (nbits > 32) return false;
        const uint64_t total_bits = static_cast<uint64_t>(data_size) * 8ULL;
        if (bit_pos > total_bits || nbits > total_bits - bit_pos) {
            return false;
        }
        uint64_t r = 0;
        for (uint32_t b = 0; b < nbits; ++b) {
            const uint64_t p = bit_pos + b;
            const uint8_t byte = data[p >> 3];
            r |= static_cast<uint64_t>((byte >> (p & 7ULL)) & 1U) << b;
        }
        bit_pos += nbits;
        val = r;
        return true;
    };

    const uint32_t count_bits = (max_streams > 8) ? 4U : 3U;
    uint64_t raw_count = 0;
    if (!read_bits(count_bits, raw_count)) return false;
    const uint32_t count = static_cast<uint32_t>(raw_count) + 1U;
    if (static_cast<int32_t>(count) < min_streams ||
        static_cast<int32_t>(count) > max_streams ||
        count > max_out_streams) {
        return false;
    }

    out = Z3MultiStreamLayout{};
    out.stream_count = count;

    if (count == 1) {
        out.offsets[0] = static_cast<uint32_t>(bit_pos >> 3);
        out.single_stream_bit_offset = static_cast<uint32_t>(bit_pos & 7ULL);
        out.offsets[1] = data_size;
        out.total_end_offset = implicit_total_size ? data_size : 0U;
        return true;
    }

    uint64_t raw_db = 0;
    if (!read_bits(4, raw_db)) return false;
    const uint32_t delta_bits = (raw_db < 0x0fULL) ? static_cast<uint32_t>(raw_db) : 0x18U;

    uint64_t explicit_payload = 0;
    if (!implicit_total_size) {
        uint64_t v = 0;
        if (!read_bits(8, v)) return false;
        explicit_payload = v & 0x7fULL;
        uint32_t shift = 0;
        while ((v & 0x80ULL) != 0ULL) {
            if (shift == 21U) return false;
            shift += 7U;
            if (!read_bits(8, v)) return false;
            explicit_payload |= (v & 0x7fULL) << shift;
        }
    }

    std::array<uint32_t, 16> raw_deltas{};
    for (uint32_t i = 1; i < count; ++i) {
        uint64_t dv = 0;
        if (!read_bits(delta_bits, dv)) return false;
        raw_deltas[i - 1] = static_cast<uint32_t>(dv);
    }

    const uint64_t total_bits = static_cast<uint64_t>(data_size) * 8ULL;
    if (bit_pos > total_bits) return false;

    const uint64_t byte_aligned = (bit_pos + 7ULL) >> 3;
    const uint64_t end_off = implicit_total_size ? static_cast<uint64_t>(data_size)
                                                 : (byte_aligned + explicit_payload);
    if (end_off > static_cast<uint64_t>(data_size)) return false;

    if ((bit_pos & 7ULL) != 0ULL) {
        const uint8_t rem = static_cast<uint8_t>(data[bit_pos >> 3] >> (bit_pos & 7ULL));
        if (rem != 0U) return false;
    }

    out.offsets[0] = static_cast<uint32_t>(byte_aligned);
    out.total_end_offset = static_cast<uint32_t>(end_off);
    const int64_t avg = static_cast<int64_t>((end_off - byte_aligned) / count);
    int64_t cur = static_cast<int64_t>(byte_aligned);
    for (uint32_t i = 1; i < count; ++i) {
        const uint32_t zz = raw_deltas[i - 1];
        const int64_t signed_delta = (zz & 1U) ? (-static_cast<int64_t>(zz >> 1) - 1)
                                               : static_cast<int64_t>(zz >> 1);
        cur += avg + signed_delta;
        if (cur < static_cast<int64_t>(out.offsets[i - 1]) || cur > static_cast<int64_t>(end_off)) {
            return false;
        }
        out.offsets[i] = static_cast<uint32_t>(cur);
    }
    out.offsets[count] = static_cast<uint32_t>(end_off);
    return true;
}

enum class Z3DecodeStatus : int32_t {
    Ok = 0,
    InvalidHeader = -1,
    BufferTooSmall = -2,
    TruncatedInput = -3,
    UnsupportedCompressedBlock = -4,
    ChecksumMismatch = -5 // tier0.dll @ 0x180276f30 returns 5 on mismatch
};

// LSB-first bitstream cursor matching tier0.dll @ 0x180289f90:
//   byte_ptr = pos >> 3
//   bit_off  = pos & 7
//   bit_buf  = (load_u64_le(byte_ptr) | 0x8000000000000000ULL) >> bit_off
//   empty    = 0x8000000000000000ULL >> bit_off
// Invariant while active: bit_pos == (byte_ptr - base) * 8 + std::countl_zero(bit_buf).
struct Z3BitStreamState {
    const uint8_t* base = nullptr;
    const uint8_t* end = nullptr;
    const uint8_t* byte_ptr = nullptr;
    uint64_t bit_buf = 0;
    uint32_t bit_off = 0;
    uint64_t bit_pos = 0;
};

// Initializes a Z3BitStreamState at bit offset `bit_pos` from `base`.
// Provenance: tier0.dll @ 0x180289f90 (FUN_180289f90)
[[nodiscard]] inline bool InitZ3BitStream(const uint8_t* base, size_t size,
                                          uint64_t bit_pos,
                                          Z3BitStreamState& out) noexcept {
    if (base == nullptr && size != 0) {
        return false;
    }
    const uint64_t total_bits = static_cast<uint64_t>(size) * 8ULL;
    if (bit_pos > total_bits) {
        return false;
    }
    out.base = base;
    out.end = (base != nullptr) ? (base + size) : nullptr;
    out.byte_ptr = (base != nullptr) ? (base + (bit_pos >> 3)) : nullptr;
    out.bit_off = static_cast<uint32_t>(bit_pos & 7ULL);
    out.bit_pos = bit_pos;
    if (out.byte_ptr != nullptr && out.byte_ptr < out.end) {
        const uint64_t raw = detail::ReadU64LEPartial(
            out.byte_ptr, static_cast<size_t>(out.end - out.byte_ptr));
        out.bit_buf = (raw | kZ3BitSentinel) >> out.bit_off;
    } else {
        out.bit_buf = kZ3BitSentinel >> out.bit_off;
    }
    return true;
}

// Reads `nbits` (0..56) LSB-first from `state`, refilling using LZCOUNT sentinel semantics.
// Provenance: tier0.dll @ 0x180289f90 (FUN_180289f90)
[[nodiscard]] inline bool ReadZ3Bits(Z3BitStreamState& state, uint32_t nbits,
                                     uint64_t& out) noexcept {
    if (nbits == 0) {
        out = 0;
        return true;
    }
    if (nbits > 56U || state.base == nullptr || state.end < state.base) {
        return false;
    }
    const uint64_t total_bits = static_cast<uint64_t>(state.end - state.base) * 8ULL;
    if (state.bit_pos > total_bits || nbits > total_bits - state.bit_pos) {
        return false;
    }
    unsigned lz = static_cast<unsigned>(std::countl_zero(state.bit_buf));
    if (lz >= 64U) {
        return false;
    }
    unsigned avail = 63U - lz;
    if (nbits > avail) {
        state.byte_ptr += (lz >> 3);
        state.bit_off = lz & 7U;
        if (state.byte_ptr >= state.end) {
            return false;
        }
        const uint64_t raw = detail::ReadU64LEPartial(
            state.byte_ptr, static_cast<size_t>(state.end - state.byte_ptr));
        state.bit_buf = (raw | kZ3BitSentinel) >> state.bit_off;
        lz = static_cast<unsigned>(std::countl_zero(state.bit_buf));
        if (lz >= 64U) {
            return false;
        }
        avail = 63U - lz;
        if (nbits > avail) {
            return false;
        }
    }
    const uint64_t mask = (uint64_t{1} << nbits) - 1ULL;
    out = state.bit_buf & mask;
    state.bit_buf >>= nbits;
    state.bit_pos += nbits;
    return true;
}

// 4-entry LRU repeat offset cache initialized to {1, 4, 8, 16}.
// Provenance: tier0.dll @ 0x1803f92f0 (kZ3InitialRepeatOffsets)
struct Z3RepeatOffsetCache {
    std::array<uint32_t, 4> offsets = kZ3InitialRepeatOffsets;

    constexpr void Reset() noexcept {
        offsets = kZ3InitialRepeatOffsets;
    }

    constexpr void Update(uint32_t offset) noexcept {
        if (offset == 0) {
            return;
        }
        offsets[3] = offsets[2];
        offsets[2] = offsets[1];
        offsets[1] = offsets[0];
        offsets[0] = offset;
    }

    [[nodiscard]] constexpr uint32_t UseRepeat(size_t idx) noexcept {
        if (idx >= offsets.size()) {
            return 0;
        }
        const uint32_t chosen = offsets[idx];
        for (size_t i = idx; i > 0; --i) {
            offsets[i] = offsets[i - 1];
        }
        offsets[0] = chosen;
        return chosen;
    }
};

// Safely executes one z3 sequence: copies `lit_len` literals, then copies
// `match_len` bytes from `dst_pos - match_offset` with overlapping RLE semantics.
[[nodiscard]] inline bool ExecuteZ3Sequence(std::span<const uint8_t> literals,
                                            size_t& lit_pos,
                                            std::span<uint8_t> dst,
                                            size_t& dst_pos,
                                            uint32_t lit_len,
                                            uint32_t match_len,
                                            uint32_t match_offset) noexcept {
    if (lit_pos > literals.size() || lit_len > literals.size() - lit_pos) {
        return false;
    }
    if (dst_pos > dst.size() || lit_len > dst.size() - dst_pos) {
        return false;
    }
    if (lit_len > 0) {
        std::memcpy(dst.data() + dst_pos, literals.data() + lit_pos, lit_len);
        lit_pos += lit_len;
        dst_pos += lit_len;
    }
    if (match_len > 0) {
        if (match_offset == 0 || match_offset > dst_pos) {
            return false;
        }
        if (match_len > dst.size() - dst_pos) {
            return false;
        }
        const size_t match_start = dst_pos - match_offset;
        if (match_offset >= match_len) {
            std::memcpy(dst.data() + dst_pos, dst.data() + match_start, match_len);
        } else {
            for (uint32_t i = 0; i < match_len; ++i) {
                dst[dst_pos + i] = dst[match_start + i];
            }
        }
        dst_pos += match_len;
    }
    return true;
}

// Verifies the trailing 4-byte LE low 32-bit digest against the computed checksum.
// Provenance: tier0.dll @ 0x180276f30 (FUN_180276f30) returns 5 on mismatch, 0 on match.
[[nodiscard]] inline Z3DecodeStatus VerifyZ3TrailerChecksum(uint32_t computed_low32,
                                                            const uint8_t* trailer4) noexcept {
    if (trailer4 == nullptr) {
        return Z3DecodeStatus::ChecksumMismatch;
    }
    const uint32_t expected = detail::ReadU32LE(trailer4);
    return (expected == computed_low32) ? Z3DecodeStatus::Ok : Z3DecodeStatus::ChecksumMismatch;
}

// Decodes a z3 v0.9.0 frame consisting of raw/uncompressed blocks (b & 0x40 == 0).
// Provenance: tier0.dll @ 0x18027b0b0 (frame decoder), 0x180276f70 (block decoder).
// Note: Compressed entropy blocks (b & 0x40 != 0) return UnsupportedCompressedBlock
//       until the 8-way interleaved SIMD bitstream kernels are ported.
[[nodiscard]] inline Z3DecodeStatus DecompressZ3RawFrame(std::span<const uint8_t> src,
                                                         std::span<uint8_t> dst,
                                                         size_t& out_written) noexcept {
    out_written = 0;
    Z3FrameHeader hdr{};
    if (!ParseZ3FrameHeader(src.data(), src.size(), hdr)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    if (hdr.content_size > dst.size()) {
        return Z3DecodeStatus::BufferTooSmall;
    }
    const size_t trailer_bytes = hdr.has_checksum ? sizeof(uint32_t) : 0;
    if (src.size() < hdr.header_size + trailer_bytes) {
        return Z3DecodeStatus::TruncatedInput;
    }
    const size_t data_end = src.size() - trailer_bytes;
    size_t sp = hdr.header_size;
    size_t dp = 0;
    uint64_t remaining = hdr.content_size;

    while (remaining > 0) {
        if (sp >= data_end) return Z3DecodeStatus::TruncatedInput;
        Z3BlockHeader bh{};
        if (!ParseZ3BlockHeader(src.data() + sp, data_end - sp, remaining, bh)) {
            return Z3DecodeStatus::InvalidHeader;
        }
        if (bh.is_compressed) {
            return Z3DecodeStatus::UnsupportedCompressedBlock;
        }
        sp += bh.header_size;
        const size_t copy_len = static_cast<size_t>(bh.uncompressed_size);
        if (copy_len > data_end - sp || copy_len > dst.size() - dp) {
            return Z3DecodeStatus::TruncatedInput;
        }
        std::memcpy(dst.data() + dp, src.data() + sp, copy_len);
        sp += copy_len;
        dp += copy_len;
        remaining -= bh.uncompressed_size;
    }

    if (sp != data_end) {
        return Z3DecodeStatus::InvalidHeader;
    }
    out_written = dp;
    return Z3DecodeStatus::Ok;
}

struct Z3DictionaryView {
    uint32_t magic = 0;
    uint32_t dict_id = 0;
    size_t header_size = 0;
    std::span<const uint8_t> table{};
    std::span<const uint8_t> content{};
};

// Zero-copy parser for Z3D1 / Z3D2 dictionary containers.
// Provenance: tier0.dll @ 0x18022b980 (FUN_18022b980), 0x1802dc140 (FUN_1802dc140)
[[nodiscard]] inline bool ParseZ3Dictionary(const uint8_t* data, size_t size,
                                            Z3DictionaryView& out) noexcept {
    if (data == nullptr || size < sizeof(uint32_t)) {
        return false;
    }

    const uint32_t magic = detail::ReadU32LE(data);
    size_t header_size = 0;
    uint32_t dict_id = 0;

    if (magic == kZ3DictMagicZ3D1) {
        header_size = 4;
        dict_id = 0;
    } else if (magic == kZ3DictMagicZ3D2) {
        if (size < 8) {
            return false;
        }
        header_size = 8;
        dict_id = detail::ReadU32LE(data + 4);
        if (dict_id == 0) {
            return false;
        }
    } else {
        return false;
    }

    if (size < header_size + kZ3DictBodyHeaderBytes) {
        return false;
    }

    const uint8_t* table_ptr = data + header_size;
    for (size_t i = 0; i < kZ3DictTableEntryCount; ++i) {
        if (table_ptr[i * kZ3DictTableEntrySize] > 1U) {
            return false;
        }
    }

    const uint32_t content_len = detail::ReadU32LE(table_ptr + kZ3DictTableBytes);
    if ((content_len & 3U) != 0U) {
        return false;
    }

    const size_t remaining = (size - header_size) - kZ3DictBodyHeaderBytes;
    if (remaining != static_cast<size_t>(content_len)) {
        return false;
    }

    out.magic = magic;
    out.dict_id = dict_id;
    out.header_size = header_size;
    out.table = std::span<const uint8_t>(table_ptr, kZ3DictTableBytes);
    out.content = std::span<const uint8_t>(table_ptr + kZ3DictBodyHeaderBytes, content_len);
    return true;
}

// Validates the VCS3 container header and locates the FourCC "DATA" block.
// Provenance: materialsystem2.dll @ 0x1800b7510 (FUN_1800b7510)
//   - *(int16_t*)(hdr + 4) == 0x0c (12)
//   - *(uint16_t*)(hdr + 6) == 0x48 (72)
//   - locates FourCC 0x41544144 ("DATA") via FUN_180084fe0
[[nodiscard]] inline bool FindVcs3DataBlock(const uint8_t* data, size_t size,
                                            std::span<const uint8_t>& out) noexcept {
    if (data == nullptr || size < 16) {
        return false;
    }

    const uint16_t hdr_ver = detail::ReadU16LE(data + 4);
    const uint16_t hdr_size_or_flags = detail::ReadU16LE(data + 6);
    if (hdr_ver != kVcs3HeaderVersion || hdr_size_or_flags != kVcs3HeaderFlagsOrSize) {
        return false;
    }

    // Standard Source 2 resource block directory following offset 8:
    //   uint32_t block_offset (relative to offset 8)
    //   uint32_t block_count
    // Each entry (12 bytes):
    //   uint32_t fourcc
    //   uint32_t rel_offset (relative to the rel_offset field itself)
    //   uint32_t block_size
    const uint32_t block_offset = detail::ReadU32LE(data + 8);
    const uint32_t block_count = detail::ReadU32LE(data + 12);
    if (static_cast<size_t>(block_offset) > size - 8) {
        return false;
    }

    const size_t dir_pos = 8 + static_cast<size_t>(block_offset);
    constexpr size_t kEntrySize = 12;
    if (block_count > (size - dir_pos) / kEntrySize) {
        return false;
    }

    for (uint32_t i = 0; i < block_count; ++i) {
        const size_t entry_pos = dir_pos + static_cast<size_t>(i) * kEntrySize;
        const uint32_t fourcc = detail::ReadU32LE(data + entry_pos);
        if (fourcc != kVcs3FourCCData) {
            continue;
        }
        const uint32_t rel_offset = detail::ReadU32LE(data + entry_pos + 4);
        const uint32_t block_size = detail::ReadU32LE(data + entry_pos + 8);
        const size_t rel_field_pos = entry_pos + 4;
        if (static_cast<size_t>(rel_offset) > size - rel_field_pos) {
            return false;
        }
        const size_t block_start = rel_field_pos + static_cast<size_t>(rel_offset);
        if (static_cast<size_t>(block_size) > size - block_start) {
            return false;
        }
        out = std::span<const uint8_t>(data + block_start, block_size);
        return true;
    }

    return false;
}

} // namespace cs2::tier0::z3
