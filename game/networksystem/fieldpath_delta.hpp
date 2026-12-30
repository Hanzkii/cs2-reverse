#pragma once

// ============================================================================
// Source 2 FieldPath & PacketEntities Delta Unpacker (Clean-Room C++20)
// ============================================================================
// Binary provenance (versions/archive/2026-12-16_27459479/networksystem.dll,
// ImageBase 0x180000000):
//   - FieldPathOp name table (stride 16 bytes):       networksystem.dll @ 0x18026d420
//   - FieldPathOp zero-init + 24 explicit weights:    networksystem.dll @ 0x1801d0160..0x1801d0340
//   - Huffman weight clamp (<= 0 -> 1):               networksystem.dll @ 0x1801d0163
//   - Huffman min-heap tie-breaker:                   networksystem.dll @ 0x1801d2377
//   - Huffman LSB-first code assignment (0=L, 1=R):   networksystem.dll @ 0x1801d2180
//   - UBitVar (6-bit header + 0/4/8/28 extra bits):   engine2.dll       @ 0x180401400
//   - ReadVarInt32 / WriteVarInt32:                   networksystem.dll @ 0x1801bf770 / 0x1801c0760
//
// Standalone header with zero third-party dependencies.
// ============================================================================

#include <algorithm>
#include <array>
#include <cassert>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace cs2::networksystem::fieldpath {

// ============================================================================
// 1. LSB-First Bitstream Writer & Reader
// ============================================================================

class BitWriter {
public:
    BitWriter() = default;

    explicit BitWriter(size_t reserveBytes) {
        m_Buffer.reserve(reserveBytes);
    }

    void WriteBit(bool bit) {
        const size_t byteIndex = m_BitPosition / 8;
        const size_t bitOffset = m_BitPosition % 8;
        if (byteIndex >= m_Buffer.size()) {
            m_Buffer.push_back(0);
        }
        if (bit) {
            m_Buffer[byteIndex] |= static_cast<uint8_t>(1u << bitOffset);
        } else {
            m_Buffer[byteIndex] &= static_cast<uint8_t>(~(1u << bitOffset));
        }
        ++m_BitPosition;
    }

    void WriteUBits(uint32_t value, size_t numBits) {
        assert(numBits <= 32);
        for (size_t i = 0; i < numBits; ++i) {
            WriteBit((value & (1u << i)) != 0);
        }
    }

    void WriteBits(uint64_t value, size_t numBits) {
        assert(numBits <= 64);
        for (size_t i = 0; i < numBits; ++i) {
            WriteBit((value & (1ULL << i)) != 0);
        }
    }

    void WriteVarUInt32(uint32_t val) {
        while (val >= 0x80u) {
            WriteUBits((val & 0x7Fu) | 0x80u, 8);
            val >>= 7;
        }
        WriteUBits(val, 8);
    }

    void WriteVarInt32(int32_t val) {
        // ZigZag transform followed by unsigned LEB128
        const uint32_t uval = static_cast<uint32_t>(val);
        const uint32_t encoded = (uval << 1) ^ static_cast<uint32_t>(val >> 31);
        WriteVarUInt32(encoded);
    }

    void WriteUBitVar(uint32_t val) {
        if (val < 16u) {
            WriteUBits(val, 6);
        } else if (val < 256u) {
            WriteUBits((val & 0x0Fu) | 0x10u, 6);
            WriteUBits(val >> 4, 4);
        } else if (val < 4096u) {
            WriteUBits((val & 0x0Fu) | 0x20u, 6);
            WriteUBits(val >> 4, 8);
        } else {
            WriteUBits((val & 0x0Fu) | 0x30u, 6);
            WriteUBits(val >> 4, 28);
        }
    }

    void WriteUBitVarFP(uint32_t val) {
        if (val < (1u << 2)) {
            WriteBit(true);
            WriteUBits(val, 2);
        } else if (val < (1u << 4)) {
            WriteBit(false);
            WriteBit(true);
            WriteUBits(val, 4);
        } else if (val < (1u << 10)) {
            WriteBit(false);
            WriteBit(false);
            WriteBit(true);
            WriteUBits(val, 10);
        } else if (val < (1u << 17)) {
            WriteBit(false);
            WriteBit(false);
            WriteBit(false);
            WriteBit(true);
            WriteUBits(val, 17);
        } else {
            WriteBit(false);
            WriteBit(false);
            WriteBit(false);
            WriteBit(false);
            WriteUBits(val & 0x7FFFFFFFu, 31);
        }
    }

