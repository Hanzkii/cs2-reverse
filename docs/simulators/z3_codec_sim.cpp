/**
 * z3_codec_sim.cpp - Pure C++20 Reference Simulator
 * Source 2 (CS2 Build 27459479) tier0.dll z3 v0.9.0 Codec, Z3D1/Z3D2 Dictionary & VCS3 Simulator
 *
 * Exercises the clean-room APIs in ../../game/tier0/z3_codec.hpp:
 *   1. ParseZ3FrameHeader       - no-dict + checksum flag, and dict-ID with > 1 MiB varint skip
 *   2. ParseZ3Dictionary        - zero-copy Z3D2 container parsing & validation
 *      FindVcs3DataBlock        - Source 2 VCS3 header validation & FourCC "DATA" lookup
 *   3. ParseZ3MultiStreamHeader - multi-stream zigzag delta header splitting
 *      UnpackZ3Command          - command byte unpacking (inline / extra length flags)
 *      ExpandZ3Commands         - backward in-place expansion of literal/match lengths
 *   4. ParseZ3BlockHeader       - raw & compressed block header decoding
 *      DecompressZ3RawFrame     - multi-block raw z3 frame decode with checksum trailer
 *
 * Compilation (MSVC x64):
 *   cl.exe /O2 /std:c++20 /EHsc /W4 /WX docs/simulators/z3_codec_sim.cpp
 */

#include "../../game/tier0/z3_codec.hpp"

#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <iomanip>
#include <iostream>
#include <span>
#include <string>
#include <vector>

namespace {

using namespace cs2::tier0::z3;

void AppendU16LE(std::vector<uint8_t>& buf, uint16_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffU));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffU));
}

void AppendU32LE(std::vector<uint8_t>& buf, uint32_t v) {
    buf.push_back(static_cast<uint8_t>(v & 0xffU));
    buf.push_back(static_cast<uint8_t>((v >> 8) & 0xffU));
    buf.push_back(static_cast<uint8_t>((v >> 16) & 0xffU));
    buf.push_back(static_cast<uint8_t>((v >> 24) & 0xffU));
}

void AppendULEB128(std::vector<uint8_t>& buf, uint64_t v) {
    do {
        uint8_t b = static_cast<uint8_t>(v & 0x7fU);
        v >>= 7U;
        if (v != 0U) {
            b |= 0x80U;
        }
        buf.push_back(b);
    } while (v != 0U);
}

class BitWriter {
public:
    void WriteBits(uint32_t value, uint32_t count) {
        for (uint32_t i = 0; i < count; ++i) {
            const size_t byte_idx = bit_pos_ >> 3U;
            const uint32_t bit_idx = static_cast<uint32_t>(bit_pos_ & 7ULL);
            if (byte_idx >= bytes_.size()) {
                bytes_.push_back(0);
            }
            if (((value >> i) & 1U) != 0U) {
                bytes_[byte_idx] |= static_cast<uint8_t>(1U << bit_idx);
            }
            ++bit_pos_;
        }
    }

    void AlignToByte() {
        const uint32_t rem = static_cast<uint32_t>(bit_pos_ & 7ULL);
        if (rem != 0U) {
            WriteBits(0U, 8U - rem);
        }
    }

    std::vector<uint8_t>& Bytes() noexcept { return bytes_; }
    size_t BitCount() const noexcept { return bit_pos_; }

private:
    std::vector<uint8_t> bytes_;
    size_t bit_pos_ = 0;
};

void PrintHexBanner(const char* title) {
    std::cout << "\n=== " << title << " ===\n";
}

