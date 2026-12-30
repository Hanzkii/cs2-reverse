#pragma once

// Clean-room parser and z3 dispatch layer for CS2 Build 27459479
// materialsystem2.dll VCS3 compiled shader containers.
//
// Binary provenance (docs/z3-compression-codec-27459479.md, image base 0x180000000):
//   - materialsystem2.dll @ 0x1800b7510 (CVfx::ParseResourceFileHeader):
//       assert string @ 0x1800fd890; checks *(int16_t*)(hdr + 4) == 0x0c (12)
//       and *(uint16_t*)(hdr + 6) == 0x48 (72), locates "DATA" via 0x180084fe0,
//       optionally returns *(uint32_t*)hdr (file_size) and copies DATA payload.
//   - materialsystem2.dll @ 0x180084fe0 (FindResourceBlockByFourCC):
//       scans block_count entries of 12 bytes (fourcc, rel_offset, size)
//       starting at (hdr + 8) + *(int32_t*)(hdr + 8); payload pointer is
//       (&entry.rel_offset) + entry.rel_offset.
//   - materialsystem2.dll @ 0x1800a8441 (CVfx::CreateFromVcs call site):
//       invokes CVfx::ParseResourceFileHeader (0x1800b7510) to extract DATA.
//   - materialsystem2.dll @ 0x1800aaaf0 (CVfxStaticComboData::Decompress):
//       assert string @ 0x1800fbf20; reads 3 LE int32 fields via 0x18009e820
//       (negated_mode, uncompressed_size, compressed_size), dispatches modes 1..7.
//   - materialsystem2.dll @ 0x18009e820: CUtlBuffer::GetInt32 (LE or byte-swapped).
//   - materialsystem2.dll @ 0x1800ff030: embedded ZSTD dict 0 (0x10000 B, mode 3).
//   - materialsystem2.dll @ 0x18010f040: embedded ZSTD dict 1 (0x10000 B, mode 5).
//   - materialsystem2.dll @ 0x18011f050: embedded Z3D2 dict 6 (0xff61 B, id 0xe60c546c).
//   - materialsystem2.dll @ 0x18012efc0: embedded Z3D2 dict 7 (0xff55 B, id 0xc832b0cc).

#include "game/tier0/z3_codec.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>