    [[nodiscard]] size_t GetBitPosition() const noexcept { return m_BitPosition; }
    [[nodiscard]] size_t GetByteSize() const noexcept { return (m_BitPosition + 7) / 8; }
    [[nodiscard]] const std::vector<uint8_t>& GetData() const noexcept { return m_Buffer; }

private:
    std::vector<uint8_t> m_Buffer;
    size_t m_BitPosition{0};
};

class BitReader {
public:
    BitReader(const uint8_t* data, size_t numBits) noexcept
        : m_Data(data), m_TotalBits(numBits) {}

    explicit BitReader(const BitWriter& writer) noexcept
        : m_Data(writer.GetData().data()), m_TotalBits(writer.GetBitPosition()) {}

    bool ReadBit() noexcept {
        if (m_BitPosition >= m_TotalBits) {
            m_Overflow = true;
            return false;
        }
        const size_t byteIndex = m_BitPosition / 8;
        const size_t bitOffset = m_BitPosition % 8;
        ++m_BitPosition;
        return (m_Data[byteIndex] & (1u << bitOffset)) != 0;
    }

    uint32_t ReadUBits(size_t numBits) noexcept {
        assert(numBits <= 32);
        uint32_t value = 0;
        for (size_t i = 0; i < numBits; ++i) {
            if (ReadBit()) {
                value |= (1u << i);
            }
        }
        return value;
    }

    uint64_t ReadBits(size_t numBits) noexcept {
        assert(numBits <= 64);
        uint64_t value = 0;
        for (size_t i = 0; i < numBits; ++i) {
            if (ReadBit()) {
                value |= (1ULL << i);
            }
        }
        return value;
    }

    uint32_t ReadVarUInt32() noexcept {
        uint32_t result = 0;
        size_t shift = 0;
        while (shift < 35) {
            const uint32_t byteVal = ReadUBits(8);
            result |= (byteVal & 0x7Fu) << shift;
            if ((byteVal & 0x80u) == 0) {
                return result;
            }
            shift += 7;
        }
        m_Overflow = true;
        return result;
    }

    int32_t ReadVarInt32() noexcept {
        const uint32_t raw = ReadVarUInt32();
        const uint32_t signMask = 0u - (raw & 1u);
        return static_cast<int32_t>((raw >> 1) ^ signMask);
    }

    uint32_t ReadUBitVar() noexcept {
        const uint32_t ret = ReadUBits(6);
        const uint32_t selector = (ret >> 4) & 3u;
        if (selector == 0) {
            return ret;
        }
        const size_t extraBits = (selector == 1) ? 4u : ((selector == 2) ? 8u : 28u);
        return (ReadUBits(extraBits) << 4) | (ret & 0x0Fu);
    }

    uint32_t ReadUBitVarFP() noexcept {
        if (ReadBit()) return ReadUBits(2);
        if (ReadBit()) return ReadUBits(4);
        if (ReadBit()) return ReadUBits(10);
        if (ReadBit()) return ReadUBits(17);
        return ReadUBits(31);
    }

    [[nodiscard]] size_t GetBitPosition() const noexcept { return m_BitPosition; }
    [[nodiscard]] size_t GetTotalBits() const noexcept { return m_TotalBits; }
    [[nodiscard]] size_t GetRemainingBits() const noexcept {
        return (m_BitPosition < m_TotalBits) ? (m_TotalBits - m_BitPosition) : 0;
    }
    [[nodiscard]] bool HasOverflowed() const noexcept { return m_Overflow; }

    void Seek(size_t bitPos) noexcept {
        m_BitPosition = std::min(bitPos, m_TotalBits);
        if (bitPos <= m_TotalBits) {
            m_Overflow = false;
        }
    }

private:
    const uint8_t* m_Data{nullptr};
    size_t m_TotalBits{0};
    size_t m_BitPosition{0};
    bool m_Overflow{false};
};

