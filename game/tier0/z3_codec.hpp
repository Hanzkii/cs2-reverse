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
//   - materialsystem2.dll @ 0x1800b7510 (FUN_1800b7510): VCS3 header validation + DATA lookup (FUN_180084fe0)
//   - materialsystem2.dll @ 0x18011f050: embedded Z3D2 dict (65,377 B, dict_id 0xe60c546c)
//   - materialsystem2.dll @ 0x18012efc0: embedded Z3D2 dict (65,365 B, dict_id 0xc832b0cc)

#include <array>
#include <cstddef>
#include <cstdint>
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