void DemoFrameHeaders() {
    PrintHexBanner("1. Frame Header Parsing (ParseZ3FrameHeader)");

    // Case A: No dict ID, checksum flag set (0x20), preset dict index 2 (0x80)
    std::vector<uint8_t> frame_a;
    frame_a.push_back(static_cast<uint8_t>(0x80U | kZ3FrameFlagHasChecksum | kZ3FrameMagicNibble));
    AppendULEB128(frame_a, 1024ULL);

    Z3FrameHeader hdr_a{};
    const bool ok_a = ParseZ3FrameHeader(frame_a.data(), frame_a.size(), hdr_a);
    assert(ok_a);
    assert(!hdr_a.has_dict_id);
    assert(hdr_a.has_checksum);
    assert(hdr_a.preset_dict_idx == 2U);
    assert(hdr_a.content_size == 1024ULL);

    std::cout << "[A] No-Dict + Checksum: flags=0x" << std::hex << static_cast<unsigned>(hdr_a.flags)
              << std::dec << " has_dict=" << hdr_a.has_dict_id
              << " has_checksum=" << hdr_a.has_checksum
              << " preset_idx=" << static_cast<unsigned>(hdr_a.preset_dict_idx)
              << " content_size=" << hdr_a.content_size
              << " header_size=" << hdr_a.header_size << " B\n";

    // Case B: Explicit dict ID with content_size > 1 MiB (triggers extra window varint)
    constexpr uint64_t kLargeContent = 0x120000ULL;
    constexpr uint64_t kExtraWindow = 0x200000ULL;
    constexpr uint32_t kDictId = 0xe60c546cU; // matches materialsystem2.dll embedded Z3D2 dict

    std::vector<uint8_t> frame_b;
    frame_b.push_back(static_cast<uint8_t>(kZ3FrameFlagHasDictId | kZ3FrameMagicNibble));
    AppendULEB128(frame_b, kLargeContent);
    AppendULEB128(frame_b, kExtraWindow);
    AppendU32LE(frame_b, kDictId);

    Z3FrameHeader hdr_b{};
    const bool ok_b = ParseZ3FrameHeader(frame_b.data(), frame_b.size(), hdr_b);
    assert(ok_b);
    assert(hdr_b.has_dict_id);
    assert(!hdr_b.has_checksum);
    assert(hdr_b.content_size == kLargeContent);
    assert(hdr_b.extra_window_varint == kExtraWindow);
    assert(hdr_b.dict_id == kDictId);

    std::cout << "[B] Dict-ID (>1 MiB):   flags=0x" << std::hex << static_cast<unsigned>(hdr_b.flags)
              << std::dec << " content_size=" << hdr_b.content_size
              << " extra_window_varint=" << hdr_b.extra_window_varint
              << " dict_id=0x" << std::hex << hdr_b.dict_id << std::dec
              << " header_size=" << hdr_b.header_size << " B\n";
}

void DemoDictionaryAndVcs3() {
    PrintHexBanner("2. Z3D2 Dictionary & VCS3 DATA Block (ParseZ3Dictionary / FindVcs3DataBlock)");

    // Build synthetic Z3D2 container
    constexpr uint32_t kDictId = 0xe60c546cU;
    constexpr uint32_t kDictContentLen = 64U; // 4-byte aligned
    std::vector<uint8_t> dict_buf;
    dict_buf.reserve(8 + kZ3DictBodyHeaderBytes + kDictContentLen);

    AppendU32LE(dict_buf, kZ3DictMagicZ3D2);
    AppendU32LE(dict_buf, kDictId);

    // 17-entry table: enable entries 0 and 3, fill data bytes deterministically
    for (size_t i = 0; i < kZ3DictTableEntryCount; ++i) {
        const uint8_t enabled = (i == 0 || i == 3) ? 1U : 0U;
        dict_buf.push_back(enabled);
        for (size_t j = 0; j < 256; ++j) {
            dict_buf.push_back(enabled ? static_cast<uint8_t>((i * 31U + j) & 0xffU) : 0U);
        }
    }

    AppendU32LE(dict_buf, kDictContentLen);
    for (uint32_t i = 0; i < kDictContentLen; ++i) {
        dict_buf.push_back(static_cast<uint8_t>(0x41U + (i % 26U)));
    }

    Z3DictionaryView dict_view{};
    const bool dict_ok = ParseZ3Dictionary(dict_buf.data(), dict_buf.size(), dict_view);
    assert(dict_ok);
    assert(dict_view.magic == kZ3DictMagicZ3D2);
    assert(dict_view.dict_id == kDictId);
    assert(dict_view.header_size == 8);
    assert(dict_view.table.size() == kZ3DictTableBytes);
    assert(dict_view.content.size() == kDictContentLen);

    std::cout << "Z3D2 parsed: magic=0x" << std::hex << dict_view.magic
              << " dict_id=0x" << dict_view.dict_id << std::dec
              << " header=" << dict_view.header_size << " B"
              << " table=" << dict_view.table.size() << " B"
              << " content=" << dict_view.content.size() << " B\n";

    // Wrap a synthetic payload inside a VCS3 container with FourCC "DATA"
    const std::string data_payload = "VCS3_SYNTHETIC_Z3_DATA_PAYLOAD";
    std::vector<uint8_t> vcs3;
    AppendU32LE(vcs3, 0x33534356U);             // "VCS3" placeholder at offset 0
    AppendU16LE(vcs3, kVcs3HeaderVersion);      // offset 4: 0x000c
    AppendU16LE(vcs3, kVcs3HeaderFlagsOrSize);  // offset 6: 0x0048
    AppendU32LE(vcs3, 8U);                      // offset 8: block_offset (rel to offset 8 -> dir @ 16)
    AppendU32LE(vcs3, 1U);                      // offset 12: block_count = 1
    // Directory entry @ offset 16 (12 bytes):
    AppendU32LE(vcs3, kVcs3FourCCData);         // offset 16: "DATA"
    AppendU32LE(vcs3, 8U);                      // offset 20: rel_offset from offset 20 -> payload @ 28
    AppendU32LE(vcs3, static_cast<uint32_t>(data_payload.size())); // offset 24: block_size
    // Payload @ offset 28:
    vcs3.insert(vcs3.end(), data_payload.begin(), data_payload.end());

    std::span<const uint8_t> found_data{};
    const bool vcs3_ok = FindVcs3DataBlock(vcs3.data(), vcs3.size(), found_data);
    assert(vcs3_ok);
    assert(found_data.size() == data_payload.size());
    assert(std::memcmp(found_data.data(), data_payload.data(), data_payload.size()) == 0);

    std::cout << "VCS3 DATA block located: size=" << found_data.size()
              << " B payload=\"" << std::string(reinterpret_cast<const char*>(found_data.data()), found_data.size())
              << "\"\n";
}