// ============================================================================
// 2. FieldPath Cursor (6-Slot Fixed Array)
// ============================================================================

struct FieldPath {
    static constexpr size_t kMaxDepth = 6;

    std::array<int32_t, kMaxDepth> path{-1, 0, 0, 0, 0, 0};
    int32_t last{0};
    bool done{false};

    constexpr void Reset() noexcept {
        path = {-1, 0, 0, 0, 0, 0};
        last = 0;
        done = false;
    }

    constexpr bool Push(int32_t value) noexcept {
        if (last < 0 || static_cast<size_t>(last + 1) >= kMaxDepth) {
            return false;
        }
        ++last;
        path[static_cast<size_t>(last)] = value;
        return true;
    }

    constexpr void Pop(int32_t count = 1) noexcept {
        if (count <= 0) return;
        const int32_t newLast = std::max(0, last - count);
        for (int32_t i = newLast + 1; i <= last; ++i) {
            path[static_cast<size_t>(i)] = 0;
        }
        last = newLast;
    }

    constexpr void PopAllButOne() noexcept {
        Pop(last);
    }

    [[nodiscard]] constexpr int32_t& Back() noexcept {
        return path[static_cast<size_t>(last)];
    }

    [[nodiscard]] constexpr int32_t Back() const noexcept {
        return path[static_cast<size_t>(last)];
    }

    [[nodiscard]] constexpr size_t Depth() const noexcept {
        return static_cast<size_t>(last + 1);
    }