namespace cs2::materialsystem2::vcs3 {

inline constexpr uint16_t kVcs3HeaderFormatVersion = 0x000c;  // 12 (0x1800b7510 / 0x180084fe0)
inline constexpr uint16_t kVcs3ContainerVersion = 0x0048;     // 72 (0x1800b7510)
inline constexpr uint32_t kVcs3FourCCData = 0x41544144U;      // "DATA"

inline constexpr uint32_t kVcs3ZstdDict0Rva = 0x000ff030U;
inline constexpr size_t kVcs3ZstdDict0Size = 0x00010000U;     // 65,536 B
inline constexpr uint32_t kVcs3ZstdDict1Rva = 0x0010f040U;
inline constexpr size_t kVcs3ZstdDict1Size = 0x00010000U;     // 65,536 B

inline constexpr uint32_t kVcs3Z3Dict6Rva = 0x0011f050U;
inline constexpr size_t kVcs3Z3Dict6Size = 0x0000ff61U;       // 65,377 B
inline constexpr uint32_t kVcs3Z3Dict6Id = 0xe60c546cU;       // 3,859,567,724

inline constexpr uint32_t kVcs3Z3Dict7Rva = 0x0012efc0U;
inline constexpr size_t kVcs3Z3Dict7Size = 0x0000ff55U;       // 65,365 B
inline constexpr uint32_t kVcs3Z3Dict7Id = 0xc832b0ccU;       // 3,358,765,260

// Compression mode after negating the first int32 in CVfxStaticComboData::Decompress
// (materialsystem2.dll @ 0x1800aaaf0: mode = -header_int32).
enum class Vcs3CompressionMode : int32_t {
    Unknown = 0,
    Uncompressed = 1,
    Zstd = 2,
    ZstdDict0 = 3,
    Lz4 = 4,
    ZstdDict1 = 5,
    Z3Dict6 = 6,
    Z3Dict7 = 7
};

enum class Vcs3Status : int32_t {
    Ok = 0,
    InvalidFormat = -1,
    InvalidVersion = -2,
    BlockNotFound = -3,
    TruncatedInput = -4,
    UnsupportedMode = -5,
    MetadataMismatch = -6,     // "Error decompressing static combo data (meta)\n"
    DecompressFailed = -7,     // "Error decompressing static combo data (%i)\n"
    BufferTooSmall = -8,
    MissingCallback = -9
};

struct Vcs3ResourceHeader {
    uint32_t file_size = 0;            // offset 0x00 (*puVar8)
    uint16_t header_version = 0;       // offset 0x04 (must be 0x0c)
    uint16_t vcs_version = 0;          // offset 0x06 (must be 0x48)
    uint32_t block_table_offset = 0;   // offset 0x08 (relative to offset 0x08)
    uint32_t block_count = 0;          // offset 0x0c
};

struct Vcs3ResourceBlock {
    uint32_t fourcc = 0;
    size_t payload_offset = 0;
    uint32_t payload_size = 0;
    std::span<const uint8_t> data{};
};

// Parses the 16-byte VCS3 resource header.
// Provenance: materialsystem2.dll @ 0x1800b7510 (CVfx::ParseResourceFileHeader)
[[nodiscard]] inline Vcs3Status ParseVcs3ResourceHeader(const uint8_t* data, size_t size,
                                                        Vcs3ResourceHeader& out) noexcept {
    if (data == nullptr || size < 16) {
        return Vcs3Status::TruncatedInput;
    }
    const uint16_t hdr_ver = cs2::tier0::z3::detail::ReadU16LE(data + 4);
    if (hdr_ver != kVcs3HeaderFormatVersion) {
        return Vcs3Status::InvalidFormat;
    }
    const uint16_t vcs_ver = cs2::tier0::z3::detail::ReadU16LE(data + 6);
    if (vcs_ver != kVcs3ContainerVersion) {
        return Vcs3Status::InvalidVersion;
    }
    out.file_size = cs2::tier0::z3::detail::ReadU32LE(data);
    out.header_version = hdr_ver;
    out.vcs_version = vcs_ver;
    out.block_table_offset = cs2::tier0::z3::detail::ReadU32LE(data + 8);
    out.block_count = cs2::tier0::z3::detail::ReadU32LE(data + 12);
    return Vcs3Status::Ok;
}

// Finds a resource block by FourCC inside a VCS3 container.
// Provenance: materialsystem2.dll @ 0x180084fe0
[[nodiscard]] inline Vcs3Status FindVcs3BlockByFourCC(const uint8_t* data, size_t size,
                                                      uint32_t target_fourcc,
                                                      Vcs3ResourceBlock& out) noexcept {
    out = Vcs3ResourceBlock{};
    if (data == nullptr || size < 16) {
        return Vcs3Status::TruncatedInput;
    }
    if (cs2::tier0::z3::detail::ReadU16LE(data + 4) != kVcs3HeaderFormatVersion) {
        return Vcs3Status::InvalidFormat;
    }
    const uint32_t rel_dir = cs2::tier0::z3::detail::ReadU32LE(data + 8);
    const uint32_t count = cs2::tier0::z3::detail::ReadU32LE(data + 12);
    if (rel_dir == 0 || count == 0) {
        return Vcs3Status::BlockNotFound;
    }
    if (static_cast<size_t>(rel_dir) > size - 8) {
        return Vcs3Status::TruncatedInput;
    }
    const size_t dir_pos = 8 + static_cast<size_t>(rel_dir);
    constexpr size_t kEntrySize = 12;
    if (count > (size - dir_pos) / kEntrySize) {
        return Vcs3Status::TruncatedInput;
    }

    for (uint32_t i = 0; i < count; ++i) {
        const size_t entry_pos = dir_pos + static_cast<size_t>(i) * kEntrySize;
        const uint32_t fourcc = cs2::tier0::z3::detail::ReadU32LE(data + entry_pos);
        if (fourcc != target_fourcc) {
            continue;
        }
        const uint32_t rel_offset = cs2::tier0::z3::detail::ReadU32LE(data + entry_pos + 4);
        const uint32_t block_size = cs2::tier0::z3::detail::ReadU32LE(data + entry_pos + 8);
        if (rel_offset == 0) {
            if (block_size != 0) {
                return Vcs3Status::TruncatedInput;
            }
            out.fourcc = fourcc;
            out.payload_offset = 0;
            out.payload_size = 0;
            out.data = {};
            return Vcs3Status::Ok;
        }
        const size_t rel_field_pos = entry_pos + 4;
        if (static_cast<size_t>(rel_offset) > size - rel_field_pos) {
            return Vcs3Status::TruncatedInput;
        }
        const size_t start = rel_field_pos + static_cast<size_t>(rel_offset);
        if (static_cast<size_t>(block_size) > size - start) {
            return Vcs3Status::TruncatedInput;
        }
        out.fourcc = fourcc;
        out.payload_offset = start;
        out.payload_size = block_size;
        out.data = std::span<const uint8_t>(data + start, block_size);
        return Vcs3Status::Ok;
    }

    return Vcs3Status::BlockNotFound;
}

// Mirrors CVfx::ParseResourceFileHeader (materialsystem2.dll @ 0x1800b7510):
// validates header_version == 0x0c and vcs_version == 0x48, extracts "DATA" block,
// and optionally outputs header file_size (*param_6).
[[nodiscard]] inline Vcs3Status ParseVcs3DataBlock(const uint8_t* data, size_t size,
                                                   uint32_t* out_file_size,
                                                   std::span<const uint8_t>& out_data) noexcept {
    Vcs3ResourceHeader hdr{};
    const Vcs3Status hs = ParseVcs3ResourceHeader(data, size, hdr);
    if (hs != Vcs3Status::Ok) {
        return hs;
    }
    Vcs3ResourceBlock blk{};
    const Vcs3Status bs = FindVcs3BlockByFourCC(data, size, kVcs3FourCCData, blk);
    if (bs != Vcs3Status::Ok) {
        return bs;
    }
    if (out_file_size != nullptr) {
        *out_file_size = hdr.file_size;
    }
    out_data = blk.data;
    return Vcs3Status::Ok;
}

struct Vcs3StaticComboHeader {
    int32_t raw_mode = 0;          // stored negated on disk (e.g. -6 for Z3Dict6)
    Vcs3CompressionMode mode = Vcs3CompressionMode::Unknown;
    int32_t uncompressed_size = 0;
    int32_t compressed_size = 0;
    std::span<const uint8_t> payload{};
};

// Parses the 12-byte static combo stream header read by CVfxStaticComboData::Decompress
// via 3 calls to FUN_18009e820 (materialsystem2.dll @ 0x1800aaaf0).
[[nodiscard]] inline Vcs3Status ParseVcs3StaticComboHeader(std::span<const uint8_t> src,
                                                           Vcs3StaticComboHeader& out) noexcept {
    out = Vcs3StaticComboHeader{};
    if (src.size() < 12) {
        return Vcs3Status::TruncatedInput;
    }
    const int32_t raw_mode = static_cast<int32_t>(cs2::tier0::z3::detail::ReadU32LE(src.data()));
    const int32_t uncomp = static_cast<int32_t>(cs2::tier0::z3::detail::ReadU32LE(src.data() + 4));
    const int32_t comp = static_cast<int32_t>(cs2::tier0::z3::detail::ReadU32LE(src.data() + 8));
    if (uncomp < 0 || comp < 0) {
        return Vcs3Status::InvalidFormat;
    }
    if (static_cast<size_t>(comp) > src.size() - 12) {
        return Vcs3Status::TruncatedInput;
    }

    const int32_t neg_mode = -raw_mode;
    Vcs3CompressionMode mode = Vcs3CompressionMode::Unknown;
    if (neg_mode >= static_cast<int32_t>(Vcs3CompressionMode::Uncompressed) &&
        neg_mode <= static_cast<int32_t>(Vcs3CompressionMode::Z3Dict7)) {
        mode = static_cast<Vcs3CompressionMode>(neg_mode);
    }

    out.raw_mode = raw_mode;
    out.mode = mode;
    out.uncompressed_size = uncomp;
    out.compressed_size = comp;
    out.payload = src.subspan(12, static_cast<size_t>(comp));
    return Vcs3Status::Ok;
}

// Returns the expected embedded Z3D2 dict ID for modes 6/7 (0 for non-z3 modes).
// Provenance: materialsystem2.dll @ 0x1800aaaf0, 0x18011f050, 0x18012efc0.
[[nodiscard]] constexpr uint32_t GetExpectedVcs3Z3DictId(Vcs3CompressionMode mode) noexcept {
    switch (mode) {
        case Vcs3CompressionMode::Z3Dict6: return kVcs3Z3Dict6Id;
        case Vcs3CompressionMode::Z3Dict7: return kVcs3Z3Dict7Id;
        default: return 0U;
    }
}

// Performs the exact pre-decompression metadata check in CVfxStaticComboData::Decompress
// for z3 modes 6 and 7 (materialsystem2.dll @ 0x1800aaaf0):
//   V_z3_get_frame_content_size(payload) == uncompressed_size
//   V_z3_get_dict_id_from_frame(payload) == expected_dict_id
[[nodiscard]] inline Vcs3Status ValidateVcs3Z3ComboMetadata(const Vcs3StaticComboHeader& hdr,
                                                            uint32_t expected_dict_id) noexcept {
    if (hdr.mode != Vcs3CompressionMode::Z3Dict6 &&
        hdr.mode != Vcs3CompressionMode::Z3Dict7) {
        return Vcs3Status::UnsupportedMode;
    }
    cs2::tier0::z3::Z3FrameHeader fh{};
    if (!cs2::tier0::z3::ParseZ3FrameHeader(hdr.payload.data(), hdr.payload.size(), fh)) {
        return Vcs3Status::MetadataMismatch;
    }
    if (fh.content_size != static_cast<uint64_t>(hdr.uncompressed_size)) {
        return Vcs3Status::MetadataMismatch;
    }
    if (!fh.has_dict_id || fh.dict_id != expected_dict_id) {
        return Vcs3Status::MetadataMismatch;
    }
    return Vcs3Status::Ok;
}

// Host bridge callbacks mirroring the exact V_z3_* import sequence in
// CVfxStaticComboData::Decompress (materialsystem2.dll @ 0x1800aaaf0).
struct Vcs3Z3DispatchCallbacks {
    void* (*get_thread_dctx)() = nullptr;
    size_t (*decompress_using_ddict)(void* dctx, void* dst, size_t dst_cap,
                                     const void* src, size_t src_size,
                                     const void* ddict) = nullptr;
    const void* ddict6 = nullptr;
    const void* ddict7 = nullptr;
    uint32_t dict6_id = kVcs3Z3Dict6Id;
    uint32_t dict7_id = kVcs3Z3Dict7Id;
};

// Executes the verified z3 static combo decompression call sequence from
// materialsystem2.dll @ 0x1800aaaf0 (cases 6 and 7).
[[nodiscard]] inline Vcs3Status DecompressVcs3Z3StaticCombo(const Vcs3StaticComboHeader& hdr,
                                                            std::span<uint8_t> dst,
                                                            const Vcs3Z3DispatchCallbacks& cb,
                                                            size_t& out_written) noexcept {
    out_written = 0;
    const void* ddict = nullptr;
    uint32_t expected_dict_id = 0;
    if (hdr.mode == Vcs3CompressionMode::Z3Dict6) {
        ddict = cb.ddict6;
        expected_dict_id = cb.dict6_id;
    } else if (hdr.mode == Vcs3CompressionMode::Z3Dict7) {
        ddict = cb.ddict7;
        expected_dict_id = cb.dict7_id;
    } else {
        return Vcs3Status::UnsupportedMode;
    }

    const Vcs3Status ms = ValidateVcs3Z3ComboMetadata(hdr, expected_dict_id);
    if (ms != Vcs3Status::Ok) {
        return ms;
    }
    if (dst.size() < static_cast<size_t>(hdr.uncompressed_size)) {
        return Vcs3Status::BufferTooSmall;
    }
    if (cb.get_thread_dctx == nullptr || cb.decompress_using_ddict == nullptr) {
        return Vcs3Status::MissingCallback;
    }

    void* const dctx = cb.get_thread_dctx();
    const size_t result = cb.decompress_using_ddict(
        dctx, dst.data(), static_cast<size_t>(hdr.uncompressed_size),
        hdr.payload.data(), hdr.payload.size(), ddict);
    if (result != static_cast<size_t>(hdr.uncompressed_size)) {
        return Vcs3Status::DecompressFailed;
    }
    out_written = result;
    return Vcs3Status::Ok;
}

// Handles Vcs3CompressionMode::Uncompressed (mode 1) directly.
[[nodiscard]] inline Vcs3Status DecompressVcs3UncompressedCombo(const Vcs3StaticComboHeader& hdr,
                                                                std::span<uint8_t> dst,
                                                                size_t& out_written) noexcept {
    out_written = 0;
    if (hdr.mode != Vcs3CompressionMode::Uncompressed) {
        return Vcs3Status::UnsupportedMode;
    }
    if (static_cast<size_t>(hdr.compressed_size) > dst.size()) {
        return Vcs3Status::BufferTooSmall;
    }
    if (hdr.compressed_size > 0) {
        std::memcpy(dst.data(), hdr.payload.data(), static_cast<size_t>(hdr.compressed_size));
    }
    out_written = static_cast<size_t>(hdr.compressed_size);
    return Vcs3Status::Ok;
}

// Clean-room convenience helper that validates VCS3 z3 combo metadata (modes 6/7)
// and dispatches directly into cs2::tier0::z3::DecompressZ3Frame.
[[nodiscard]] inline Vcs3Status DecompressVcs3Z3ComboCleanRoom(const Vcs3StaticComboHeader& hdr,
                                                               std::span<uint8_t> dst,
                                                               size_t& out_written) noexcept {
    out_written = 0;
    const uint32_t expected_dict_id = GetExpectedVcs3Z3DictId(hdr.mode);
    if (expected_dict_id == 0U) {
        return Vcs3Status::UnsupportedMode;
    }
    const Vcs3Status ms = ValidateVcs3Z3ComboMetadata(hdr, expected_dict_id);
    if (ms != Vcs3Status::Ok) {
        return ms;
    }
    if (dst.size() < static_cast<size_t>(hdr.uncompressed_size)) {
        return Vcs3Status::BufferTooSmall;
    }
    size_t written = 0;
    const auto st = cs2::tier0::z3::DecompressZ3Frame(
        hdr.payload, dst.first(static_cast<size_t>(hdr.uncompressed_size)), written);
    if (st != cs2::tier0::z3::Z3DecodeStatus::Ok ||
        written != static_cast<size_t>(hdr.uncompressed_size)) {
        return Vcs3Status::DecompressFailed;
    }
    out_written = written;
    return Vcs3Status::Ok;
}

} // namespace cs2::materialsystem2::vcs3