void DemoMultiStreamAndCommands() {
    PrintHexBanner("3. Multi-Stream Split & Command Expansion");

    // Encode a 4-stream implicit-total-size header with 4-bit zigzag deltas
    constexpr uint32_t kStreamCount = 4U;
    constexpr uint32_t kDeltaBits = 4U;
    constexpr uint32_t kPayloadBytes = 24U; // avg = 6 bytes per stream

    BitWriter bw;
    bw.WriteBits(kStreamCount - 1U, 3U); // max_streams <= 8 => 3-bit count field
    bw.WriteBits(kDeltaBits, 4U);
    bw.WriteBits(4U, kDeltaBits);        // +2 => 0..8  (size 8)
    bw.WriteBits(1U, kDeltaBits);        // -1 => 8..13 (size 5)
    bw.WriteBits(2U, kDeltaBits);        // +1 => 13..20 (size 7), tail 20..24 (size 4)
    bw.AlignToByte();

    const uint32_t header_bytes = static_cast<uint32_t>(bw.Bytes().size());
    for (uint32_t i = 0; i < kPayloadBytes; ++i) {
        bw.Bytes().push_back(static_cast<uint8_t>(i));
    }

    uint64_t bit_pos = 0;
    Z3MultiStreamLayout layout{};
    const bool ms_ok = ParseZ3MultiStreamHeader(
        bw.Bytes().data(),
        static_cast<uint32_t>(bw.Bytes().size()),
        bit_pos,
        8U,
        1,
        8,
        true,
        layout);
    assert(ms_ok);
    assert(layout.stream_count == kStreamCount);
    assert(layout.offsets[0] == header_bytes);
    assert(layout.offsets[1] == header_bytes + 8U);
    assert(layout.offsets[2] == header_bytes + 13U);
    assert(layout.offsets[3] == header_bytes + 20U);
    assert(layout.offsets[4] == header_bytes + 24U);

    std::cout << "Multi-stream layout: count=" << layout.stream_count
              << " header_bytes=" << header_bytes
              << " total_end=" << layout.total_end_offset << "\n  boundaries:";
    for (uint32_t i = 0; i <= layout.stream_count; ++i) {
        std::cout << " [" << i << "]=" << layout.offsets[i];
    }
    std::cout << "\n";

    // Unpack & expand 4 command bytes
    const std::array<uint8_t, 4> cmds = {
        static_cast<uint8_t>(1U * 12U + 2U),  // ll=1 (inline), ml=2 (inline => 5)
        static_cast<uint8_t>(3U * 12U + 0U),  // ll=3 (extra),  ml=0 (inline => 3)
        static_cast<uint8_t>(0U * 12U + 11U), // ll=0 (inline), ml=11 (extra)
        static_cast<uint8_t>(3U * 12U + 11U), // ll=3 (extra),  ml=11 (extra)
    };
    std::array<uint32_t, 4> lit_lens = {17U, 42U, 0U, 0U};
    std::array<uint32_t, 4> match_lens = {29U, 64U, 0U, 0U};

    const bool exp_ok = ExpandZ3Commands(cmds, lit_lens, 2U, match_lens, 2U);
    assert(exp_ok);
    assert(lit_lens[0] == 1U && match_lens[0] == 5U);
    assert(lit_lens[1] == 17U && match_lens[1] == 3U);
    assert(lit_lens[2] == 0U && match_lens[2] == 29U);
    assert(lit_lens[3] == 42U && match_lens[3] == 64U);

    std::cout << "Command tokens & expanded lengths:\n";
    for (size_t i = 0; i < cmds.size(); ++i) {
        const Z3CommandToken tok = UnpackZ3Command(cmds[i]);
        std::cout << "  cmd[" << i << "]=" << std::setw(2) << static_cast<unsigned>(cmds[i])
                  << " (extra_ll=" << tok.has_extra_ll
                  << ", extra_ml=" << tok.has_extra_ml << ")"
                  << " -> lit_len=" << std::setw(2) << lit_lens[i]
                  << ", match_len=" << std::setw(2) << match_lens[i] << "\n";
    }
}