    [[nodiscard]] constexpr bool operator==(const FieldPath& other) const noexcept {
        if (last != other.last) return false;
        for (int32_t i = 0; i <= last; ++i) {
            if (path[static_cast<size_t>(i)] != other.path[static_cast<size_t>(i)]) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] std::string ToString() const {
        std::ostringstream ss;
        for (int32_t i = 0; i <= last; ++i) {
            if (i > 0) ss << '/';
            ss << path[static_cast<size_t>(i)];
        }
        return ss.str();
    }
};

// ============================================================================
// 3. Exact 40-Operation FieldPath Op Table (Build 2026-12-16_27459479)
// ============================================================================

inline constexpr size_t kFieldPathOpCount = 40;

enum class FieldPathOp : uint8_t {
    PlusOne                                = 0,
    PlusTwo                                = 1,
    PlusThree                              = 2,
    PlusFour                               = 3,
    PlusN                                  = 4,
    PushOneLeftDeltaZeroRightZero          = 5,
    PushOneLeftDeltaZeroRightNonZero       = 6,
    PushOneLeftDeltaOneRightZero           = 7,
    PushOneLeftDeltaOneRightNonZero        = 8,
    PushOneLeftDeltaNRightZero             = 9,
    PushOneLeftDeltaNRightNonZero          = 10,
    PushOneLeftDeltaNRightNonZeroPack6Bits = 11,
    PushOneLeftDeltaNRightNonZeroPack8Bits = 12,
    PushTwoLeftDeltaZero                   = 13,
    PushTwoPack5LeftDeltaZero              = 14,
    PushThreeLeftDeltaZero                 = 15,
    PushThreePack5LeftDeltaZero            = 16,
    PushTwoLeftDeltaOne                    = 17,
    PushTwoPack5LeftDeltaOne               = 18,
    PushThreeLeftDeltaOne                  = 19,
    PushThreePack5LeftDeltaOne             = 20,
    PushTwoLeftDeltaN                      = 21,
    PushTwoPack5LeftDeltaN                 = 22,
    PushThreeLeftDeltaN                    = 23,
    PushThreePack5LeftDeltaN               = 24,
    PushN                                  = 25,
    PushNAndNonTopographical               = 26,
    PopOnePlusOne                          = 27,
    PopOnePlusN                            = 28,
    PopAllButOnePlusOne                    = 29,
    PopAllButOnePlusN                      = 30,
    PopAllButOnePlusNPack3Bits             = 31,
    PopAllButOnePlusNPack6Bits             = 32,
    PopNPlusOne                            = 33,
    PopNPlusN                              = 34,
    PopNAndNonTopographical                = 35,
    NonTopoComplex                         = 36,
    NonTopoPenultimatePluseOne             = 37,
    NonTopoComplexPack4Bits                = 38,
    FieldPathEncodeFinish                  = 39
};

struct FieldPathOpInfo {
    FieldPathOp op;
    const char* name;
    int32_t weight; // Effective Huffman weight (>= 1; networksystem.dll @ 0x1801d01a4..0x1801d0340)
};

// Verified verbatim against versions/archive/2026-12-16_27459479/networksystem.dll
// Names: .data @ 0x18026d420 (stride 16 bytes)
// Weights: .text @ 0x1801d01a4..0x1801d0340 (0-initialized, 24 explicit immediates, clamped <=0 -> 1)
inline constexpr std::array<FieldPathOpInfo, kFieldPathOpCount> kFieldPathOpTable = {{
    {FieldPathOp::PlusOne,                                "PlusOne",                                36271},
    {FieldPathOp::PlusTwo,                                "PlusTwo",                                10334},
    {FieldPathOp::PlusThree,                              "PlusThree",                               1375},
    {FieldPathOp::PlusFour,                               "PlusFour",                                 646},
    {FieldPathOp::PlusN,                                  "PlusN",                                   4128},
    {FieldPathOp::PushOneLeftDeltaZeroRightZero,          "PushOneLeftDeltaZeroRightZero",             35},
    {FieldPathOp::PushOneLeftDeltaZeroRightNonZero,       "PushOneLeftDeltaZeroRightNonZero",           3},
    {FieldPathOp::PushOneLeftDeltaOneRightZero,           "PushOneLeftDeltaOneRightZero",             521},
    {FieldPathOp::PushOneLeftDeltaOneRightNonZero,        "PushOneLeftDeltaOneRightNonZero",         2942},
    {FieldPathOp::PushOneLeftDeltaNRightZero,             "PushOneLeftDeltaNRightZero",               560},
    {FieldPathOp::PushOneLeftDeltaNRightNonZero,          "PushOneLeftDeltaNRightNonZero",            471},
    {FieldPathOp::PushOneLeftDeltaNRightNonZeroPack6Bits, "PushOneLeftDeltaNRightNonZeroPack6Bits", 10530},
    {FieldPathOp::PushOneLeftDeltaNRightNonZeroPack8Bits, "PushOneLeftDeltaNRightNonZeroPack8Bits",   251},
    {FieldPathOp::PushTwoLeftDeltaZero,                   "PushTwoLeftDeltaZero",                       1},
    {FieldPathOp::PushTwoPack5LeftDeltaZero,              "PushTwoPack5LeftDeltaZero",                  1},
    {FieldPathOp::PushThreeLeftDeltaZero,                 "PushThreeLeftDeltaZero",                     1},
    {FieldPathOp::PushThreePack5LeftDeltaZero,            "PushThreePack5LeftDeltaZero",                1},
    {FieldPathOp::PushTwoLeftDeltaOne,                    "PushTwoLeftDeltaOne",                        1},
    {FieldPathOp::PushTwoPack5LeftDeltaOne,               "PushTwoPack5LeftDeltaOne",                   1},
    {FieldPathOp::PushThreeLeftDeltaOne,                  "PushThreeLeftDeltaOne",                      1},
    {FieldPathOp::PushThreePack5LeftDeltaOne,             "PushThreePack5LeftDeltaOne",                 1},
    {FieldPathOp::PushTwoLeftDeltaN,                      "PushTwoLeftDeltaN",                          1},
    {FieldPathOp::PushTwoPack5LeftDeltaN,                 "PushTwoPack5LeftDeltaN",                     1},
    {FieldPathOp::PushThreeLeftDeltaN,                    "PushThreeLeftDeltaN",                        1},
    {FieldPathOp::PushThreePack5LeftDeltaN,               "PushThreePack5LeftDeltaN",                   1},
    {FieldPathOp::PushN,                                  "PushN",                                      1},
    {FieldPathOp::PushNAndNonTopographical,               "PushNAndNonTopographical",                 310},
    {FieldPathOp::PopOnePlusOne,                          "PopOnePlusOne",                              2},
    {FieldPathOp::PopOnePlusN,                            "PopOnePlusN",                                1},
    {FieldPathOp::PopAllButOnePlusOne,                    "PopAllButOnePlusOne",                     1837},
    {FieldPathOp::PopAllButOnePlusN,                      "PopAllButOnePlusN",                        149},
    {FieldPathOp::PopAllButOnePlusNPack3Bits,             "PopAllButOnePlusNPack3Bits",               300},
    {FieldPathOp::PopAllButOnePlusNPack6Bits,             "PopAllButOnePlusNPack6Bits",               634},
    {FieldPathOp::PopNPlusOne,                            "PopNPlusOne",                                1},
    {FieldPathOp::PopNPlusN,                              "PopNPlusN",                                  1},
    {FieldPathOp::PopNAndNonTopographical,                "PopNAndNonTopographical",                    1},
    {FieldPathOp::NonTopoComplex,                         "NonTopoComplex",                            76},
    {FieldPathOp::NonTopoPenultimatePluseOne,             "NonTopoPenultimatePluseOne",               271},
    {FieldPathOp::NonTopoComplexPack4Bits,                "NonTopoComplexPack4Bits",                   99},
    {FieldPathOp::FieldPathEncodeFinish,                  "FieldPathEncodeFinish",                  25474},
}};

[[nodiscard]] constexpr const char* GetFieldPathOpName(FieldPathOp op) noexcept {
    const auto idx = static_cast<size_t>(op);
    return (idx < kFieldPathOpCount) ? kFieldPathOpTable[idx].name : "Unknown";
}

[[nodiscard]] constexpr int32_t GetFieldPathOpWeight(FieldPathOp op) noexcept {
    const auto idx = static_cast<size_t>(op);
    return (idx < kFieldPathOpCount) ? kFieldPathOpTable[idx].weight : 0;
}

// ============================================================================
// 4. Canonical 40-Op FieldPath Huffman Tree
// ============================================================================

struct HuffmanCode {
    uint32_t code{0};     // LSB-first bit pattern (bit 0 emitted/consumed first)
    uint8_t bitLength{0}; // Code length in bits
};

struct HuffmanTreeNode {
    int32_t left{-1};
    int32_t right{-1};
    int32_t symbol{-1}; // 0..39 for leaves, -1 for internal nodes
};

class FieldPathHuffmanTree {
public:
    FieldPathHuffmanTree() {
        Build();
    }

