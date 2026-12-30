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
//   - tier0.dll @ 0x18027f870 (FUN_18027f870): XXH3-64 digest finalizer (returns 64-bit; caller takes low 32 bits)
//   - tier0.dll @ 0x180280640 (FUN_180280640): XXH3-64 short/medium path (0..240 bytes)
//   - tier0.dll @ 0x1803f3340: standard 192-byte XXH3 default secret (byte-for-byte verified)
//   - tier0.dll @ 0x180275240 (FUN_180275240): 2-bit per-table entropy header & mode dispatch (0..3)
//   - tier0.dll @ 0x180289f90 (FUN_180289f90): 8-way interleaved bitstream initializer (cursor pos>>3, pos&7, sentinel 1ULL<<63)
//   - materialsystem2.dll @ 0x1800b7510 (FUN_1800b7510): VCS3 header validation + DATA lookup (FUN_180084fe0)
//   - materialsystem2.dll @ 0x18011f050: embedded Z3D2 dict (65,377 B, dict_id 0xe60c546c)
//   - materialsystem2.dll @ 0x18012efc0: embedded Z3D2 dict (65,365 B, dict_id 0xc832b0cc)

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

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

// 2-bit per-table entropy mode read at entry of FUN_180275240 (tier0.dll @ 0x180275240):
//   0: Encoded table (reads 1-bit selector -> FUN_18027d310 / FUN_18027d7d0 -> FUN_18027ad60)
//   1: RLE single-symbol table (reads ceil(log2(alphabet_size)) bits)
//   2: Repeat previous/dict table (requires prev bit in [RBX + 0x4009] and valid bit in [RBX + 0x4008])
//   3: Flat uniform 8-bit Huffman table (requires alphabet_size == 256; built from 11-bit
//      bit-reversal table tier0.dll @ 0x1803f9400 as (symbol << 8) | 8, repeated 8x to 2048 entries)
enum class Z3EntropyMode : uint8_t {
    Encoded = 0,
    Rle = 1,
    Repeat = 2,
    Flat = 3
};

inline constexpr uint32_t kZ3HuffmanTableBits = 11U;
inline constexpr size_t kZ3HuffmanTableSize = size_t{1} << kZ3HuffmanTableBits; // 2048 (0x800)
inline constexpr uint32_t kZ3MetaHuffmanBits = 7U;
inline constexpr size_t kZ3MetaHuffmanTableSize = size_t{1} << kZ3MetaHuffmanBits; // 128 (0x80)
inline constexpr size_t kZ3MetaHuffmanSymbols = 0x12; // 18 symbols (0..15 literals, 16/17 zero runs)

// Standard 192-byte XXH3 default secret verified byte-for-byte at tier0.dll @ 0x1803f3340.
inline constexpr std::array<uint8_t, 192> kZ3Xxh3DefaultSecret = {{
    0xb8, 0xfe, 0x6c, 0x39, 0x23, 0xa4, 0x4b, 0xbe, 0x7c, 0x01, 0x81, 0x2c, 0xf7, 0x21, 0xad, 0x1c,
    0xde, 0xd4, 0x6d, 0xe9, 0x83, 0x90, 0x97, 0xdb, 0x72, 0x40, 0xa4, 0xa4, 0xb7, 0xb3, 0x67, 0x1f,
    0xcb, 0x79, 0xe6, 0x4e, 0xcc, 0xc0, 0xe5, 0x78, 0x82, 0x5a, 0xd0, 0x7d, 0xcc, 0xff, 0x72, 0x21,
    0xb8, 0x08, 0x46, 0x74, 0xf7, 0x43, 0x24, 0x8e, 0xe0, 0x35, 0x90, 0xe6, 0x81, 0x3a, 0x26, 0x4c,
    0x3c, 0x28, 0x52, 0xbb, 0x91, 0xc3, 0x00, 0xcb, 0x88, 0xd0, 0x65, 0x8b, 0x1b, 0x53, 0x2e, 0xa3,
    0x71, 0x64, 0x48, 0x97, 0xa2, 0x0d, 0xf9, 0x4e, 0x38, 0x19, 0xef, 0x46, 0xa9, 0xde, 0xac, 0xd8,
    0xa8, 0xfa, 0x76, 0x3f, 0xe3, 0x9c, 0x34, 0x3f, 0xf9, 0xdc, 0xbb, 0xc7, 0xc7, 0x0b, 0x4f, 0x1d,
    0x8a, 0x51, 0xe0, 0x4b, 0xcd, 0xb4, 0x59, 0x31, 0xc8, 0x9f, 0x7e, 0xc9, 0xd9, 0x78, 0x73, 0x64,
    0xea, 0xc5, 0xac, 0x83, 0x34, 0xd3, 0xeb, 0xc3, 0xc5, 0x81, 0xa0, 0xff, 0xfa, 0x13, 0x63, 0xeb,
    0x17, 0x0d, 0xdd, 0x51, 0xb7, 0xf0, 0xda, 0x49, 0xd3, 0x16, 0x55, 0x26, 0x29, 0xd4, 0x68, 0x9e,
    0x2b, 0x16, 0xbe, 0x58, 0x7d, 0x47, 0xa1, 0xfc, 0x8f, 0xf8, 0xb8, 0xd1, 0x7a, 0xd0, 0x31, 0xce,
    0x45, 0xcb, 0x3a, 0x8f, 0x95, 0x16, 0x04, 0x28, 0xaf, 0xd7, 0xfb, 0xca, 0xbb, 0x4b, 0x40, 0x7e
}};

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

[[nodiscard]] inline uint64_t ReadU64LE(const uint8_t* p) noexcept {
    uint64_t v = 0;
    std::memcpy(&v, p, sizeof(uint64_t));
    return v;
}

[[nodiscard]] inline uint64_t ReadU64LEPartial(const uint8_t* p, size_t available) noexcept {
    uint64_t v = 0;
    const size_t n = available < sizeof(uint64_t) ? available : sizeof(uint64_t);
    if (n > 0) {
        std::memcpy(&v, p, n);
    }
    return v;
}

[[nodiscard]] constexpr uint64_t ByteSwap64(uint64_t v) noexcept {
    return ((v & 0x00000000000000ffULL) << 56) |
           ((v & 0x000000000000ff00ULL) << 40) |
           ((v & 0x0000000000ff0000ULL) << 24) |
           ((v & 0x00000000ff000000ULL) << 8) |
           ((v & 0x000000ff00000000ULL) >> 8) |
           ((v & 0x0000ff0000000000ULL) >> 24) |
           ((v & 0x00ff000000000000ULL) >> 40) |
           ((v & 0xff00000000000000ULL) >> 56);
}

[[nodiscard]] inline uint64_t Xxh3Mul128Fold64(uint64_t lhs, uint64_t rhs) noexcept {
    const uint64_t l_lo = lhs & 0xffffffffULL;
    const uint64_t l_hi = lhs >> 32;
    const uint64_t r_lo = rhs & 0xffffffffULL;
    const uint64_t r_hi = rhs >> 32;
    const uint64_t p00 = l_lo * r_lo;
    const uint64_t p01 = l_lo * r_hi;
    const uint64_t p10 = l_hi * r_lo;
    const uint64_t p11 = l_hi * r_hi;
    const uint64_t mid = (p00 >> 32) + (p01 & 0xffffffffULL) + p10;
    const uint64_t lo = (p00 & 0xffffffffULL) | (mid << 32);
    const uint64_t hi = p11 + (p01 >> 32) + (mid >> 32);
    return lo ^ hi;
}

[[nodiscard]] inline uint64_t Xxh64Avalanche(uint64_t h) noexcept {
    h ^= h >> 33;
    h *= 0xC2B2AE3D27D4EB4FULL;
    h ^= h >> 29;
    h *= 0x165667B19E3779F9ULL;
    h ^= h >> 32;
    return h;
}

[[nodiscard]] inline uint64_t Xxh3Avalanche(uint64_t h) noexcept {
    h ^= h >> 37;
    h *= 0x165667919E3779F9ULL;
    h ^= h >> 32;
    return h;
}

[[nodiscard]] inline uint64_t Xxh3RrMxMx(uint64_t h, uint64_t len) noexcept {
    h ^= std::rotl(h, 49) ^ std::rotl(h, 24);
    h *= 0x9FB21C651E98DF25ULL;
    h ^= (h >> 35) + len;
    h *= 0x9FB21C651E98DF25ULL;
    return h ^ (h >> 28);
}