void DemoRawFrameDecode() {
    PrintHexBanner("4. Block Header & Raw Frame Decode (ParseZ3BlockHeader / DecompressZ3RawFrame)");

    // Build a 2-block raw frame with trailing 4-byte checksum
    const std::string payload = "CS2_Z3_V090_RAW_MULTI_BLOCK_TEST_PAYLOAD";
    assert(payload.size() == 40U);

    std::vector<uint8_t> raw_frame;
    raw_frame.push_back(static_cast<uint8_t>(kZ3FrameFlagHasChecksum | kZ3FrameMagicNibble));
    AppendULEB128(raw_frame, payload.size());

    // Block 0: non-last raw (16 bytes)
    constexpr size_t kFirstBlockLen = 16U;
    raw_frame.push_back(0x00U);
    AppendULEB128(raw_frame, kFirstBlockLen);
    raw_frame.insert(raw_frame.end(), payload.begin(), payload.begin() + kFirstBlockLen);

    // Block 1: last raw (24 bytes)
    raw_frame.push_back(kZ3BlockFlagIsLast);
    raw_frame.insert(raw_frame.end(), payload.begin() + kFirstBlockLen, payload.end());

    // 4-byte LE checksum trailer (low 32-bit XXH3-64 placeholder)
    AppendU32LE(raw_frame, 0xDEADBEEFU);

    // Inspect block 0 header directly
    Z3BlockHeader blk0{};
    const bool blk0_ok = ParseZ3BlockHeader(raw_frame.data() + 2, raw_frame.size() - 2, payload.size(), blk0);
    assert(blk0_ok);
    assert(!blk0.is_last && !blk0.is_compressed && blk0.uncompressed_size == kFirstBlockLen);
    std::cout << "Block 0 header: is_last=" << blk0.is_last
              << " is_compressed=" << blk0.is_compressed
              << " uncomp_size=" << blk0.uncompressed_size
              << " header_size=" << blk0.header_size << " B\n";

    // Decode entire raw frame
    std::vector<uint8_t> decoded(payload.size());
    size_t written = 0;
    const Z3DecodeStatus st = DecompressZ3RawFrame(raw_frame, decoded, written);
    assert(st == Z3DecodeStatus::Ok);
    assert(written == payload.size());
    assert(std::memcmp(decoded.data(), payload.data(), payload.size()) == 0);

    std::cout << "Decoded raw frame: status=" << static_cast<int32_t>(st)
              << " wire_size=" << raw_frame.size() << " B"
              << " out_written=" << written << " B"
              << " payload=\"" << std::string(reinterpret_cast<const char*>(decoded.data()), written)
              << "\"\n";
}

} // namespace

int main() {
    std::cout << "CS2 z3 Codec Simulator — version " << kZ3VersionString
              << " (" << kZ3VersionNumber << "), max_block=" << kZ3MaxBlockSize
              << " B, repeat_offsets={"
              << kZ3InitialRepeatOffsets[0] << ", "
              << kZ3InitialRepeatOffsets[1] << ", "
              << kZ3InitialRepeatOffsets[2] << ", "
              << kZ3InitialRepeatOffsets[3] << "}\n";

    DemoFrameHeaders();
    DemoDictionaryAndVcs3();
    DemoMultiStreamAndCommands();
    DemoRawFrameDecode();

    std::cout << "\nAll z3_codec_sim assertions PASSED.\n";
    return 0;
}