    void Build() {
        struct HeapEntry {
            int32_t weight;
            int32_t seqNum;
            int32_t nodeIdx;
        };

        // Min-heap comparator matching networksystem.dll @ 0x1801d2377:
        // smaller weight first; on tie, larger sequence number first.
        auto cmp = [](const HeapEntry& a, const HeapEntry& b) noexcept {
            if (a.weight != b.weight) return a.weight > b.weight;
            return a.seqNum < b.seqNum;
        };

        m_Nodes.clear();
        m_Nodes.reserve(kFieldPathOpCount * 2 - 1);
        m_Codes.fill(HuffmanCode{0, 0});

        std::vector<HeapEntry> heap;
        heap.reserve(kFieldPathOpCount);

        int32_t nextSeq = 1;
        for (size_t i = 0; i < kFieldPathOpCount; ++i) {
            const int32_t weight = std::max<int32_t>(1, kFieldPathOpTable[i].weight);
            const int32_t nodeIdx = static_cast<int32_t>(m_Nodes.size());
            m_Nodes.push_back(HuffmanTreeNode{-1, -1, static_cast<int32_t>(i)});
            heap.push_back(HeapEntry{weight, nextSeq++, nodeIdx});
            std::push_heap(heap.begin(), heap.end(), cmp);
        }

        while (heap.size() > 1) {
            std::pop_heap(heap.begin(), heap.end(), cmp);
            const HeapEntry left = heap.back();
            heap.pop_back();

            std::pop_heap(heap.begin(), heap.end(), cmp);
            const HeapEntry right = heap.back();
            heap.pop_back();

            const int32_t parentIdx = static_cast<int32_t>(m_Nodes.size());
            m_Nodes.push_back(HuffmanTreeNode{left.nodeIdx, right.nodeIdx, -1});
            heap.push_back(HeapEntry{left.weight + right.weight, nextSeq++, parentIdx});
            std::push_heap(heap.begin(), heap.end(), cmp);
        }

        m_Root = heap.empty() ? -1 : heap.front().nodeIdx;
        m_MaxCodeLength = 0;

        // LSB-first assignment matching networksystem.dll @ 0x1801d2180 (0=left, 1=right)
        auto assignCodes = [&](auto& self, int32_t nodeIdx, uint32_t code, uint8_t len) -> void {
            if (nodeIdx < 0) return;
            const auto& node = m_Nodes[static_cast<size_t>(nodeIdx)];
            if (node.symbol >= 0) {
                m_Codes[static_cast<size_t>(node.symbol)] = HuffmanCode{code, len};
                if (len > m_MaxCodeLength) m_MaxCodeLength = len;
                return;
            }
            self(self, node.left, code, static_cast<uint8_t>(len + 1));
            self(self, node.right, code | (1u << len), static_cast<uint8_t>(len + 1));
        };
        assignCodes(assignCodes, m_Root, 0u, 0u);
    }