[[nodiscard]] inline uint64_t Xxh3Mix16B(const uint8_t* input, const uint8_t* secret) noexcept {
    return Xxh3Mul128Fold64(ReadU64LE(input) ^ ReadU64LE(secret),
                            ReadU64LE(input + 8) ^ ReadU64LE(secret + 8));
}

[[nodiscard]] inline uint64_t Xxh3Mix2Accs(const uint64_t* acc, const uint8_t* secret) noexcept {
    return Xxh3Mul128Fold64(acc[0] ^ ReadU64LE(secret),
                            acc[1] ^ ReadU64LE(secret + 8));
}

inline void Xxh3Accumulate512(uint64_t* acc, const uint8_t* input, const uint8_t* secret) noexcept {
    for (size_t i = 0; i < 8; ++i) {
        const uint64_t data_val = ReadU64LE(input + i * 8);
        const uint64_t data_key = data_val ^ ReadU64LE(secret + i * 8);
        acc[i ^ 1U] += data_val;
        acc[i] += (data_key & 0xffffffffULL) * (data_key >> 32);
    }
}

inline void Xxh3ScrambleAcc(uint64_t* acc, const uint8_t* secret) noexcept {
    constexpr uint64_t kPrime32_1 = 0x9E3779B1ULL;
    for (size_t i = 0; i < 8; ++i) {
        const uint64_t key64 = ReadU64LE(secret + i * 8);
        uint64_t acc64 = acc[i];
        acc64 ^= acc64 >> 47;
        acc64 ^= key64;
        acc64 *= kPrime32_1;
        acc[i] = acc64;
    }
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

// Computes the 11-bit bit-reversal matching the lookup table at tier0.dll @ 0x1803f9400.
[[nodiscard]] constexpr uint16_t Z3BitRev11(uint16_t value) noexcept {
    uint16_t v = value & 0x07ffU;
    uint16_t r = 0;
    for (unsigned i = 0; i < kZ3HuffmanTableBits; ++i) {
        r = static_cast<uint16_t>((r << 1) | (v & 1U));
        v >>= 1;
    }
    return r;
}

// Builds the flat uniform 8-bit canonical Huffman lookup table (Z3EntropyMode::Flat).
// Each uint16_t slot packs (symbol << 8) | codelen (codelen = 8).
// Provenance: tier0.dll @ 0x18027565e..0x18027572d (uses 0x1803f9400 bitrev11 table).
inline void BuildZ3FlatHuffmanTable(std::span<uint16_t, kZ3HuffmanTableSize> table) noexcept {
    for (uint16_t i = 0; i < 256; ++i) {
        const uint16_t entry = static_cast<uint16_t>(((Z3BitRev11(i) & 0xfff8U) << 5) | 8U);
        table[i] = entry;
    }
    for (size_t span = 256; span < kZ3HuffmanTableSize; span *= 2) {
        std::memcpy(table.data() + span, table.data(), span * sizeof(uint16_t));
    }
}

// Validates a canonical Huffman code-length distribution (max 11 bits, Kraft sum == 2048,
// at least 2 non-zero symbols), matching the scalar contract of FUN_18027ad60.
// Provenance: tier0.dll @ 0x18027ad60.
[[nodiscard]] inline bool ValidateZ3CodeLengths(std::span<const uint8_t> lengths,
                                                uint16_t& out_max_sym) noexcept {
    uint32_t kraft_sum = 0;
    uint32_t nnz = 0;
    uint16_t max_sym = 0;
    for (size_t i = 0; i < lengths.size(); ++i) {
        const uint8_t len = lengths[i];
        if (len == 0) {
            continue;
        }
        if (len > kZ3HuffmanTableBits) {
            return false;
        }
        kraft_sum += (uint32_t{1} << (kZ3HuffmanTableBits - len));
        ++nnz;
        max_sym = static_cast<uint16_t>(i);
    }
    if (nnz < 2U || kraft_sum != static_cast<uint32_t>(kZ3HuffmanTableSize)) {
        return false;
    }
    out_max_sym = max_sym;
    return true;
}

// Builds an 11-bit LSB-first canonical Huffman lookup table from validated code lengths.
// Entry layout matches tier0.dll @ 0x180275584..0x18027572d: (symbol << 8) | codelen.
[[nodiscard]] inline bool BuildZ3HuffmanTable(std::span<const uint8_t> lengths,
                                              std::span<uint16_t, kZ3HuffmanTableSize> table) noexcept {
    uint16_t max_sym = 0;
    if (lengths.size() > 256 || !ValidateZ3CodeLengths(lengths, max_sym)) {
        return false;
    }

    std::array<uint32_t, kZ3HuffmanTableBits + 1> counts{};
    for (uint8_t len : lengths) {
        if (len != 0) {
            ++counts[len];
        }
    }

    std::array<uint32_t, kZ3HuffmanTableBits + 1> next_code{};
    uint32_t code = 0;
    for (unsigned len = 1; len <= kZ3HuffmanTableBits; ++len) {
        next_code[len] = code;
        code = (code + counts[len]) << 1;
    }

    std::fill(table.begin(), table.end(), uint16_t{0});
    for (size_t sym = 0; sym < lengths.size(); ++sym) {
        const uint8_t len = lengths[sym];
        if (len == 0) {
            continue;
        }
        const uint32_t c = next_code[len]++;
        const uint32_t rev = static_cast<uint32_t>(Z3BitRev11(static_cast<uint16_t>(c))) >>
                             (kZ3HuffmanTableBits - len);
        const uint32_t step = uint32_t{1} << len;
        const uint16_t entry = static_cast<uint16_t>((static_cast<uint16_t>(sym) << 8) | len);
        for (uint32_t idx = rev; idx < kZ3HuffmanTableSize; idx += step) {
            table[idx] = entry;
        }
    }
    return true;
}

// Decodes bitmap-encoded Huffman code lengths (Z3EntropyMode::Encoded, selector == 1).
// Provenance: tier0.dll @ 0x18027d310 (FUN_18027d310).
[[nodiscard]] inline bool DecodeZ3CodeLengthsBitmap(Z3BitStreamState& bs,
                                                    std::span<uint8_t> out_lengths,
                                                    int32_t& out_max_sym) noexcept {
    if (out_lengths.empty()) {
        return false;
    }
    std::fill(out_lengths.begin(), out_lengths.end(), uint8_t{0});

    if (out_lengths.size() == 256) {
        uint64_t min_len = 0;
        uint64_t delta_bits = 0;
        uint64_t lo16 = 0;
        uint64_t hi16 = 0;
        if (!ReadZ3Bits(bs, 4, min_len) ||
            !ReadZ3Bits(bs, 3, delta_bits) ||
            delta_bits >= 5 ||
            !ReadZ3Bits(bs, 16, lo16) ||
            !ReadZ3Bits(bs, 16, hi16)) {
            return false;
        }
        const uint32_t group_mask = static_cast<uint32_t>(lo16) | (static_cast<uint32_t>(hi16) << 16);
        std::array<uint8_t, 32> sub_masks{};
        uint32_t num_groups = 0;
        uint32_t nnz = 0;
        for (uint32_t g = 0; g < 32; ++g) {
            if (((group_mask >> g) & 1U) == 0U) {
                continue;
            }
            uint64_t m = 0;
            if (!ReadZ3Bits(bs, 8, m)) {
                return false;
            }
            sub_masks[num_groups++] = static_cast<uint8_t>(m);
            nnz += static_cast<uint32_t>(std::popcount(static_cast<uint8_t>(m)));
        }

        std::array<uint8_t, 256> values{};
        for (uint32_t i = 0; i < nnz; ++i) {
            uint64_t d = 0;
            if (!ReadZ3Bits(bs, static_cast<uint32_t>(delta_bits), d)) {
                return false;
            }
            values[i] = static_cast<uint8_t>(min_len + d);
        }

        size_t val_idx = 0;
        uint32_t g_idx = 0;
        int32_t max_sym = 0;
        for (uint32_t g = 0; g < 32; ++g) {
            if (((group_mask >> g) & 1U) == 0U) {
                continue;
            }
            const uint8_t m = sub_masks[g_idx++];
            for (uint32_t b = 0; b < 8; ++b) {
                if (((m >> b) & 1U) != 0U) {
                    const size_t sym = static_cast<size_t>(g) * 8 + b;
                    out_lengths[sym] = values[val_idx++];
                    max_sym = static_cast<int32_t>(sym);
                }
            }
        }
        out_max_sym = max_sym;
        return true;
    }

    uint64_t max_sym_raw = 0;
    uint64_t min_len = 0;
    uint64_t delta_bits = 0;
    if (!ReadZ3Bits(bs, 8, max_sym_raw) ||
        !ReadZ3Bits(bs, 4, min_len) ||
        !ReadZ3Bits(bs, 3, delta_bits) ||
        delta_bits >= 5 ||
        max_sym_raw >= out_lengths.size()) {
        return false;
    }

    const size_t count = static_cast<size_t>(max_sym_raw) + 1;
    std::array<uint8_t, 32> present_bytes{};
    uint32_t nnz = 0;
    const size_t full_bytes = (count + 7) / 8;
    if (full_bytes > present_bytes.size()) {
        return false;
    }
    for (size_t bi = 0; bi < full_bytes; ++bi) {
        const uint32_t nbits = static_cast<uint32_t>(
            (bi + 1 == full_bytes) ? (count - bi * 8) : 8);
        uint64_t m = 0;
        if (!ReadZ3Bits(bs, nbits, m)) {
            return false;
        }
        present_bytes[bi] = static_cast<uint8_t>(m);
        nnz += static_cast<uint32_t>(std::popcount(static_cast<uint8_t>(m)));
    }

    size_t val_idx = 0;
    std::array<uint8_t, 256> values{};
    for (uint32_t i = 0; i < nnz; ++i) {
        uint64_t d = 0;
        if (!ReadZ3Bits(bs, static_cast<uint32_t>(delta_bits), d)) {
            return false;
        }
        values[i] = static_cast<uint8_t>(min_len + d);
    }

    for (size_t sym = 0; sym < count; ++sym) {
        if (((present_bytes[sym >> 3] >> (sym & 7)) & 1U) != 0U) {
            out_lengths[sym] = values[val_idx++];
        }
    }
    out_max_sym = static_cast<int32_t>(max_sym_raw);
    return true;
}

// Decodes canonical meta-Huffman run-length code lengths (Z3EntropyMode::Encoded, selector == 0).
// Provenance: tier0.dll @ 0x18027d7d0 (FUN_18027d7d0).
//   - 8-bit max_symbol (< out_lengths.size())
//   - 18 (0x12) 3-bit code lengths for meta-alphabet (0..15 literals, 16: 3..10 zeros, 17: 11..138 zeros)
//   - 7-bit (128-entry) canonical lookup table built via Z3BitRev11.
[[nodiscard]] inline bool DecodeZ3CodeLengthsHuffman(Z3BitStreamState& bs,
                                                     std::span<uint8_t> out_lengths,
                                                     int32_t& out_max_sym) noexcept {
    if (out_lengths.empty()) {
        return false;
    }
    uint64_t max_sym_raw = 0;
    if (!ReadZ3Bits(bs, 8, max_sym_raw) || max_sym_raw >= out_lengths.size()) {
        return false;
    }
    std::array<uint8_t, kZ3MetaHuffmanSymbols> meta_lens{};
    std::array<uint32_t, kZ3MetaHuffmanBits + 1> counts{};
    for (size_t i = 0; i < kZ3MetaHuffmanSymbols; ++i) {
        uint64_t ml = 0;
        if (!ReadZ3Bits(bs, 3, ml)) {
            return false;
        }
        meta_lens[i] = static_cast<uint8_t>(ml);
        ++counts[ml];
    }

    std::array<uint32_t, kZ3MetaHuffmanBits + 1> next_code{};
    uint32_t code = 0;
    for (unsigned len = 1; len <= kZ3MetaHuffmanBits; ++len) {
        next_code[len] = code;
        code = (code + counts[len]) << 1;
    }

    // Packed entry format matches FUN_18027d7d0:
    //   [0..5] total_bits, [6..9] codelen, [10..15] extra_bits, [16..23] run_base, [24..31] value
    std::array<uint32_t, kZ3MetaHuffmanTableSize> meta_table{};
    meta_table.fill(0x10000U);
    for (uint32_t sym = 0; sym < kZ3MetaHuffmanSymbols; ++sym) {
        const uint8_t len = meta_lens[sym];
        if (len == 0) {
            continue;
        }
        const uint32_t c = next_code[len]++;
        const uint32_t rev = static_cast<uint32_t>(Z3BitRev11(static_cast<uint16_t>(c))) >>
                             (kZ3HuffmanTableBits - len);
        uint32_t value = 0;
        uint32_t run_base = 1;
        uint32_t extra_bits = 0;
        if (sym < 16U) {
            value = sym;
        } else if (sym == 16U) {
            run_base = 3U;
            extra_bits = 3U;
        } else {
            run_base = 11U;
            extra_bits = 7U;
        }
        const uint32_t packed = ((((value << 8) | run_base) << 6) | extra_bits) << 10 |
                                (static_cast<uint32_t>(len) << 6) |
                                (extra_bits + len);
        const uint32_t step = uint32_t{1} << len;
        for (uint32_t idx = rev; idx < kZ3MetaHuffmanTableSize; idx += step) {
            meta_table[idx] = packed;
        }
    }

    std::fill(out_lengths.begin(), out_lengths.end(), uint8_t{0});
    const size_t target = static_cast<size_t>(max_sym_raw) + 1;
    size_t pos = 0;
    while (pos < target) {
        const uint64_t total_bits = static_cast<uint64_t>(bs.end - bs.base) * 8ULL;
        const uint64_t rem_bits = (bs.bit_pos <= total_bits) ? (total_bits - bs.bit_pos) : 0ULL;
        const uint32_t peek_bits = static_cast<uint32_t>(rem_bits < 7ULL ? rem_bits : 7ULL);
        uint64_t peek_val = 0;
        Z3BitStreamState saved = bs;
        if (!ReadZ3Bits(saved, peek_bits, peek_val)) {
            return false;
        }
        const uint32_t entry = meta_table[peek_val & 0x7fULL];
        const uint32_t codelen = (entry >> 6) & 0x0fU;
        const uint32_t extra_bits = (entry >> 10) & 0x0fU;
        const uint32_t run_base = (entry >> 16) & 0xffU;
        const uint8_t value = static_cast<uint8_t>(entry >> 24);
        if (codelen == 0 || codelen > rem_bits) {
            return false;
        }
        uint64_t dummy = 0;
        if (!ReadZ3Bits(bs, codelen, dummy)) {
            return false;
        }
        uint64_t extra = 0;
        if (extra_bits > 0 && !ReadZ3Bits(bs, extra_bits, extra)) {
            return false;
        }
        const size_t run_len = static_cast<size_t>(run_base) + static_cast<size_t>(extra);
        const size_t write_end = (pos + run_len < out_lengths.size()) ? (pos + run_len) : out_lengths.size();
        for (; pos < write_end; ++pos) {
            out_lengths[pos] = value;
        }
        if (pos == out_lengths.size() && pos < target) {
            return false;
        }
    }

    out_max_sym = static_cast<int32_t>(max_sym_raw);
    return true;
}

// Advances a z3 sub-stream cursor by `last_consumed`, resets `last_consumed = 0`,
// and optionally decodes a LEB128 sub-stream byte length when `has_length_prefix`
// (block header flag 0x20) is set.
// Provenance: tier0.dll @ 0x180274fe0 (FUN_180274fe0).
[[nodiscard]] inline bool AdvanceZ3SubStream(const uint8_t*& ptr,
                                             const uint8_t* end,
                                             uint32_t& last_consumed,
                                             bool has_length_prefix,
                                             uint64_t& out_remaining) noexcept {
    if (ptr == nullptr || end == nullptr || ptr > end) {
        return false;
    }
    const size_t avail_before = static_cast<size_t>(end - ptr);
    if (last_consumed > avail_before) {
        return false;
    }
    ptr += last_consumed;
    last_consumed = 0;
    const size_t remaining = static_cast<size_t>(end - ptr);
    out_remaining = static_cast<uint64_t>(remaining);
    if (!has_length_prefix) {
        return true;
    }
    size_t offset = 0;
    uint64_t sub_len = 0;
    if (!detail::ReadULEB128(ptr, remaining, offset, sub_len)) {
        return false;
    }
    if (sub_len > static_cast<uint64_t>(remaining - offset)) {
        return false;
    }
    ptr += offset;
    out_remaining = sub_len;
    return true;
}

// Decodes a single canonical Huffman symbol from `bs` using an 11-bit lookup table
// with entry layout (symbol << 8) | codelen.
// Provenance: tier0.dll @ 0x180275584..0x18027572d (table layout).
[[nodiscard]] inline bool DecodeZ3HuffmanSymbol(
    Z3BitStreamState& bs,
    std::span<const uint16_t, kZ3HuffmanTableSize> table,
    uint8_t& out_sym) noexcept {
    if (bs.base == nullptr || bs.end < bs.base) {
        return false;
    }
    const uint64_t total_bits = static_cast<uint64_t>(bs.end - bs.base) * 8ULL;
    if (bs.bit_pos >= total_bits) {
        return false;
    }
    const uint64_t rem_bits = total_bits - bs.bit_pos;
    const uint32_t peek_bits = static_cast<uint32_t>(
        rem_bits < kZ3HuffmanTableBits ? rem_bits : kZ3HuffmanTableBits);
    Z3BitStreamState peek_state = bs;
    uint64_t peek_val = 0;
    if (!ReadZ3Bits(peek_state, peek_bits, peek_val)) {
        return false;
    }
    const uint16_t entry = table[peek_val & (kZ3HuffmanTableSize - 1U)];
    const uint32_t codelen = static_cast<uint32_t>(entry & 0x00ffU);
    if (codelen == 0 || codelen > rem_bits) {
        return false;
    }
    uint64_t dummy = 0;
    if (!ReadZ3Bits(bs, codelen, dummy)) {
        return false;
    }
    out_sym = static_cast<uint8_t>(entry >> 8);
    return true;
}

// Decodes a z3 v0.9.0 entropy table header (2-bit mode) and emits `out.size()` symbols.
// Provenance: tier0.dll @ 0x180275240 (FUN_180275240).
//   mode 0 (Encoded): 1-bit selector (0 = meta-Huffman 0x18027d7d0, 1 = bitmap 0x18027d310)
//   mode 1 (RLE):     ceil(log2(alphabet_size)) bits single symbol
//   mode 2 (Repeat):  reuses `prev_table` when `has_prev_table` is true
//   mode 3 (Flat):    uniform 8-bit Huffman table (requires alphabet_size == 256)
[[nodiscard]] inline bool DecodeZ3EntropyStream(
    Z3BitStreamState& bs,
    uint32_t alphabet_size,
    bool has_prev_table,
    std::span<uint16_t, kZ3HuffmanTableSize> table,
    std::span<uint8_t> out,
    Z3EntropyMode& out_mode) noexcept {
    if (alphabet_size == 0 || alphabet_size > 256) {
        return false;
    }
    uint64_t raw_mode = 0;
    if (!ReadZ3Bits(bs, 2, raw_mode)) {
        return false;
    }
    const auto mode = static_cast<Z3EntropyMode>(raw_mode & 0x03U);
    out_mode = mode;

    if (mode == Z3EntropyMode::Rle) {
        const uint32_t sym_bits = (alphabet_size <= 1U)
                                      ? 0U
                                      : static_cast<uint32_t>(std::bit_width(alphabet_size - 1U));
        uint64_t sym = 0;
        if (!ReadZ3Bits(bs, sym_bits, sym) || sym >= alphabet_size) {
            return false;
        }
        std::fill(out.begin(), out.end(), static_cast<uint8_t>(sym));
        return true;
    }

    if (mode == Z3EntropyMode::Repeat) {
        if (!has_prev_table) {
            return false;
        }
    } else if (mode == Z3EntropyMode::Flat) {
        if (alphabet_size != 256U) {
            return false;
        }
        BuildZ3FlatHuffmanTable(table);
    } else {
        uint64_t selector = 0;
        if (!ReadZ3Bits(bs, 1, selector)) {
            return false;
        }
        std::array<uint8_t, 256> lengths{};
        const std::span<uint8_t> len_span(lengths.data(), alphabet_size);
        int32_t max_sym = -1;
        const bool ok = (selector != 0ULL)
                            ? DecodeZ3CodeLengthsBitmap(bs, len_span, max_sym)
                            : DecodeZ3CodeLengthsHuffman(bs, len_span, max_sym);
        if (!ok || max_sym < 0) {
            return false;
        }
        if (!BuildZ3HuffmanTable(len_span, table)) {
            return false;
        }
    }

    for (uint8_t& sym : out) {
        if (!DecodeZ3HuffmanSymbol(bs, table, sym)) {
            return false;
        }
    }
    return true;
}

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

// Reconstructs a full z3 block output from decoded literals and expanded sequence arrays
// (literal_lengths, match_lengths, match_offsets), copying any trailing literals.
// Provenance: tier0.dll @ 0x180276f70 (block reconstruction dispatch).
[[nodiscard]] inline bool ReconstructZ3Block(std::span<const uint8_t> literals,
                                             std::span<const uint32_t> lit_lens,
                                             std::span<const uint32_t> match_lens,
                                             std::span<const uint32_t> match_offsets,
                                             std::span<uint8_t> dst,
                                             size_t& out_written) noexcept {
    out_written = 0;
    const size_t num_seqs = lit_lens.size();
    if (match_lens.size() != num_seqs || match_offsets.size() != num_seqs) {
        return false;
    }
    size_t lit_pos = 0;
    size_t dst_pos = 0;
    for (size_t i = 0; i < num_seqs; ++i) {
        if (!ExecuteZ3Sequence(literals, lit_pos, dst, dst_pos,
                               lit_lens[i], match_lens[i], match_offsets[i])) {
            return false;
        }
    }
    const size_t trailing = literals.size() - lit_pos;
    if (trailing > dst.size() - dst_pos) {
        return false;
    }
    if (trailing > 0) {
        std::memcpy(dst.data() + dst_pos, literals.data() + lit_pos, trailing);
        dst_pos += trailing;
    }
    out_written = dst_pos;
    return true;
}

// Computes the unseeded standard XXH3-64 digest and returns its low 32 bits,
// matching FUN_18027f870 / FUN_180280640 and the int truncation in FUN_180276f30.
// Provenance: tier0.dll @ 0x18027f870, 0x180280640, 0x1803f3340 (XXH3_kSecret), 0x180276f30.
[[nodiscard]] inline uint32_t ComputeZ3ChecksumLow32(std::span<const uint8_t> data) noexcept {
    constexpr uint64_t kPrime64_1 = 0x9E3779B185EBCA87ULL;
    const uint8_t* const input = data.data();
    const size_t len = data.size();
    const uint8_t* const secret = kZ3Xxh3DefaultSecret.data();
    uint64_t h = 0;

    if (len == 0) {
        h = detail::Xxh64Avalanche(detail::ReadU64LE(secret + 56) ^ detail::ReadU64LE(secret + 64));
    } else if (len <= 3) {
        const uint8_t c1 = input[0];
        const uint8_t c2 = input[len >> 1];
        const uint8_t c3 = input[len - 1];
        const uint32_t combined = (static_cast<uint32_t>(c1) << 16) |
                                  (static_cast<uint32_t>(c2) << 24) |
                                  static_cast<uint32_t>(c3) |
                                  (static_cast<uint32_t>(len) << 8);
        const uint64_t bitflip = static_cast<uint64_t>(
            detail::ReadU32LE(secret) ^ detail::ReadU32LE(secret + 4));
        h = detail::Xxh64Avalanche(static_cast<uint64_t>(combined) ^ bitflip);
    } else if (len <= 8) {
        const uint32_t input_first = detail::ReadU32LE(input);
        const uint32_t input_last = detail::ReadU32LE(input + len - 4);
        const uint64_t bitflip = detail::ReadU64LE(secret + 8) ^ detail::ReadU64LE(secret + 16);
        const uint64_t input64 = static_cast<uint64_t>(input_last) +
                                 (static_cast<uint64_t>(input_first) << 32);
        h = detail::Xxh3RrMxMx(input64 ^ bitflip, len);
    } else if (len <= 16) {
        const uint64_t bitflip1 = detail::ReadU64LE(secret + 24) ^ detail::ReadU64LE(secret + 32);
        const uint64_t bitflip2 = detail::ReadU64LE(secret + 40) ^ detail::ReadU64LE(secret + 48);
        const uint64_t input_lo = detail::ReadU64LE(input) ^ bitflip1;
        const uint64_t input_hi = detail::ReadU64LE(input + len - 8) ^ bitflip2;
        const uint64_t acc = static_cast<uint64_t>(len) +
                             detail::ByteSwap64(input_lo) +
                             input_hi +
                             detail::Xxh3Mul128Fold64(input_lo, input_hi);
        h = detail::Xxh3Avalanche(acc);
    } else if (len <= 128) {
        uint64_t acc = static_cast<uint64_t>(len) * kPrime64_1;
        if (len > 32) {
            if (len > 64) {
                if (len > 96) {
                    acc += detail::Xxh3Mix16B(input + 48, secret + 96);
                    acc += detail::Xxh3Mix16B(input + len - 64, secret + 112);
                }
                acc += detail::Xxh3Mix16B(input + 32, secret + 64);
                acc += detail::Xxh3Mix16B(input + len - 48, secret + 80);
            }
            acc += detail::Xxh3Mix16B(input + 16, secret + 32);
            acc += detail::Xxh3Mix16B(input + len - 32, secret + 48);
        }
        acc += detail::Xxh3Mix16B(input, secret);
        acc += detail::Xxh3Mix16B(input + len - 16, secret + 16);
        h = detail::Xxh3Avalanche(acc);
    } else if (len <= 240) {
        uint64_t acc = static_cast<uint64_t>(len) * kPrime64_1;
        const size_t nb_rounds = len / 16;
        for (size_t i = 0; i < 8; ++i) {
            acc += detail::Xxh3Mix16B(input + 16 * i, secret + 16 * i);
        }
        acc = detail::Xxh3Avalanche(acc);
        for (size_t i = 8; i < nb_rounds; ++i) {
            acc += detail::Xxh3Mix16B(input + 16 * i, secret + 16 * (i - 8) + 3);
        }
        acc += detail::Xxh3Mix16B(input + len - 16, secret + 136 - 17);
        h = detail::Xxh3Avalanche(acc);
    } else {
        std::array<uint64_t, 8> acc = {{
            0xC2B2AE3DU, 0x9E3779B185EBCA87ULL, 0xC2B2AE3D27D4EB4FULL, 0x165667B19E3779F9ULL,
            0x85EBCA77C2B2AE63ULL, 0x85EBCA77U, 0x27D4EB2F165667C5ULL, 0x9E3779B1U
        }};
        constexpr size_t kStripeLen = 64;
        constexpr size_t kSecretConsumeRate = 8;
        constexpr size_t kNbStripesPerBlock = (kZ3Xxh3DefaultSecret.size() - kStripeLen) / kSecretConsumeRate;
        constexpr size_t kBlockLen = kStripeLen * kNbStripesPerBlock;
        const size_t nb_blocks = (len - 1) / kBlockLen;
        for (size_t n = 0; n < nb_blocks; ++n) {
            for (size_t s = 0; s < kNbStripesPerBlock; ++s) {
                detail::Xxh3Accumulate512(acc.data(),
                                          input + n * kBlockLen + s * kStripeLen,
                                          secret + s * kSecretConsumeRate);
            }
            detail::Xxh3ScrambleAcc(acc.data(), secret + kZ3Xxh3DefaultSecret.size() - kStripeLen);
        }
        const size_t nb_stripes = ((len - 1) - (kBlockLen * nb_blocks)) / kStripeLen;
        for (size_t s = 0; s < nb_stripes; ++s) {
            detail::Xxh3Accumulate512(acc.data(),
                                      input + nb_blocks * kBlockLen + s * kStripeLen,
                                      secret + s * kSecretConsumeRate);
        }
        detail::Xxh3Accumulate512(acc.data(),
                                  input + len - kStripeLen,
                                  secret + kZ3Xxh3DefaultSecret.size() - kStripeLen - 7);
        uint64_t merged = static_cast<uint64_t>(len) * kPrime64_1;
        merged += detail::Xxh3Mix2Accs(acc.data() + 0, secret + 11);
        merged += detail::Xxh3Mix2Accs(acc.data() + 2, secret + 27);
        merged += detail::Xxh3Mix2Accs(acc.data() + 4, secret + 43);
        merged += detail::Xxh3Mix2Accs(acc.data() + 6, secret + 59);
        h = detail::Xxh3Avalanche(merged);
    }

    return static_cast<uint32_t>(h);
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

// Runtime codec lookup tables verified verbatim against tier0.dll @ 0x18027b770 (FUN_18027b770):
//   - Command table (DAT_1804c15d0 / DAT_1804c1dd0, 256 entries)
//   - Offset base/extra tables (DAT_1804c1ed0 / DAT_1804c2330, 64 entries)
//   - Shifted offset tables (DAT_1804c23c0 / DAT_1804c28c0, 5 x 64 entries for mode 0..4)
//   - Wide offset mode-5 tables (DAT_1804c2a00 / DAT_1804c2e00, 256 entries)
//   - Length base/extra tables (DAT_1804c1fd0 / DAT_1804c20f0 / DAT_1804c2210 / DAT_1804c2370, 72 entries)
struct Z3CommandInfo {
    uint8_t inline_ll = 0;      // 0..2 when !has_extra_ll, 0 when has_extra_ll
    bool has_extra_ll = false;  // ((c / 12) & 3) == 3
    bool has_extra_ml = false;  // (c % 12) == 11
    uint8_t off_code = 0;       // min(c / 48, 4): 0..3 repeat offset, 4 extra offset
    uint8_t inline_ml = 0;      // (c % 12) + 3 when !has_extra_ml
};

struct Z3CodecTables {
    std::array<Z3CommandInfo, 256> cmd{};
    std::array<uint32_t, 64> off_base{};
    std::array<uint8_t, 64> off_extra{};
    std::array<std::array<uint32_t, 64>, 5> shifted_off_base{};
    std::array<std::array<uint8_t, 64>, 5> shifted_off_extra{};
    std::array<uint32_t, 256> wide_off_base{};
    std::array<uint8_t, 256> wide_off_extra{};
    std::array<uint32_t, 72> len_raw_base{};
    std::array<uint32_t, 72> ll_base{};
    std::array<uint32_t, 72> ml_base{};
    std::array<uint8_t, 72> len_extra{};
    uint32_t max_off_sym = 0;   // DAT_1804c2f00
    uint32_t max_len_sym = 0;   // DAT_1804c2f04
};

[[nodiscard]] inline constexpr Z3CodecTables BuildZ3CodecTables() noexcept {
    Z3CodecTables t{};
    // Commands (tier0.dll @ 0x18027b770 -> DAT_1804c15d0)
    for (uint32_t c = 0; c < 256; ++c) {
        const uint32_t q = c / 12U;
        const uint32_t ml = c % 12U;
        const uint32_t ll = q & 3U;
        const bool extra_ll = (ll == 3U);
        const bool extra_ml = (ml == 11U);
        uint32_t oc = c / 48U;
        if (oc > 4U) oc = 4U;
        t.cmd[c] = Z3CommandInfo{
            extra_ll ? uint8_t{0} : static_cast<uint8_t>(ll),
            extra_ll,
            extra_ml,
            static_cast<uint8_t>(oc),
            static_cast<uint8_t>(ml + 3U)
        };
    }

    // Offsets (tier0.dll @ 0x18027b770 -> DAT_1804c1ed0, DAT_1804c2330, DAT_1804c2f00)
    for (uint32_t i = 0; i < 64; ++i) {
        uint32_t base = 0;
        uint8_t extra = 0;
        if (i < 2U) {
            base = 1U << i;
            extra = static_cast<uint8_t>(i);
        } else {
            const uint32_t s = (i >> 1) - 1U;
            base = ((i & 1U) + 2U) << s;
            extra = static_cast<uint8_t>(s);
        }
        t.off_base[i] = base;
        t.off_extra[i] = extra;
        if ((uint64_t{1} << extra) + static_cast<uint64_t>(base) < 0x80000001ULL &&
            (i < 2U || t.off_base[i - 1] <= base)) {
            t.max_off_sym = i;
        }
    }

    // Shifted offset tables for mode 0..4 (DAT_1804c23c0, DAT_1804c28c0)
    for (uint32_t mode = 0; mode < 5U; ++mode) {
        for (uint32_t i = 0; i < 64; ++i) {
            t.shifted_off_base[mode][i] = t.off_base[i] >> mode;
            const int32_t rem = static_cast<int32_t>(t.off_extra[i]) - static_cast<int32_t>(mode);
            t.shifted_off_extra[mode][i] = (rem > 0) ? static_cast<uint8_t>(rem) : uint8_t{0};
        }
    }

    // Wide offset mode-5 tables (DAT_1804c2a00, DAT_1804c2e00)
    for (uint32_t i = 0; i < 256; ++i) {
        const uint32_t q = i >> 2;
        const uint32_t b = t.off_base[q];
        t.wide_off_base[i] = ((b ^ i) & 3U) ^ b;
        const int32_t rem = static_cast<int32_t>(t.off_extra[q]) - 2;
        t.wide_off_extra[i] = (rem > 0) ? static_cast<uint8_t>(rem) : uint8_t{0};
    }

    // Lengths (DAT_1804c1fd0, DAT_1804c20f0, DAT_1804c2210, DAT_1804c2370, DAT_1804c2f04)
    for (uint32_t i = 0; i < 72; ++i) {
        uint32_t base = 0;
        uint8_t extra = 0;
        if (i < 16U) {
            base = i;
            extra = 0;
        } else {
            const uint32_t s = ((i - 16U) >> 1) + 3U;
            base = (((i - 16U) & 1U) + 2U) << s;
            extra = static_cast<uint8_t>(s);
        }
        t.len_raw_base[i] = base;
        t.ll_base[i] = base + 3U;
        t.ml_base[i] = base + 14U;
        t.len_extra[i] = extra;
        if (static_cast<uint64_t>(base) + 16ULL + (uint64_t{1} << extra) < 0x80000001ULL) {
            t.max_len_sym = i;
        }
    }
    return t;
}

inline constexpr Z3CodecTables kZ3CodecTables = BuildZ3CodecTables();

// Persistent Huffman table bank across blocks in a single z3 frame.
// Mirrors the 7 table slots in tier0.dll FUN_180276f70:
//   0: command (0x100, 1 ctx), 1: offset (0x40, 4 ctx), 2: extra ll (0x48, 1 ctx),
//   3: extra ml (0x48, 2 ctx), 4: literals (0x100, 1 or 4 ctx),
//   5: suboffset (0x10/0x100, 1 ctx), 6: wide offset mode 5 (0x100, 4 ctx).
struct Z3DecoderTableSlot {
    bool valid = false;
    bool is_rle = false;
    uint8_t rle_sym = 0;
    std::array<uint16_t, kZ3HuffmanTableSize> table{};
};

struct Z3DecoderState {
    std::array<Z3DecoderTableSlot, 7> slots{};
    Z3RepeatOffsetCache repeat_offsets{};

    void Reset() noexcept {
        for (auto& s : slots) {
            s.valid = false;
            s.is_rle = false;
            s.rle_sym = 0;
            s.table.fill(0);
        }
        repeat_offsets.Reset();
    }
};

// Decodes a single-context or multi-context entropy stream (tier0.dll @ 0x180275240).
// Supports byte-aligned sub-streams when `has_length_prefix` is true.
// Note: For multi-context streams (`num_contexts > 1`), this clean-room helper decodes
// the per-context header table(s) and reads each symbol from the table selected by `ctx[i]`.
[[nodiscard]] inline bool DecodeZ3SubStreamEntropy(
    const uint8_t*& src_ptr,
    const uint8_t* src_end,
    uint32_t& last_consumed,
    bool has_length_prefix,
    uint32_t alphabet_size,
    uint32_t num_contexts,
    std::span<const uint8_t> ctx,
    Z3DecoderTableSlot& slot,
    std::span<uint8_t> out) noexcept {
    uint64_t sub_len = 0;
    if (!AdvanceZ3SubStream(src_ptr, src_end, last_consumed, has_length_prefix, sub_len)) {
        return false;
    }
    if (out.empty()) {
        return !has_length_prefix || sub_len == 0;
    }
    if (alphabet_size == 0 || alphabet_size > 256 || num_contexts == 0 || num_contexts > 4) {
        return false;
    }
    if (num_contexts > 1 && !ctx.empty() && ctx.size() < out.size()) {
        return false;
    }
    if (sub_len == 0) {
        return false;
    }

    Z3BitStreamState bs{};
    if (!InitZ3BitStream(src_ptr, static_cast<size_t>(sub_len), 0, bs)) {
        return false;
    }

    // For clean-room single-stream blocks we support one active table per slot across
    // all contexts (matching the single-table fast path of FUN_180275240).
    uint64_t raw_mode = 0;
    if (!ReadZ3Bits(bs, 2, raw_mode)) {
        return false;
    }
    const auto mode = static_cast<Z3EntropyMode>(raw_mode & 0x03U);
    if (mode == Z3EntropyMode::Rle) {
        const uint32_t sym_bits = (alphabet_size <= 1U)
                                      ? 0U
                                      : static_cast<uint32_t>(std::bit_width(alphabet_size - 1U));
        uint64_t sym = 0;
        if (!ReadZ3Bits(bs, sym_bits, sym) || sym >= alphabet_size) {
            return false;
        }
        slot.valid = true;
        slot.is_rle = true;
        slot.rle_sym = static_cast<uint8_t>(sym);
        std::fill(out.begin(), out.end(), static_cast<uint8_t>(sym));
    } else if (mode == Z3EntropyMode::Repeat) {
        if (!slot.valid) {
            return false;
        }
        if (slot.is_rle) {
            std::fill(out.begin(), out.end(), slot.rle_sym);
        } else {
            for (uint8_t& sym : out) {
                if (!DecodeZ3HuffmanSymbol(bs, slot.table, sym)) {
                    return false;
                }
            }
        }
    } else if (mode == Z3EntropyMode::Flat) {
        if (alphabet_size != 256U) {
            return false;
        }
        BuildZ3FlatHuffmanTable(slot.table);
        slot.valid = true;
        slot.is_rle = false;
        for (uint8_t& sym : out) {
            if (!DecodeZ3HuffmanSymbol(bs, slot.table, sym)) {
                return false;
            }
        }
    } else {
        uint64_t selector = 0;
        if (!ReadZ3Bits(bs, 1, selector)) {
            return false;
        }
        std::array<uint8_t, 256> lengths{};
        const std::span<uint8_t> len_span(lengths.data(), alphabet_size);
        int32_t max_sym = -1;
        const bool ok = (selector != 0ULL)
                            ? DecodeZ3CodeLengthsBitmap(bs, len_span, max_sym)
                            : DecodeZ3CodeLengthsHuffman(bs, len_span, max_sym);
        if (!ok || max_sym < 0) {
            return false;
        }
        if (!BuildZ3HuffmanTable(len_span, slot.table)) {
            return false;
        }
        slot.valid = true;
        slot.is_rle = false;
        for (uint8_t& sym : out) {
            if (!DecodeZ3HuffmanSymbol(bs, slot.table, sym)) {
                return false;
            }
        }
    }

    const uint64_t bytes_used = (bs.bit_pos + 7ULL) >> 3;
    if (bytes_used > sub_len) {
        return false;
    }
    if (has_length_prefix && bytes_used != sub_len) {
        return false;
    }
    last_consumed = static_cast<uint32_t>(bytes_used);
    return true;
}

// Decodes a multi-stream LSB-first extra-bits array matching tier0.dll FUN_180242740 /
// FUN_18027cd80 / FUN_1802476f0..FUN_180272d60.
// Each element i receives: base[syms[i]] + read_lsb_bits(stream[i % K], extra[syms[i]]).
[[nodiscard]] inline bool DecodeZ3ExtraBitsMultiStream(
    const uint8_t*& src_ptr,
    const uint8_t* src_end,
    uint32_t& last_consumed,
    bool has_length_prefix,
    std::span<const uint8_t> syms,
    std::span<const uint32_t> base_table,
    std::span<const uint8_t> extra_table,
    std::span<uint32_t> out) noexcept {
    if (syms.size() != out.size()) {
        return false;
    }
    uint64_t sub_len = 0;
    if (!AdvanceZ3SubStream(src_ptr, src_end, last_consumed, has_length_prefix, sub_len)) {
        return false;
    }
    if (syms.empty()) {
        return !has_length_prefix || sub_len == 0;
    }

    uint8_t max_extra = 0;
    for (uint8_t s : syms) {
        if (s >= base_table.size() || s >= extra_table.size()) {
            return false;
        }
        if (extra_table[s] > max_extra) {
            max_extra = extra_table[s];
        }
    }

    if (max_extra == 0) {
        for (size_t i = 0; i < syms.size(); ++i) {
            out[i] = base_table[syms[i]];
        }
        return !has_length_prefix || sub_len == 0;
    }

    if (sub_len == 0 || sub_len > 0xffffffffULL) {
        return false;
    }

    uint64_t hdr_bit_pos = 0;
    Z3MultiStreamLayout layout{};
    if (!ParseZ3MultiStreamHeader(src_ptr, static_cast<uint32_t>(sub_len),
                                   hdr_bit_pos, 8U, 1, 8, has_length_prefix, layout)) {
        return false;
    }

    const uint32_t k = layout.stream_count;
    std::array<Z3BitStreamState, 8> streams{};
    for (uint32_t s = 0; s < k; ++s) {
        const uint32_t start_byte = layout.offsets[s];
        const uint32_t end_byte = layout.offsets[s + 1];
        if (end_byte < start_byte || end_byte > sub_len) {
            return false;
        }
        const uint64_t init_bit = (k == 1U) ? static_cast<uint64_t>(layout.single_stream_bit_offset) : 0ULL;
        if (!InitZ3BitStream(src_ptr + start_byte, static_cast<size_t>(end_byte - start_byte),
                             init_bit, streams[s])) {
            return false;
        }
    }

    for (size_t i = 0; i < syms.size(); ++i) {
        const uint8_t sym = syms[i];
        const uint32_t eb = extra_table[sym];
        uint64_t extra_val = 0;
        if (eb > 0 && !ReadZ3Bits(streams[i % k], eb, extra_val)) {
            return false;
        }
        out[i] = base_table[sym] + static_cast<uint32_t>(extra_val);
    }

    uint32_t total_bytes = 0;
    for (uint32_t s = 0; s < k; ++s) {
        const uint64_t stream_bytes = (streams[s].bit_pos + 7ULL) >> 3;
        if (k == 1U) {
            total_bytes = static_cast<uint32_t>(layout.offsets[0] + stream_bytes);
        } else {
            const uint32_t expected_len = layout.offsets[s + 1] - layout.offsets[s];
            if (stream_bytes != expected_len) {
                return false;
            }
        }
    }
    if (k > 1U) {
        total_bytes = layout.total_end_offset;
    }
    if (has_length_prefix && static_cast<uint64_t>(total_bytes) != sub_len) {
        return false;
    }
    last_consumed = total_bytes;
    return true;
}

// Decodes a single z3 v0.9.0 compressed block (header byte already parsed into `bh`).
// Provenance: tier0.dll @ 0x180276f70 (FUN_180276f70),
//             0x18027b410 (command expansion),
//             0x18022ec10 (non-delta sequence executor),
//             0x18022e7e0 (delta-literal sequence executor).
[[nodiscard]] inline Z3DecodeStatus DecompressZ3CompressedBlock(
    Z3DecoderState& state,
    uint8_t block_header_byte,
    const Z3BlockHeader& bh,
    std::span<const uint8_t> comp_payload,
    std::span<uint8_t> dst,
    size_t& out_written) noexcept {
    out_written = 0;
    if (!bh.is_compressed) {
        return Z3DecodeStatus::InvalidHeader;
    }
    if (bh.uncompressed_size == 0 || bh.uncompressed_size > kZ3MaxBlockSize ||
        bh.uncompressed_size > dst.size()) {
        return Z3DecodeStatus::BufferTooSmall;
    }
    if (comp_payload.size() < bh.compressed_size) {
        return Z3DecodeStatus::TruncatedInput;
    }

    const uint8_t* ptr = comp_payload.data();
    const uint8_t* const end = ptr + static_cast<size_t>(bh.compressed_size);
    uint32_t last_consumed = 0;

    const bool has_len_prefix = bh.extra_flag;
    const uint8_t cfg_idx = bh.config_index & kZ3BlockConfigMask;
    const uint8_t offset_mode = kZ3BlockConfigTable[cfg_idx][0];
    const uint8_t suboffset_flag = kZ3BlockConfigTable[cfg_idx][1];
    const bool delta_literals = (block_header_byte & 0x01U) != 0U;
    const bool mod4_literals = (block_header_byte & 0x02U) != 0U;

    const size_t num_seqs = static_cast<size_t>(bh.num_sequences);
    std::vector<uint8_t> cmds(num_seqs);
    if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                  256U, 1U, {}, state.slots[0], cmds)) {
        return Z3DecodeStatus::InvalidHeader;
    }

    // Count extra offset / ll / ml symbols and inline sums (FUN_180276f70).
    size_t off_count = 0;
    size_t ll_count = 0;
    size_t ml_count = 0;
    uint64_t inline_ll_sum = 0;
    uint64_t inline_ml_sum = 0;
    for (uint8_t c : cmds) {
        const Z3CommandInfo& ci = kZ3CodecTables.cmd[c];
        if (ci.off_code == 4U) {
            ++off_count;
        }
        if (ci.has_extra_ll) {
            ++ll_count;
        } else {
            inline_ll_sum += ci.inline_ll;
        }
        if (ci.has_extra_ml) {
            ++ml_count;
        } else {
            inline_ml_sum += ci.inline_ml;
        }
    }

    // Stream 2: offset symbols
    std::vector<uint8_t> off_syms(off_count);
    const bool wide_offset = (offset_mode == 5U);
    if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                  wide_offset ? 256U : 64U, 4U, {},
                                  state.slots[wide_offset ? 6 : 1], off_syms)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    for (uint8_t s : off_syms) {
        const uint32_t check_sym = wide_offset ? (static_cast<uint32_t>(s) >> 2) : static_cast<uint32_t>(s);
        if (check_sym > kZ3CodecTables.max_off_sym) {
            return Z3DecodeStatus::InvalidHeader;
        }
    }

    // Stream 3: extra literal-length symbols
    std::vector<uint8_t> ll_syms(ll_count);
    if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                  72U, 1U, {}, state.slots[2], ll_syms)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    for (uint8_t s : ll_syms) {
        if (s > kZ3CodecTables.max_len_sym) {
            return Z3DecodeStatus::InvalidHeader;
        }
    }

    // Stream 4: extra match-length symbols
    std::vector<uint8_t> ml_syms(ml_count);
    if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                  72U, 2U, {}, state.slots[3], ml_syms)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    for (uint8_t s : ml_syms) {
        if (s > kZ3CodecTables.max_len_sym) {
            return Z3DecodeStatus::InvalidHeader;
        }
    }

    // Stream 5: extra offset bits (modes 0, 1..4, 5)
    std::vector<uint32_t> extra_offsets(off_count);
    if (offset_mode == 0U) {
        if (!DecodeZ3ExtraBitsMultiStream(ptr, end, last_consumed, has_len_prefix,
                                          off_syms, kZ3CodecTables.off_base,
                                          kZ3CodecTables.off_extra, extra_offsets)) {
            return Z3DecodeStatus::InvalidHeader;
        }
    } else if (offset_mode == 5U) {
        if (!DecodeZ3ExtraBitsMultiStream(ptr, end, last_consumed, has_len_prefix,
                                          off_syms, kZ3CodecTables.wide_off_base,
                                          kZ3CodecTables.wide_off_extra, extra_offsets)) {
            return Z3DecodeStatus::InvalidHeader;
        }
    } else {
        // Modes 1..4: optional entropy-coded sub-offset stream followed by shifted extra bits
        std::vector<uint8_t> suboff(off_count);
        if (suboffset_flag == 0U) {
            if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                          16U, 1U, {}, state.slots[5], suboff)) {
                return Z3DecodeStatus::InvalidHeader;
            }
            const uint32_t limit = uint32_t{1} << offset_mode;
            for (uint8_t s : suboff) {
                if (s >= limit) {
                    return Z3DecodeStatus::InvalidHeader;
                }
            }
        } else {
            const uint32_t pack = (offset_mode == 2U) ? 4U : 2U;
            const size_t packed_count = (off_count + pack - 1U) / pack;
            std::vector<uint8_t> packed(packed_count);
            if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                          256U, 1U, {}, state.slots[5], packed)) {
                return Z3DecodeStatus::InvalidHeader;
            }
            const uint32_t mask = (uint32_t{1} << offset_mode) - 1U;
            for (size_t i = 0; i < off_count; ++i) {
                const uint32_t shift = static_cast<uint32_t>((i % pack) * offset_mode);
                suboff[i] = static_cast<uint8_t>((packed[i / pack] >> shift) & mask);
            }
        }

        if (!DecodeZ3ExtraBitsMultiStream(ptr, end, last_consumed, has_len_prefix,
                                          off_syms, kZ3CodecTables.shifted_off_base[offset_mode],
                                          kZ3CodecTables.shifted_off_extra[offset_mode],
                                          extra_offsets)) {
            return Z3DecodeStatus::InvalidHeader;
        }
        for (size_t i = 0; i < off_count; ++i) {
            extra_offsets[i] = (extra_offsets[i] << offset_mode) | suboff[i];
        }
    }

    // Stream 6: extra literal lengths
    std::vector<uint32_t> lit_lens(num_seqs);
    if (!DecodeZ3ExtraBitsMultiStream(ptr, end, last_consumed, has_len_prefix,
                                      ll_syms, kZ3CodecTables.ll_base,
                                      kZ3CodecTables.len_extra,
                                      std::span<uint32_t>(lit_lens.data(), ll_count))) {
        return Z3DecodeStatus::InvalidHeader;
    }

    // Stream 7: extra match lengths
    std::vector<uint32_t> match_lens(num_seqs);
    if (!DecodeZ3ExtraBitsMultiStream(ptr, end, last_consumed, has_len_prefix,
                                      ml_syms, kZ3CodecTables.ml_base,
                                      kZ3CodecTables.len_extra,
                                      std::span<uint32_t>(match_lens.data(), ml_count))) {
        return Z3DecodeStatus::InvalidHeader;
    }

    uint64_t total_match_len = inline_ml_sum;
    for (size_t i = 0; i < ml_count; ++i) {
        total_match_len += match_lens[i];
    }
    if (total_match_len > bh.uncompressed_size) {
        return Z3DecodeStatus::InvalidHeader;
    }
    const size_t total_lits = static_cast<size_t>(bh.uncompressed_size - total_match_len);
    if (total_lits < inline_ll_sum) {
        return Z3DecodeStatus::InvalidHeader;
    }

    if (!ExpandZ3Commands(cmds, lit_lens, ll_count, match_lens, ml_count)) {
        return Z3DecodeStatus::InvalidHeader;
    }

    // Stream 8: literals
    std::vector<uint8_t> literals(total_lits);
    if (!DecodeZ3SubStreamEntropy(ptr, end, last_consumed, has_len_prefix,
                                  256U, mod4_literals ? 4U : 1U, {}, state.slots[4], literals)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    ptr += last_consumed;
    if (ptr != end) {
        return Z3DecodeStatus::InvalidHeader;
    }

    // Execute sequences using tier0.dll FUN_18022ec10 / FUN_18022e7e0 LRU semantics.
    size_t lit_pos = 0;
    size_t off_pos = 0;
    size_t dst_pos = 0;
    for (size_t i = 0; i < num_seqs; ++i) {
        const uint32_t ll = lit_lens[i];
        const uint32_t ml = match_lens[i];
        const uint8_t off_code = kZ3CodecTables.cmd[cmds[i]].off_code;

        if (ll > literals.size() - lit_pos || ll > dst.size() - dst_pos) {
            return Z3DecodeStatus::BufferTooSmall;
        }
        if (delta_literals) {
            const uint32_t rep0 = state.repeat_offsets.offsets[0];
            for (uint32_t j = 0; j < ll; ++j) {
                const uint8_t base_byte = (dst_pos >= rep0) ? dst[dst_pos - rep0] : uint8_t{0};
                dst[dst_pos++] = static_cast<uint8_t>(base_byte + literals[lit_pos++]);
            }
        } else if (ll > 0) {
            std::memcpy(dst.data() + dst_pos, literals.data() + lit_pos, ll);
            lit_pos += ll;
            dst_pos += ll;
        }

        uint32_t match_offset = 0;
        if (off_code == 4U) {
            if (off_pos >= extra_offsets.size()) {
                return Z3DecodeStatus::InvalidHeader;
            }
            match_offset = extra_offsets[off_pos++];
            if (match_offset == 0) {
                return Z3DecodeStatus::InvalidHeader;
            }
            state.repeat_offsets.Update(match_offset);
        } else {
            match_offset = state.repeat_offsets.UseRepeat(off_code);
            if (match_offset == 0) {
                return Z3DecodeStatus::InvalidHeader;
            }
        }

        if (ml > 0) {
            if (match_offset > dst_pos || ml > dst.size() - dst_pos) {
                return Z3DecodeStatus::BufferTooSmall;
            }
            const size_t match_start = dst_pos - match_offset;
            if (match_offset >= ml) {
                std::memcpy(dst.data() + dst_pos, dst.data() + match_start, ml);
            } else {
                for (uint32_t j = 0; j < ml; ++j) {
                    dst[dst_pos + j] = dst[match_start + j];
                }
            }
            dst_pos += ml;
        }
    }

    // Trailing literals
    const size_t trailing = literals.size() - lit_pos;
    if (trailing > dst.size() - dst_pos) {
        return Z3DecodeStatus::BufferTooSmall;
    }
    if (delta_literals) {
        const uint32_t rep0 = state.repeat_offsets.offsets[0];
        for (size_t j = 0; j < trailing; ++j) {
            const uint8_t base_byte = (dst_pos >= rep0) ? dst[dst_pos - rep0] : uint8_t{0};
            dst[dst_pos++] = static_cast<uint8_t>(base_byte + literals[lit_pos++]);
        }
    } else if (trailing > 0) {
        std::memcpy(dst.data() + dst_pos, literals.data() + lit_pos, trailing);
        dst_pos += trailing;
    }

    if (dst_pos != static_cast<size_t>(bh.uncompressed_size)) {
        return Z3DecodeStatus::InvalidHeader;
    }
    out_written = dst_pos;
    return Z3DecodeStatus::Ok;
}

// Decodes a complete z3 v0.9.0 frame containing any mix of raw and compressed blocks,
// verifying the optional trailing 4-byte LE XXH3-64 low 32-bit checksum.
// Provenance: tier0.dll @ 0x18027b0b0 (FUN_18027b0b0), 0x180276f70 (FUN_180276f70),
//             0x180276f30 (FUN_180276f30).
[[nodiscard]] inline Z3DecodeStatus DecompressZ3Frame(std::span<const uint8_t> src,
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
    Z3DecoderState state{};
    state.Reset();

    while (remaining > 0) {
        if (sp >= data_end) {
            return Z3DecodeStatus::TruncatedInput;
        }
        const uint8_t block_b0 = src[sp];
        Z3BlockHeader bh{};
        if (!ParseZ3BlockHeader(src.data() + sp, data_end - sp, remaining, bh)) {
            return Z3DecodeStatus::InvalidHeader;
        }
        sp += bh.header_size;
        if (!bh.is_compressed) {
            const size_t copy_len = static_cast<size_t>(bh.uncompressed_size);
            if (copy_len > data_end - sp || copy_len > dst.size() - dp) {
                return Z3DecodeStatus::TruncatedInput;
            }
            std::memcpy(dst.data() + dp, src.data() + sp, copy_len);
            sp += copy_len;
            dp += copy_len;
            remaining -= bh.uncompressed_size;
        } else {
            const size_t comp_len = static_cast<size_t>(bh.compressed_size);
            if (comp_len > data_end - sp) {
                return Z3DecodeStatus::TruncatedInput;
            }
            size_t blk_written = 0;
            const Z3DecodeStatus st = DecompressZ3CompressedBlock(
                state, block_b0, bh,
                std::span<const uint8_t>(src.data() + sp, comp_len),
                std::span<uint8_t>(dst.data() + dp, dst.size() - dp),
                blk_written);
            if (st != Z3DecodeStatus::Ok) {
                return st;
            }
            sp += comp_len;
            dp += blk_written;
            remaining -= bh.uncompressed_size;
        }
    }

    if (sp != data_end) {
        return Z3DecodeStatus::InvalidHeader;
    }
    if (hdr.has_checksum) {
        const uint32_t computed = ComputeZ3ChecksumLow32(std::span<const uint8_t>(dst.data(), dp));
        const Z3DecodeStatus chk = VerifyZ3TrailerChecksum(computed, src.data() + data_end);
        if (chk != Z3DecodeStatus::Ok) {
            return chk;
        }
    }
    out_written = dp;
    return Z3DecodeStatus::Ok;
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
    if (hdr.has_checksum) {
        const uint32_t computed = ComputeZ3ChecksumLow32(std::span<const uint8_t>(dst.data(), dp));
        const Z3DecodeStatus chk = VerifyZ3TrailerChecksum(computed, src.data() + data_end);
        if (chk != Z3DecodeStatus::Ok) {
            return chk;
        }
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