    void EncodeOp(BitWriter& writer, FieldPathOp op) const {
        const auto idx = static_cast<size_t>(op);
        assert(idx < kFieldPathOpCount);
        const auto& hc = m_Codes[idx];
        assert(hc.bitLength > 0);
        for (uint8_t i = 0; i < hc.bitLength; ++i) {
            writer.WriteBit((hc.code & (1u << i)) != 0);
        }
    }

    [[nodiscard]] FieldPathOp DecodeOp(BitReader& reader) const noexcept {
        int32_t nodeIdx = m_Root;
        while (nodeIdx >= 0 && !reader.HasOverflowed()) {
            const auto& node = m_Nodes[static_cast<size_t>(nodeIdx)];
            if (node.symbol >= 0) {
                return static_cast<FieldPathOp>(node.symbol);
            }
            nodeIdx = reader.ReadBit() ? node.right : node.left;
        }
        return FieldPathOp::FieldPathEncodeFinish;
    }

    [[nodiscard]] const HuffmanCode& GetCode(FieldPathOp op) const noexcept {
        return m_Codes[static_cast<size_t>(op)];
    }

    [[nodiscard]] const std::vector<HuffmanTreeNode>& GetNodes() const noexcept { return m_Nodes; }
    [[nodiscard]] int32_t GetRootIndex() const noexcept { return m_Root; }
    [[nodiscard]] uint8_t GetMaxCodeLength() const noexcept { return m_MaxCodeLength; }

    // Checks full-tree canonical invariants: 79 nodes (40 leaves + 39 internal),
    // every symbol assigned, exact Kraft sum == 1.0, and prefix-free property.
    [[nodiscard]] bool ValidateCanonicalInvariants() const noexcept {
        if (m_Root < 0 || m_Nodes.size() != kFieldPathOpCount * 2 - 1) return false;
        if (m_MaxCodeLength == 0 || m_MaxCodeLength > 32) return false;

        uint64_t kraftSum = 0;
        const uint64_t kraftTarget = 1ULL << m_MaxCodeLength;
        for (size_t i = 0; i < kFieldPathOpCount; ++i) {
            const auto len = m_Codes[i].bitLength;
            if (len == 0 || len > m_MaxCodeLength) return false;
            kraftSum += (1ULL << (m_MaxCodeLength - len));
        }
        if (kraftSum != kraftTarget) return false;

        // Verify pairwise prefix-free property across all 40 codes
        for (size_t i = 0; i < kFieldPathOpCount; ++i) {
            for (size_t j = i + 1; j < kFieldPathOpCount; ++j) {
                const uint8_t minLen = std::min(m_Codes[i].bitLength, m_Codes[j].bitLength);
                const uint32_t mask = (1u << minLen) - 1u;
                if ((m_Codes[i].code & mask) == (m_Codes[j].code & mask)) {
                    return false;
                }
            }
        }
        return true;
    }

private:
    std::vector<HuffmanTreeNode> m_Nodes;
    std::array<HuffmanCode, kFieldPathOpCount> m_Codes{};
    int32_t m_Root{-1};
    uint8_t m_MaxCodeLength{0};
};

// ============================================================================
// 5. FieldPath Op Execution & Delta Bitstream Decoder
// ============================================================================

inline void ExecuteFieldPathOp(BitReader& reader, FieldPath& fp, FieldPathOp op) noexcept {
    switch (op) {
    case FieldPathOp::PlusOne:
        fp.Back() += 1;
        break;
    case FieldPathOp::PlusTwo:
        fp.Back() += 2;
        break;
    case FieldPathOp::PlusThree:
        fp.Back() += 3;
        break;
    case FieldPathOp::PlusFour:
        fp.Back() += 4;
        break;
    case FieldPathOp::PlusN:
        fp.Back() += static_cast<int32_t>(reader.ReadUBitVarFP() + 5u);
        break;
    case FieldPathOp::PushOneLeftDeltaZeroRightZero:
        fp.Push(0);
        break;
    case FieldPathOp::PushOneLeftDeltaZeroRightNonZero:
        fp.Push(static_cast<int32_t>(reader.ReadUBitVarFP()));
        break;
    case FieldPathOp::PushOneLeftDeltaOneRightZero:
        fp.Back() += 1;
        fp.Push(0);
        break;
    case FieldPathOp::PushOneLeftDeltaOneRightNonZero:
        fp.Back() += 1;
        fp.Push(static_cast<int32_t>(reader.ReadUBitVarFP()));
        break;
    case FieldPathOp::PushOneLeftDeltaNRightZero:
        fp.Back() += static_cast<int32_t>(reader.ReadUBitVarFP());
        fp.Push(0);
        break;
    case FieldPathOp::PushOneLeftDeltaNRightNonZero: {
        const uint32_t left = reader.ReadUBitVarFP() + 2u;
        const uint32_t right = reader.ReadUBitVarFP() + 1u;
        fp.Back() += static_cast<int32_t>(left);
        fp.Push(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightNonZeroPack6Bits: {
        const uint32_t left = reader.ReadUBits(3) + 2u;
        const uint32_t right = reader.ReadUBits(3) + 1u;
        fp.Back() += static_cast<int32_t>(left);
        fp.Push(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightNonZeroPack8Bits: {
        const uint32_t left = reader.ReadUBits(4) + 2u;
        const uint32_t right = reader.ReadUBits(4) + 1u;
        fp.Back() += static_cast<int32_t>(left);
        fp.Push(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaZero: {
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaZero: {
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaZero: {
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        const uint32_t v3 = reader.ReadUBitVarFP();
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaZero: {
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        const uint32_t v3 = reader.ReadUBits(5);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaOne: {
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        fp.Back() += 1;
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaOne: {
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        fp.Back() += 1;
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaOne: {
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        const uint32_t v3 = reader.ReadUBitVarFP();
        fp.Back() += 1;
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaOne: {
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        const uint32_t v3 = reader.ReadUBits(5);
        fp.Back() += 1;
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaN: {
        const uint32_t delta = reader.ReadUBitVar() + 2u;
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        fp.Back() += static_cast<int32_t>(delta);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaN: {
        const uint32_t delta = reader.ReadUBitVar() + 2u;
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        fp.Back() += static_cast<int32_t>(delta);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaN: {
        const uint32_t delta = reader.ReadUBitVar() + 2u;
        const uint32_t v1 = reader.ReadUBitVarFP();
        const uint32_t v2 = reader.ReadUBitVarFP();
        const uint32_t v3 = reader.ReadUBitVarFP();
        fp.Back() += static_cast<int32_t>(delta);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaN: {
        const uint32_t delta = reader.ReadUBitVar() + 2u;
        const uint32_t v1 = reader.ReadUBits(5);
        const uint32_t v2 = reader.ReadUBits(5);
        const uint32_t v3 = reader.ReadUBits(5);
        fp.Back() += static_cast<int32_t>(delta);
        fp.Push(static_cast<int32_t>(v1));
        fp.Push(static_cast<int32_t>(v2));
        fp.Push(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushN: {
        const uint32_t count = reader.ReadUBitVar();
        const uint32_t delta = reader.ReadUBitVar();
        fp.Back() += static_cast<int32_t>(delta);
        for (uint32_t i = 0; i < count && !reader.HasOverflowed(); ++i) {
            if (!fp.Push(static_cast<int32_t>(reader.ReadUBitVarFP()))) {
                break;
            }
        }
        break;
    }
    case FieldPathOp::PushNAndNonTopographical: {
        for (int32_t i = 0; i <= fp.last; ++i) {
            if (reader.ReadBit()) {
                fp.path[static_cast<size_t>(i)] += reader.ReadVarInt32() + 1;
            }
        }
        const uint32_t count = reader.ReadUBitVar();
        for (uint32_t i = 0; i < count && !reader.HasOverflowed(); ++i) {
            if (!fp.Push(static_cast<int32_t>(reader.ReadUBitVarFP()))) {
                break;
            }
        }
        break;
    }
    case FieldPathOp::PopOnePlusOne:
        fp.Pop(1);
        fp.Back() += 1;
        break;
    case FieldPathOp::PopOnePlusN:
        fp.Pop(1);
        fp.Back() += static_cast<int32_t>(reader.ReadUBitVarFP() + 1u);
        break;
    case FieldPathOp::PopAllButOnePlusOne:
        fp.PopAllButOne();
        fp.Back() += 1;
        break;
    case FieldPathOp::PopAllButOnePlusN:
        fp.PopAllButOne();
        fp.Back() += static_cast<int32_t>(reader.ReadUBitVarFP() + 1u);
        break;
    case FieldPathOp::PopAllButOnePlusNPack3Bits:
        fp.PopAllButOne();
        fp.Back() += static_cast<int32_t>(reader.ReadUBits(3) + 1u);
        break;
    case FieldPathOp::PopAllButOnePlusNPack6Bits:
        fp.PopAllButOne();
        fp.Back() += static_cast<int32_t>(reader.ReadUBits(6) + 1u);
        break;
    case FieldPathOp::PopNPlusOne: {
        const uint32_t count = reader.ReadUBitVarFP();
        fp.Pop(static_cast<int32_t>(count));
        fp.Back() += 1;
        break;
    }
    case FieldPathOp::PopNPlusN: {
        const uint32_t count = reader.ReadUBitVarFP();
        fp.Pop(static_cast<int32_t>(count));
        fp.Back() += reader.ReadVarInt32();
        break;
    }
    case FieldPathOp::PopNAndNonTopographical: {
        const uint32_t count = reader.ReadUBitVarFP();
        fp.Pop(static_cast<int32_t>(count));
        for (int32_t i = 0; i <= fp.last; ++i) {
            if (reader.ReadBit()) {
                fp.path[static_cast<size_t>(i)] += reader.ReadVarInt32();
            }
        }
        break;
    }
    case FieldPathOp::NonTopoComplex: {
        for (int32_t i = 0; i <= fp.last; ++i) {
            if (reader.ReadBit()) {
                fp.path[static_cast<size_t>(i)] += reader.ReadVarInt32();
            }
        }
        break;
    }
    case FieldPathOp::NonTopoPenultimatePluseOne:
        if (fp.last >= 1) {
            fp.path[static_cast<size_t>(fp.last - 1)] += 1;
        }
        break;
    case FieldPathOp::NonTopoComplexPack4Bits: {
        for (int32_t i = 0; i <= fp.last; ++i) {
            if (reader.ReadBit()) {
                fp.path[static_cast<size_t>(i)] += static_cast<int32_t>(reader.ReadUBits(4)) - 7;
            }
        }
        break;
    }
    case FieldPathOp::FieldPathEncodeFinish:
        fp.done = true;
        break;
    }
}

[[nodiscard]] inline std::vector<FieldPath> DecodeFieldPaths(
    BitReader& reader,
    const FieldPathHuffmanTree& tree) {
    std::vector<FieldPath> out;
    FieldPath cursor{};
    while (!cursor.done && !reader.HasOverflowed() && reader.GetRemainingBits() > 0) {
        const FieldPathOp op = tree.DecodeOp(reader);
        ExecuteFieldPathOp(reader, cursor, op);
        if (cursor.done || reader.HasOverflowed()) {
            break;
        }
        out.push_back(cursor);
    }
    return out;
}

[[nodiscard]] inline std::vector<FieldPath> DecodeFieldPaths(BitReader& reader) {
    static const FieldPathHuffmanTree kDefaultTree{};
    return DecodeFieldPaths(reader, kDefaultTree);
}

} // namespace cs2::networksystem::fieldpath
