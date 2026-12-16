#include "entity_delta_codec.h"
#include <sstream>
#include <iomanip>
#include <cmath>
#include <cstring>
#include <algorithm>

namespace cs2::networksystem {

// ============================================================================
// 1. PropertyValue Implementation
// ============================================================================

bool PropertyValue::operator==(const PropertyValue& o) const noexcept {
    if (type != o.type) return false;
    switch (type) {
    case Type::None: return true;
    case Type::Bool: return bVal == o.bVal;
    case Type::Int32: return i32Val == o.i32Val;
    case Type::UInt32: return u32Val == o.u32Val;
    case Type::Int64: return i64Val == o.i64Val;
    case Type::UInt64: return u64Val == o.u64Val;
    case Type::Float: return std::abs(fVal - o.fVal) < 1e-4f;
    case Type::Vector: return vecVal == o.vecVal;
    case Type::QAngle: return angVal == o.angVal;
    case Type::String: return strVal == o.strVal;
    case Type::Handle: return handleVal == o.handleVal;
    default: return false;
    }
}

std::string PropertyValue::ToString() const {
    std::ostringstream ss;
    switch (type) {
    case Type::None: return "None";
    case Type::Bool: return bVal ? "true" : "false";
    case Type::Int32: ss << i32Val; return ss.str();
    case Type::UInt32: ss << u32Val; return ss.str();
    case Type::Int64: ss << i64Val; return ss.str();
    case Type::UInt64: ss << u64Val; return ss.str();
    case Type::Float:
        ss << std::fixed << std::setprecision(3) << fVal;
        return ss.str();
    case Type::Vector:
        ss << std::fixed << std::setprecision(2)
           << "(" << vecVal.x << ", " << vecVal.y << ", " << vecVal.z << ")";
        return ss.str();
    case Type::QAngle:
        ss << std::fixed << std::setprecision(2)
           << "{" << angVal.pitch << ", " << angVal.yaw << ", " << angVal.roll << "}";
        return ss.str();
    case Type::String: return "\"" + strVal + "\"";
    case Type::Handle:
        ss << "0x" << std::hex << handleVal;
        return ss.str();
    default: return "Unknown";
    }
}

// ============================================================================
// 2. 40-Operation FieldPath Huffman Codec Implementation
//    Provenance: networksystem.dll @ 0x1801cfe60, 0x1801d0100, 0x1801d2180
// ============================================================================

FieldPathHuffmanCodec::FieldPathHuffmanCodec() {
    BuildCanonicalTable();
}

void FieldPathHuffmanCodec::BuildCanonicalTable() {
    // Exact 40-op weights from networksystem.dll @ 0x1801cfeb8..0x1801d004f
    // Unspecified ops default to weight 1 (cmovg r15d, 1 at 0x1801d0163).
    int32_t weights[40];
    for (size_t i = 0; i < 40; ++i) {
        weights[i] = 1;
        m_CodeTable[i] = {0, 0};
    }

    weights[static_cast<size_t>(FieldPathOp::PlusOne)]                                = 36271; // 0x8daf
    weights[static_cast<size_t>(FieldPathOp::PlusTwo)]                                = 10334; // 0x285e
    weights[static_cast<size_t>(FieldPathOp::PlusThree)]                              = 1375;  // 0x55f
    weights[static_cast<size_t>(FieldPathOp::PlusFour)]                               = 646;   // 0x286
    weights[static_cast<size_t>(FieldPathOp::PlusN)]                                  = 4128;  // 0x1020
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaZeroRightZero)]          = 35;    // 0x23
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaZeroRightNonZero)]       = 3;     // 0x3
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaOneRightZero)]           = 521;   // 0x209
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaOneRightNonZero)]        = 2942;  // 0xb7e
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaNRightZero)]             = 560;   // 0x230
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaNRightNonZero)]          = 471;   // 0x1d7
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaNRightNonZeroPack6Bits)] = 10530; // 0x2922
    weights[static_cast<size_t>(FieldPathOp::PushOneLeftDeltaNRightNonZeroPack8Bits)] = 251;   // 0xfb
    weights[static_cast<size_t>(FieldPathOp::PushNAndNonTopographical)]               = 310;   // 0x136
    weights[static_cast<size_t>(FieldPathOp::PopOnePlusOne)]                          = 2;     // 0x2
    weights[static_cast<size_t>(FieldPathOp::PopAllButOnePlusOne)]                    = 1837;  // 0x72d
    weights[static_cast<size_t>(FieldPathOp::PopAllButOnePlusN)]                      = 149;   // 0x95
    weights[static_cast<size_t>(FieldPathOp::PopAllButOnePlusNPack3Bits)]             = 300;   // 0x12c
    weights[static_cast<size_t>(FieldPathOp::PopAllButOnePlusNPack6Bits)]             = 634;   // 0x27a
    weights[static_cast<size_t>(FieldPathOp::PopNAndNonTopographical)]                = 1;     // 0x1
    weights[static_cast<size_t>(FieldPathOp::NonTopoComplex)]                         = 76;    // 0x4c
    weights[static_cast<size_t>(FieldPathOp::NonTopoPenultimatePluseOne)]             = 271;   // 0x10f
    weights[static_cast<size_t>(FieldPathOp::NonTopoComplexPack4Bits)]                = 99;    // 0x63
    weights[static_cast<size_t>(FieldPathOp::FieldPathEncodeFinish)]                  = 25474; // 0x6382

    struct HeapEntry {
        int32_t weight;
        int32_t seqNum;
        int32_t nodeIdx;
    };

    // Min-heap comparator from networksystem.dll @ 0x1801d2377:
    // smaller weight has higher priority; on tie, LARGER seqNum has higher priority.
    auto cmp = [](const HeapEntry& a, const HeapEntry& b) noexcept {
        if (a.weight != b.weight) return a.weight > b.weight;
        return a.seqNum < b.seqNum;
    };

    m_TreeNodes.clear();
    m_TreeNodes.reserve(79);
    std::vector<HeapEntry> heap;
    heap.reserve(40);

    int32_t nextSeq = 1;
    for (int32_t op = 0; op < 40; ++op) {
        int32_t nodeIdx = static_cast<int32_t>(m_TreeNodes.size());
        m_TreeNodes.push_back(HuffmanTreeNode{-1, -1, op});
        heap.push_back(HeapEntry{weights[op], nextSeq++, nodeIdx});
        std::push_heap(heap.begin(), heap.end(), cmp);
    }

    while (heap.size() > 1) {
        std::pop_heap(heap.begin(), heap.end(), cmp);
        HeapEntry left = heap.back();
        heap.pop_back();

        std::pop_heap(heap.begin(), heap.end(), cmp);
        HeapEntry right = heap.back();
        heap.pop_back();

        int32_t parentIdx = static_cast<int32_t>(m_TreeNodes.size());
        m_TreeNodes.push_back(HuffmanTreeNode{left.nodeIdx, right.nodeIdx, -1});
        heap.push_back(HeapEntry{left.weight + right.weight, nextSeq++, parentIdx});
        std::push_heap(heap.begin(), heap.end(), cmp);
    }

    m_RootNode = heap.empty() ? -1 : heap.front().nodeIdx;

    // Assign LSB-first codes (networksystem.dll @ 0x1801d2180: 0=left, 1=right)
    auto assignCodes = [&](auto& self, int32_t nodeIdx, uint32_t code, uint8_t len) -> void {
        if (nodeIdx < 0) return;
        const auto& node = m_TreeNodes[static_cast<size_t>(nodeIdx)];
        if (node.symbol >= 0) {
            m_CodeTable[static_cast<size_t>(node.symbol)] = {code, len};
            return;
        }
        self(self, node.left, code, static_cast<uint8_t>(len + 1));
        self(self, node.right, code | (1u << len), static_cast<uint8_t>(len + 1));
    };
    assignCodes(assignCodes, m_RootNode, 0u, 0u);
}

void FieldPathHuffmanCodec::EncodeOp(BitWriter& writer, FieldPathOp op) const {
    const auto& hc = m_CodeTable[static_cast<size_t>(op)];
    assert(hc.bitLength > 0);
    // Write LSB-first (bit 0 first on wire, matching networksystem.dll @ 0x180087ad0)
    for (uint8_t i = 0; i < hc.bitLength; ++i) {
        writer.WriteBit((hc.code & (1u << i)) != 0);
    }
}

FieldPathOp FieldPathHuffmanCodec::DecodeOp(BitReader& reader) const {
    int32_t nodeIdx = m_RootNode;
    while (nodeIdx >= 0 && !reader.HasOverflowed()) {
        const auto& node = m_TreeNodes[static_cast<size_t>(nodeIdx)];
        if (node.symbol >= 0) {
            return static_cast<FieldPathOp>(node.symbol);
        }
        nodeIdx = reader.ReadBit() ? node.right : node.left;
    }
    return FieldPathOp::FieldPathEncodeFinish;
}

// ============================================================================
// 3. FieldPathStreamEngine Virtual Machine
// ============================================================================

void FieldPathStreamEngine::WriteFieldPaths(BitWriter& writer, const std::vector<FieldPath>& paths) const {
    FieldPath currentPath({-1});

    for (const auto& target : paths) {
        EncodeTransition(writer, currentPath, target);
        currentPath = target;
    }

    m_Codec.EncodeOp(writer, FieldPathOp::FieldPathEncodeFinish);
}

std::vector<FieldPath> FieldPathStreamEngine::ReadFieldPaths(BitReader& reader) const {
    std::vector<FieldPath> result;
    FieldPath currentPath({-1});

    while (!reader.HasOverflowed() && reader.GetRemainingBits() > 0) {
        FieldPathOp op = m_Codec.DecodeOp(reader);
        if (op == FieldPathOp::FieldPathEncodeFinish) {
            break;
        }

        ExecuteOp(reader, currentPath, op);
        result.push_back(currentPath);
    }

    return result;
}

void FieldPathStreamEngine::EncodeTransition(BitWriter& writer, const FieldPath& curr, const FieldPath& next) const {
    const size_t currDepth = curr.path.size();
    const size_t nextDepth = next.path.size();

    if (currDepth == 1 && nextDepth == 1) {
        int32_t diff = next.path[0] - curr.path[0];
        if (diff == 1) {
            m_Codec.EncodeOp(writer, FieldPathOp::PlusOne);
        } else if (diff == 2) {
            m_Codec.EncodeOp(writer, FieldPathOp::PlusTwo);
        } else if (diff == 3) {
            m_Codec.EncodeOp(writer, FieldPathOp::PlusThree);
        } else if (diff == 4) {
            m_Codec.EncodeOp(writer, FieldPathOp::PlusFour);
        } else {
            m_Codec.EncodeOp(writer, FieldPathOp::PlusN);
            writer.WriteVarUInt32(static_cast<uint32_t>(diff));
        }
    } else if (currDepth == 1 && nextDepth == 2) {
        int32_t leftDelta = next.path[0] - curr.path[0];
        int32_t rightVal = next.path[1];
        if (leftDelta == 0 && rightVal == 0) {
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaZeroRightZero);
        } else if (leftDelta == 1 && rightVal == 0) {
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaOneRightZero);
        } else if (rightVal == 0) {
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaNRightZero);
            writer.WriteVarUInt32(static_cast<uint32_t>(leftDelta));
        } else if (leftDelta >= 0 && leftDelta < 16 && rightVal >= 0 && rightVal < 16) {
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaNRightNonZeroPack8Bits);
            writer.WriteUBits(static_cast<uint32_t>(leftDelta) & 0x0Fu, 4);
            writer.WriteUBits(static_cast<uint32_t>(rightVal) & 0x0Fu, 4);
        } else {
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaNRightNonZero);
            writer.WriteVarUInt32(static_cast<uint32_t>(leftDelta));
            writer.WriteVarUInt32(static_cast<uint32_t>(rightVal));
        }
    } else if (currDepth == 2 && nextDepth == 2) {
        if (curr.path[0] == next.path[0]) {
            int32_t diff = next.path[1] - curr.path[1];
            if (diff == 1) {
                m_Codec.EncodeOp(writer, FieldPathOp::PlusOne);
            } else if (diff == 2) {
                m_Codec.EncodeOp(writer, FieldPathOp::PlusTwo);
            } else if (diff == 3) {
                m_Codec.EncodeOp(writer, FieldPathOp::PlusThree);
            } else if (diff == 4) {
                m_Codec.EncodeOp(writer, FieldPathOp::PlusFour);
            } else {
                m_Codec.EncodeOp(writer, FieldPathOp::PlusN);
                writer.WriteVarUInt32(static_cast<uint32_t>(diff));
            }
        } else {
            int32_t parentDelta = next.path[0] - curr.path[0];
            int32_t childVal = next.path[1];
            if (parentDelta >= 0 && parentDelta < 16 && childVal >= 0 && childVal < 16) {
                m_Codec.EncodeOp(writer, FieldPathOp::NonTopoComplexPack4Bits);
                writer.WriteUBits(static_cast<uint32_t>(parentDelta) & 0x0Fu, 4);
                writer.WriteUBits(static_cast<uint32_t>(childVal) & 0x0Fu, 4);
            } else {
                m_Codec.EncodeOp(writer, FieldPathOp::PopAllButOnePlusN);
                writer.WriteVarUInt32(static_cast<uint32_t>(parentDelta));
                m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaZeroRightNonZero);
                writer.WriteVarUInt32(static_cast<uint32_t>(childVal));
            }
        }
    } else if (currDepth == 2 && nextDepth == 1) {
        int32_t diff = next.path[0] - curr.path[0];
        if (diff == 1) {
            m_Codec.EncodeOp(writer, FieldPathOp::PopOnePlusOne);
        } else {
            m_Codec.EncodeOp(writer, FieldPathOp::PopOnePlusN);
            writer.WriteVarUInt32(static_cast<uint32_t>(diff));
        }
    } else {
        size_t commonPrefix = 0;
        while (commonPrefix < currDepth && commonPrefix < nextDepth &&
               curr.path[commonPrefix] == next.path[commonPrefix]) {
            ++commonPrefix;
        }
        size_t pops = currDepth - commonPrefix;
        if (pops == 1) {
            if (commonPrefix < nextDepth) {
                int32_t diff = next.path[commonPrefix] - curr.path[commonPrefix];
                if (diff == 1) {
                    m_Codec.EncodeOp(writer, FieldPathOp::PopOnePlusOne);
                } else {
                    m_Codec.EncodeOp(writer, FieldPathOp::PopOnePlusN);
                    writer.WriteVarUInt32(static_cast<uint32_t>(diff));
                }
                ++commonPrefix;
            } else {
                m_Codec.EncodeOp(writer, FieldPathOp::PopOnePlusOne);
            }
        } else if (pops > 1 && commonPrefix == 1) {
            int32_t diff = (nextDepth > 0) ? (next.path[0] - curr.path[0]) : 0;
            if (diff == 1) {
                m_Codec.EncodeOp(writer, FieldPathOp::PopAllButOnePlusOne);
            } else {
                m_Codec.EncodeOp(writer, FieldPathOp::PopAllButOnePlusN);
                writer.WriteVarUInt32(static_cast<uint32_t>(diff));
            }
            commonPrefix = 1;
        } else if (pops > 0) {
            m_Codec.EncodeOp(writer, FieldPathOp::PopNPlusOne);
            writer.WriteUBits(static_cast<uint32_t>(pops) & 0x07u, 3);
        }

        while (commonPrefix < nextDepth) {
            int32_t val = next.path[commonPrefix];
            m_Codec.EncodeOp(writer, FieldPathOp::PushOneLeftDeltaZeroRightNonZero);
            writer.WriteVarUInt32(static_cast<uint32_t>(val));
            ++commonPrefix;
        }
    }
}

void FieldPathStreamEngine::ExecuteOp(BitReader& reader, FieldPath& path, FieldPathOp op) const {
    switch (op) {
    case FieldPathOp::PlusOne:
        path.path.back() += 1;
        break;
    case FieldPathOp::PlusTwo:
        path.path.back() += 2;
        break;
    case FieldPathOp::PlusThree:
        path.path.back() += 3;
        break;
    case FieldPathOp::PlusFour:
        path.path.back() += 4;
        break;
    case FieldPathOp::PlusN: {
        uint32_t delta = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PushOneLeftDeltaZeroRightZero:
        path.path.push_back(0);
        break;
    case FieldPathOp::PushOneLeftDeltaZeroRightNonZero: {
        uint32_t right = reader.ReadVarUInt32();
        path.path.push_back(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaOneRightZero:
        path.path.back() += 1;
        path.path.push_back(0);
        break;
    case FieldPathOp::PushOneLeftDeltaOneRightNonZero: {
        uint32_t right = reader.ReadVarUInt32();
        path.path.back() += 1;
        path.path.push_back(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightZero: {
        uint32_t left = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(left);
        path.path.push_back(0);
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightNonZero: {
        uint32_t left = reader.ReadVarUInt32();
        uint32_t right = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(left);
        path.path.push_back(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightNonZeroPack6Bits: {
        uint32_t left = reader.ReadUBits(3);
        uint32_t right = reader.ReadUBits(3);
        path.path.back() += static_cast<int32_t>(left);
        path.path.push_back(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushOneLeftDeltaNRightNonZeroPack8Bits: {
        uint32_t left = reader.ReadUBits(4);
        uint32_t right = reader.ReadUBits(4);
        path.path.back() += static_cast<int32_t>(left);
        path.path.push_back(static_cast<int32_t>(right));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaZero: {
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaZero: {
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaZero: {
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        uint32_t v3 = reader.ReadVarUInt32();
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaZero: {
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        uint32_t v3 = reader.ReadUBits(5);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaOne: {
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        path.path.back() += 1;
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaOne: {
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        path.path.back() += 1;
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaOne: {
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        uint32_t v3 = reader.ReadVarUInt32();
        path.path.back() += 1;
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaOne: {
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        uint32_t v3 = reader.ReadUBits(5);
        path.path.back() += 1;
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushTwoLeftDeltaN: {
        uint32_t delta = reader.ReadVarUInt32();
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushTwoPack5LeftDeltaN: {
        uint32_t delta = reader.ReadUBits(5);
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        path.path.back() += static_cast<int32_t>(delta);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        break;
    }
    case FieldPathOp::PushThreeLeftDeltaN: {
        uint32_t delta = reader.ReadVarUInt32();
        uint32_t v1 = reader.ReadVarUInt32();
        uint32_t v2 = reader.ReadVarUInt32();
        uint32_t v3 = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushThreePack5LeftDeltaN: {
        uint32_t delta = reader.ReadUBits(5);
        uint32_t v1 = reader.ReadUBits(5);
        uint32_t v2 = reader.ReadUBits(5);
        uint32_t v3 = reader.ReadUBits(5);
        path.path.back() += static_cast<int32_t>(delta);
        path.path.push_back(static_cast<int32_t>(v1));
        path.path.push_back(static_cast<int32_t>(v2));
        path.path.push_back(static_cast<int32_t>(v3));
        break;
    }
    case FieldPathOp::PushN: {
        uint32_t count = reader.ReadVarUInt32();
        uint32_t delta = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        for (uint32_t i = 0; i < count; ++i) {
            path.path.push_back(static_cast<int32_t>(reader.ReadVarUInt32()));
        }
        break;
    }
    case FieldPathOp::PushNAndNonTopographical: {
        uint32_t count = reader.ReadUBits(3);
        for (uint32_t i = 0; i < count; ++i) {
            path.path.push_back(static_cast<int32_t>(reader.ReadVarUInt32()));
        }
        break;
    }
    case FieldPathOp::PopOnePlusOne:
        if (path.path.size() > 1) {
            path.path.pop_back();
        }
        path.path.back() += 1;
        break;
    case FieldPathOp::PopOnePlusN: {
        if (path.path.size() > 1) {
            path.path.pop_back();
        }
        uint32_t delta = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PopAllButOnePlusOne:
        while (path.path.size() > 1) {
            path.path.pop_back();
        }
        path.path.back() += 1;
        break;
    case FieldPathOp::PopAllButOnePlusN: {
        while (path.path.size() > 1) {
            path.path.pop_back();
        }
        uint32_t delta = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PopAllButOnePlusNPack3Bits: {
        while (path.path.size() > 1) {
            path.path.pop_back();
        }
        uint32_t delta = reader.ReadUBits(3);
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PopAllButOnePlusNPack6Bits: {
        while (path.path.size() > 1) {
            path.path.pop_back();
        }
        uint32_t delta = reader.ReadUBits(6);
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PopNPlusOne: {
        uint32_t count = reader.ReadUBits(3);
        while (count-- > 0 && path.path.size() > 1) {
            path.path.pop_back();
        }
        path.path.back() += 1;
        break;
    }
    case FieldPathOp::PopNPlusN: {
        uint32_t count = reader.ReadUBits(3);
        while (count-- > 0 && path.path.size() > 1) {
            path.path.pop_back();
        }
        uint32_t delta = reader.ReadVarUInt32();
        path.path.back() += static_cast<int32_t>(delta);
        break;
    }
    case FieldPathOp::PopNAndNonTopographical: {
        uint32_t count = reader.ReadUBits(3);
        while (count-- > 0 && path.path.size() > 1) {
            path.path.pop_back();
        }
        for (size_t i = 0; i < path.path.size(); ++i) {
            if (reader.ReadBit()) {
                path.path[i] += static_cast<int32_t>(reader.ReadVarUInt32());
            }
        }
        break;
    }
    case FieldPathOp::NonTopoComplex: {
        for (size_t i = 0; i < path.path.size(); ++i) {
            if (reader.ReadBit()) {
                path.path[i] += static_cast<int32_t>(reader.ReadVarUInt32());
            }
        }
        break;
    }
    case FieldPathOp::NonTopoPenultimatePluseOne:
        if (path.path.size() >= 2) {
            path.path[path.path.size() - 2] += 1;
        }
        break;
    case FieldPathOp::NonTopoComplexPack4Bits: {
        uint32_t parentDelta = reader.ReadUBits(4);
        uint32_t childVal = reader.ReadUBits(4);
        if (path.path.size() >= 2) {
            path.path[0] += static_cast<int32_t>(parentDelta);
            path.path[1] = static_cast<int32_t>(childVal);
        }
        break;
    }
    case FieldPathOp::FieldPathEncodeFinish:
        break;
    default:
        path.path.back() += 1;
        break;
    }
}

// ============================================================================
// 4. CEntityBaselineStorage Implementation
// ============================================================================

void CEntityBaselineStorage::SetBaseline(uint32_t baselineIndex, uint32_t entityIndex,
                                         std::unordered_map<std::string, PropertyValue> properties) {
    m_Baselines[baselineIndex][entityIndex] = std::move(properties);
}

const std::unordered_map<std::string, PropertyValue>* CEntityBaselineStorage::GetBaseline(
    uint32_t baselineIndex, uint32_t entityIndex) const {
    auto bIt = m_Baselines.find(baselineIndex);
    if (bIt == m_Baselines.end()) return nullptr;

    auto eIt = bIt->second.find(entityIndex);
    if (eIt == bIt->second.end()) return nullptr;

    return &eIt->second;
}

void CEntityBaselineStorage::CopyBaseline(uint32_t srcBaseline, uint32_t dstBaseline) {
    auto it = m_Baselines.find(srcBaseline);
    if (it != m_Baselines.end()) {
        m_Baselines[dstBaseline] = it->second;
    } else {
        m_Baselines.erase(dstBaseline);
    }
}

void CEntityBaselineStorage::ClearBaseline(uint32_t baselineIndex) {
    m_Baselines.erase(baselineIndex);
}

void CEntityBaselineStorage::ClearAll() {
    m_Baselines.clear();
}

size_t CEntityBaselineStorage::GetEntityCount(uint32_t baselineIndex) const {
    auto it = m_Baselines.find(baselineIndex);
    return (it != m_Baselines.end()) ? it->second.size() : 0;
}

// ============================================================================
// 5. CFieldChangeDispatcher Implementation
// ============================================================================

uint32_t CFieldChangeDispatcher::RegisterCallback(const std::string& fieldName, FieldChangeCallbackFn callback) {
    const uint32_t id = m_NextId++;
    m_Callbacks.push_back(CallbackEntry{id, fieldName, std::move(callback)});
    return id;
}

void CFieldChangeDispatcher::UnregisterCallback(uint32_t callbackId) {
    std::erase_if(m_Callbacks, [callbackId](const CallbackEntry& entry) {
        return entry.id == callbackId;
    });
}

void CFieldChangeDispatcher::Dispatch(uint32_t entityIndex,
                                      const std::string& fieldName,
                                      const FieldPath& path,
                                      const PropertyValue& oldValue,
                                      const PropertyValue& newValue) const {
    for (const auto& entry : m_Callbacks) {
        if (entry.fieldName.empty() || entry.fieldName == "*" || entry.fieldName == fieldName) {
            entry.callback(entityIndex, fieldName, path, oldValue, newValue);
        }
    }
}

// ============================================================================
// 6. CEntitySnapshot Implementation
// ============================================================================

const PropertyValue* CEntitySnapshot::GetProperty(const std::string& name) const {
    auto it = m_Properties.find(name);
    return (it != m_Properties.end()) ? &it->second : nullptr;
}

void CEntitySnapshot::SetProperty(const std::string& name, PropertyValue value) {
    m_Properties[name] = std::move(value);
}

bool CEntitySnapshot::HasProperty(const std::string& name) const {
    return m_Properties.contains(name);
}

// ============================================================================
// 7. CEntityDeltaCodec Implementation
// ============================================================================

void CEntityDeltaCodec::RegisterSerializer(uint32_t classId, CFlattenedSerializer serializer) {
    m_Serializers.insert_or_assign(classId, std::move(serializer));
}

const CFlattenedSerializer* CEntityDeltaCodec::GetSerializer(uint32_t classId) const {
    auto it = m_Serializers.find(classId);
    return (it != m_Serializers.end()) ? &it->second : nullptr;
}

const CEntitySnapshot* CEntityDeltaCodec::GetEntity(uint32_t entityIndex) const {
    auto it = m_ActiveEntities.find(entityIndex);
    return (it != m_ActiveEntities.end()) ? &it->second : nullptr;
}

CEntitySnapshot* CEntityDeltaCodec::GetEntityMutable(uint32_t entityIndex) {
    auto it = m_ActiveEntities.find(entityIndex);
    return (it != m_ActiveEntities.end()) ? &it->second : nullptr;
}

uint32_t CEntityDeltaCodec::ReadEntityIndexDelta(CBitReadStream& stream, uint32_t prevIndex) {
    // Provenance: engine2.dll @ 0x18008a780 & 0x180401400 (UBitVar entity index delta)
    const uint32_t ret = stream.ReadUBits(6);
    const uint32_t selector = (ret >> 4) & 3u;
    uint32_t delta = ret;
    if (selector != 0) {
        const size_t extraBits = (selector == 1) ? 4u : ((selector == 2) ? 8u : 28u);
        delta = (stream.ReadUBits(extraBits) << 4) | (ret & 0x0Fu);
    }
    return prevIndex + 1u + delta;
}

void CEntityDeltaCodec::WriteEntityIndexDelta(CBitWriteStream& stream, uint32_t currentIndex, uint32_t prevIndex) {
    const uint32_t delta = (currentIndex > prevIndex) ? (currentIndex - prevIndex - 1u) : 0u;
    if (delta < 16u) {
        stream.WriteUBits(delta, 6);
    } else if (delta < 256u) {
        stream.WriteUBits((delta & 0x0Fu) | 0x10u, 6);
        stream.WriteUBits(delta >> 4, 4);
    } else if (delta < 4096u) {
        stream.WriteUBits((delta & 0x0Fu) | 0x20u, 6);
        stream.WriteUBits(delta >> 4, 8);
    } else {
        stream.WriteUBits((delta & 0x0Fu) | 0x30u, 6);
        stream.WriteUBits(delta >> 4, 28);
    }
}

EntityDeltaHeader CEntityDeltaCodec::ReadEntityHeader(CBitReadStream& stream, uint32_t prevIndex, bool isDelta, uint32_t classIdBits) {
    EntityDeltaHeader header;
    header.entityIndex = ReadEntityIndexDelta(stream, prevIndex);

    auto readClassId = [&]() -> uint32_t {
        return (classIdBits > 0) ? stream.ReadUBits(classIdBits) : static_cast<uint32_t>(stream.ReadVarInt32());
    };

    if (!isDelta) {
        header.updateType = EntityUpdateType::EnterPVS;
        header.classId = readClassId();
        header.serialNumber = stream.ReadUBits(17); // 0x11 bits (engine2.dll @ 0x18008a780)
        return header;
    }

    const uint32_t pvsFlag = stream.ReadUBits(2);
    switch (pvsFlag) {
    case 0:
        header.updateType = EntityUpdateType::Preserve;
        break;
    case 1:
        header.updateType = EntityUpdateType::LeavePVS;
        if (stream.ReadUBits(1) != 0) {
            header.updateType = EntityUpdateType::Delete;
        }
        break;
    case 2:
        header.updateType = EntityUpdateType::EnterPVS;
        header.classId = readClassId();
        header.serialNumber = stream.ReadUBits(17);
        break;
    case 3:
    default:
        header.updateType = EntityUpdateType::DeltaUpdate;
        break;
    }

    return header;
}

void CEntityDeltaCodec::WriteEntityHeader(CBitWriteStream& stream, const EntityDeltaHeader& header,
                                         uint32_t prevIndex, bool isDelta, uint32_t classIdBits) {
    WriteEntityIndexDelta(stream, header.entityIndex, prevIndex);

    auto writeClassId = [&](uint32_t id) {
        if (classIdBits > 0) {
            stream.WriteUBits(id, classIdBits);
        } else {
            stream.WriteVarInt32(static_cast<int32_t>(id));
        }
    };

    if (!isDelta) {
        writeClassId(header.classId);
        stream.WriteUBits(header.serialNumber & 0x1FFFFu, 17);
        return;
    }

    switch (header.updateType) {
    case EntityUpdateType::Preserve:
        stream.WriteUBits(0, 2);
        break;
    case EntityUpdateType::LeavePVS:
        stream.WriteUBits(1, 2);
        stream.WriteUBits(0, 1);
        break;
    case EntityUpdateType::Delete:
        stream.WriteUBits(1, 2);
        stream.WriteUBits(1, 1);
        break;
    case EntityUpdateType::EnterPVS:
        stream.WriteUBits(2, 2);
        writeClassId(header.classId);
        stream.WriteUBits(header.serialNumber & 0x1FFFFu, 17);
        break;
    case EntityUpdateType::DeltaUpdate:
        stream.WriteUBits(3, 2);
        break;
    }
}

namespace {

// Provenance: networksystem.dll @ 0x1800d76b0 (QuantizedFloat::Decode)
float ReadQuantizedFloatField(CBitReadStream& stream, const SerializedFieldInfo& fieldInfo) {
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_NOSCALE) != 0 || fieldInfo.bitCount <= 0 || fieldInfo.bitCount >= 32) {
        const uint32_t raw = stream.ReadUBits(32);
        float fVal = 0.0f;
        std::memcpy(&fVal, &raw, sizeof(fVal));
        return fVal;
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_LOW) != 0 && stream.ReadUBits(1) != 0) {
        return fieldInfo.lowValue;
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_HIGH) != 0 && stream.ReadUBits(1) != 0) {
        return fieldInfo.highValue;
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_ZERO) != 0 && stream.ReadUBits(1) != 0) {
        return 0.0f;
    }
    const auto bits = static_cast<size_t>(fieldInfo.bitCount);
    const uint32_t rawBits = stream.ReadUBits(bits);
    const double mult = 1.0 / static_cast<double>((1ULL << bits) - 1ULL);
    const double range = static_cast<double>(fieldInfo.highValue) - static_cast<double>(fieldInfo.lowValue);
    float val = static_cast<float>(static_cast<double>(rawBits) * mult * range + static_cast<double>(fieldInfo.lowValue));
    if (val >= fieldInfo.highValue) {
        val = fieldInfo.highValue;
    }
    return val;
}

void WriteQuantizedFloatField(CBitWriteStream& stream, const SerializedFieldInfo& fieldInfo, float value) {
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_NOSCALE) != 0 || fieldInfo.bitCount <= 0 || fieldInfo.bitCount >= 32) {
        uint32_t raw = 0;
        std::memcpy(&raw, &value, sizeof(raw));
        stream.WriteUBits(raw, 32);
        return;
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_LOW) != 0) {
        if (value <= fieldInfo.lowValue) {
            stream.WriteUBits(1, 1);
            return;
        }
        stream.WriteUBits(0, 1);
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_HIGH) != 0) {
        if (value >= fieldInfo.highValue) {
            stream.WriteUBits(1, 1);
            return;
        }
        stream.WriteUBits(0, 1);
    }
    if ((fieldInfo.encodeFlags & QFLOAT_ENCODE_ZERO) != 0) {
        if (value == 0.0f) {
            stream.WriteUBits(1, 1);
            return;
        }
        stream.WriteUBits(0, 1);
    }
    const auto bits = static_cast<size_t>(fieldInfo.bitCount);
    stream.WriteUBits(QuantizeFloat(value, fieldInfo.lowValue, fieldInfo.highValue, bits), bits);
}

// Source 2 BitCoord (networksystem.dll @ 0x1800dacb0 / 0x1800de0f0)
float ReadBitCoord(CBitReadStream& stream) {
    const bool hasInt = (stream.ReadUBits(1) != 0);
    const bool hasFrac = (stream.ReadUBits(1) != 0);
    if (!hasInt && !hasFrac) {
        return 0.0f;
    }
    const bool sign = (stream.ReadUBits(1) != 0);
    uint32_t intVal = 0;
    uint32_t fracVal = 0;
    if (hasInt) {
        intVal = stream.ReadUBits(14) + 1u;
    }
    if (hasFrac) {
        fracVal = stream.ReadUBits(5);
    }
    float res = static_cast<float>(intVal) + static_cast<float>(fracVal) * (1.0f / 32.0f);
    return sign ? -res : res;
}

void WriteBitCoord(CBitWriteStream& stream, float value) {
    const bool sign = (value < 0.0f);
    const float absVal = std::abs(value);
    const uint32_t intVal = static_cast<uint32_t>(absVal);
    const uint32_t fracVal = static_cast<uint32_t>((absVal - static_cast<float>(intVal)) * 32.0f + 0.5f) & 0x1Fu;
    const bool hasInt = (intVal > 0);
    const bool hasFrac = (fracVal > 0);
    stream.WriteUBits(hasInt ? 1u : 0u, 1);
    stream.WriteUBits(hasFrac ? 1u : 0u, 1);
    if (!hasInt && !hasFrac) return;
    stream.WriteUBits(sign ? 1u : 0u, 1);
    if (hasInt) {
        stream.WriteUBits((intVal - 1u) & 0x3FFFu, 14);
    }
    if (hasFrac) {
        stream.WriteUBits(fracVal, 5);
    }
}

// Provenance: networksystem.dll @ 0x1800d9d20 (ReadBitVec3Normal)
Vector3_t ReadBitVec3Normal(CBitReadStream& stream, size_t bitCount) {
    const size_t bits = (bitCount > 0 && bitCount <= 32) ? bitCount : 11u;
    const float scale = 1.0f / static_cast<float>((1ULL << bits) - 1ULL);
    const bool hasX = (stream.ReadUBits(1) != 0);
    const bool hasY = (stream.ReadUBits(1) != 0);
    Vector3_t v{};
    if (hasX) {
        const bool signX = (stream.ReadUBits(1) != 0);
        v.x = static_cast<float>(stream.ReadUBits(bits)) * scale;
        if (signX) v.x = -v.x;
    }
    if (hasY) {
        const bool signY = (stream.ReadUBits(1) != 0);
        v.y = static_cast<float>(stream.ReadUBits(bits)) * scale;
        if (signY) v.y = -v.y;
    }
    const bool signZ = (stream.ReadUBits(1) != 0);
    const float xySq = v.x * v.x + v.y * v.y;
    v.z = (xySq < 1.0f) ? std::sqrt(1.0f - xySq) : 0.0f;
    if (signZ) v.z = -v.z;
    return v;
}

void WriteBitVec3Normal(CBitWriteStream& stream, const Vector3_t& v, size_t bitCount) {
    const size_t bits = (bitCount > 0 && bitCount <= 32) ? bitCount : 11u;
    const uint64_t maxSteps = (1ULL << bits) - 1ULL;
    const bool hasX = (std::abs(v.x) > 1e-6f);
    const bool hasY = (std::abs(v.y) > 1e-6f);
    stream.WriteUBits(hasX ? 1u : 0u, 1);
    stream.WriteUBits(hasY ? 1u : 0u, 1);
    if (hasX) {
        stream.WriteUBits(v.x < 0.0f ? 1u : 0u, 1);
        const float mag = std::clamp(std::abs(v.x), 0.0f, 1.0f);
        stream.WriteUBits(static_cast<uint32_t>(std::round(mag * static_cast<float>(maxSteps))), bits);
    }
    if (hasY) {
        stream.WriteUBits(v.y < 0.0f ? 1u : 0u, 1);
        const float mag = std::clamp(std::abs(v.y), 0.0f, 1.0f);
        stream.WriteUBits(static_cast<uint32_t>(std::round(mag * static_cast<float>(maxSteps))), bits);
    }
    stream.WriteUBits(v.z < 0.0f ? 1u : 0u, 1);
}

} // namespace

PropertyValue CEntityDeltaCodec::DecodeFieldValue(CBitReadStream& stream, const SerializedFieldInfo& fieldInfo) {
    const std::string& type = fieldInfo.varType;

    if (type == "bool") {
        return PropertyValue(stream.ReadUBits(1) != 0);
    }
    if (type == "uint8" || type == "int8") {
        return PropertyValue(stream.ReadUBits(8));
    }
    if (type == "uint16" || type == "int16") {
        return PropertyValue(stream.ReadUBits(16));
    }
    if (type == "uint32" || type == "int32") {
        return PropertyValue(stream.ReadUBits(32));
    }
    if (type == "uint64" || type == "int64") {
        const uint64_t low = stream.ReadUBits(32);
        const uint64_t high = stream.ReadUBits(32);
        return PropertyValue(static_cast<uint64_t>(low | (high << 32)));
    }
    if (type == "CUtlStringToken") {
        // Provenance: networksystem.dll @ 0x180234198 (32-bit hashcode)
        return PropertyValue(stream.ReadUBits(32));
    }
    if (type == "float32" || type == "float" || type == "CNetworkedQuantizedFloat") {
        return PropertyValue(ReadQuantizedFloatField(stream, fieldInfo));
    }
    if (type == "Vector" || type == "Vector3") {
        if (fieldInfo.fieldEncoder == "normal") {
            return PropertyValue(ReadBitVec3Normal(stream, static_cast<size_t>(std::max(0, fieldInfo.bitCount))));
        }
        if (fieldInfo.fieldEncoder == "coord") {
            Vector3_t v{};
            v.x = ReadBitCoord(stream);
            v.y = ReadBitCoord(stream);
            v.z = ReadBitCoord(stream);
            return PropertyValue(v);
        }
        Vector3_t v{};
        v.x = ReadQuantizedFloatField(stream, fieldInfo);
        v.y = ReadQuantizedFloatField(stream, fieldInfo);
        v.z = ReadQuantizedFloatField(stream, fieldInfo);
        return PropertyValue(v);
    }
    if (type == "QAngle") {
        // Provenance: networksystem.dll @ 0x1800dacb0
        QAngle_t a{};
        if (fieldInfo.bitCount > 0 && fieldInfo.bitCount < 32) {
            const auto bits = static_cast<size_t>(fieldInfo.bitCount);
            const float scale = 360.0f / static_cast<float>(1ULL << bits);
            a.pitch = static_cast<float>(stream.ReadUBits(bits)) * scale;
            a.yaw   = static_cast<float>(stream.ReadUBits(bits)) * scale;
            a.roll  = static_cast<float>(stream.ReadUBits(bits)) * scale;
        } else if (fieldInfo.bitCount == 0) {
            const bool hasPitch = (stream.ReadUBits(1) != 0);
            const bool hasYaw   = (stream.ReadUBits(1) != 0);
            const bool hasRoll  = (stream.ReadUBits(1) != 0);
            if (hasPitch) a.pitch = ReadBitCoord(stream);
            if (hasYaw)   a.yaw   = ReadBitCoord(stream);
            if (hasRoll)  a.roll  = ReadBitCoord(stream);
        } else {
            uint32_t rp = stream.ReadUBits(32);
            uint32_t ry = stream.ReadUBits(32);
            uint32_t rr = stream.ReadUBits(32);
            std::memcpy(&a.pitch, &rp, sizeof(float));
            std::memcpy(&a.yaw,   &ry, sizeof(float));
            std::memcpy(&a.roll,  &rr, sizeof(float));
        }
        return PropertyValue(a);
    }
    if (type == "CEntityHandle" || type == "CHandle") {
        return PropertyValue::FromHandle(stream.ReadUBits(32));
    }
    if (type == "CUtlString" || type == "string") {
        const uint32_t len = stream.ReadVarInt32();
        std::vector<uint8_t> strBytes(len);
        if (stream.ReadBytes(strBytes.data(), len)) {
            return PropertyValue(std::string(reinterpret_cast<char*>(strBytes.data()), len));
        }
        return PropertyValue(std::string{});
    }

    return PropertyValue(stream.ReadUBits(32));
}

void CEntityDeltaCodec::EncodeFieldValue(CBitWriteStream& stream, const SerializedFieldInfo& fieldInfo, const PropertyValue& val) {
    const std::string& type = fieldInfo.varType;

    if (type == "bool") {
        stream.WriteUBits(val.bVal ? 1 : 0, 1);
        return;
    }
    if (type == "uint8" || type == "int8") {
        stream.WriteUBits(val.u32Val & 0xFF, 8);
        return;
    }
    if (type == "uint16" || type == "int16") {
        stream.WriteUBits(val.u32Val & 0xFFFF, 16);
        return;
    }
    if (type == "uint32" || type == "int32" || type == "CUtlStringToken") {
        stream.WriteUBits(val.u32Val, 32);
        return;
    }
    if (type == "uint64" || type == "int64") {
        stream.WriteUBits(static_cast<uint32_t>(val.u64Val & 0xFFFFFFFF), 32);
        stream.WriteUBits(static_cast<uint32_t>(val.u64Val >> 32), 32);
        return;
    }
    if (type == "float32" || type == "float" || type == "CNetworkedQuantizedFloat") {
        WriteQuantizedFloatField(stream, fieldInfo, val.fVal);
        return;
    }
    if (type == "Vector" || type == "Vector3") {
        if (fieldInfo.fieldEncoder == "normal") {
            WriteBitVec3Normal(stream, val.vecVal, static_cast<size_t>(std::max(0, fieldInfo.bitCount)));
            return;
        }
        if (fieldInfo.fieldEncoder == "coord") {
            WriteBitCoord(stream, val.vecVal.x);
            WriteBitCoord(stream, val.vecVal.y);
            WriteBitCoord(stream, val.vecVal.z);
            return;
        }
        WriteQuantizedFloatField(stream, fieldInfo, val.vecVal.x);
        WriteQuantizedFloatField(stream, fieldInfo, val.vecVal.y);
        WriteQuantizedFloatField(stream, fieldInfo, val.vecVal.z);
        return;
    }
    if (type == "QAngle") {
        if (fieldInfo.bitCount > 0 && fieldInfo.bitCount < 32) {
            const auto bits = static_cast<size_t>(fieldInfo.bitCount);
            const uint64_t steps = 1ULL << bits;
            auto encAngle = [steps](float deg) -> uint32_t {
                float wrapped = std::fmod(deg, 360.0f);
                if (wrapped < 0.0f) wrapped += 360.0f;
                return static_cast<uint32_t>(std::round((wrapped / 360.0f) * static_cast<float>(steps))) & static_cast<uint32_t>(steps - 1ULL);
            };
            stream.WriteUBits(encAngle(val.angVal.pitch), bits);
            stream.WriteUBits(encAngle(val.angVal.yaw),   bits);
            stream.WriteUBits(encAngle(val.angVal.roll),  bits);
        } else if (fieldInfo.bitCount == 0) {
            const bool hasPitch = (val.angVal.pitch != 0.0f);
            const bool hasYaw   = (val.angVal.yaw   != 0.0f);
            const bool hasRoll  = (val.angVal.roll  != 0.0f);
            stream.WriteUBits(hasPitch ? 1u : 0u, 1);
            stream.WriteUBits(hasYaw   ? 1u : 0u, 1);
            stream.WriteUBits(hasRoll  ? 1u : 0u, 1);
            if (hasPitch) WriteBitCoord(stream, val.angVal.pitch);
            if (hasYaw)   WriteBitCoord(stream, val.angVal.yaw);
            if (hasRoll)  WriteBitCoord(stream, val.angVal.roll);
        } else {
            uint32_t rp = 0, ry = 0, rr = 0;
            std::memcpy(&rp, &val.angVal.pitch, sizeof(float));
            std::memcpy(&ry, &val.angVal.yaw,   sizeof(float));
            std::memcpy(&rr, &val.angVal.roll,  sizeof(float));
            stream.WriteUBits(rp, 32);
            stream.WriteUBits(ry, 32);
            stream.WriteUBits(rr, 32);
        }
        return;
    }
    if (type == "CEntityHandle" || type == "CHandle") {
        stream.WriteUBits(val.handleVal, 32);
        return;
    }
    if (type == "CUtlString" || type == "string") {
        stream.WriteVarInt32(static_cast<uint32_t>(val.strVal.size()));
        stream.WriteBytes(reinterpret_cast<const uint8_t*>(val.strVal.data()), val.strVal.size());
        return;
    }

    stream.WriteUBits(val.u32Val, 32);
}

bool CEntityDeltaCodec::DecodeSingleEntity(CBitReadStream& stream, const EntityDeltaHeader& header, int32_t baselineIndex) {
    if (header.updateType == EntityUpdateType::Preserve) {
        return true;
    }

    if (header.updateType == EntityUpdateType::LeavePVS) {
        auto it = m_ActiveEntities.find(header.entityIndex);
        if (it != m_ActiveEntities.end()) {
            it->second.m_bDormant = true;
        }
        return true;
    }

    if (header.updateType == EntityUpdateType::Delete) {
        m_ActiveEntities.erase(header.entityIndex);
        return true;
    }

    CEntitySnapshot* pEntity = nullptr;

    if (header.updateType == EntityUpdateType::EnterPVS) {
        auto& ent = m_ActiveEntities[header.entityIndex];
        ent.m_nEntityIndex = header.entityIndex;
        ent.m_nClassId = header.classId;
        ent.m_nSerialNumber = header.serialNumber;
        ent.m_bActive = true;
        ent.m_bDormant = false;

        if (baselineIndex >= 0) {
            const auto* pBaseline = m_BaselineStorage.GetBaseline(static_cast<uint32_t>(baselineIndex), header.entityIndex);
            if (pBaseline) {
                ent.m_Properties = *pBaseline;
            }
        }
        pEntity = &ent;
    } else {
        auto it = m_ActiveEntities.find(header.entityIndex);
        if (it == m_ActiveEntities.end()) {
            return false;
        }
        pEntity = &it->second;
        pEntity->m_bDormant = false;
    }

    const auto* pSerializer = GetSerializer(pEntity->m_nClassId);
    if (!pSerializer) {
        return false;
    }

    // Decode changed field paths from bitstream using 40-op Huffman VM
    const std::vector<FieldPath> fieldPaths = CFlattenedSerializer::DecodeFieldPaths(stream);
    const auto& serializerFields = pSerializer->GetFields();

    for (const auto& fp : fieldPaths) {
        if (fp.path.empty()) continue;

        const auto fieldIdx = static_cast<size_t>(fp.path[0]);
        if (fieldIdx >= serializerFields.size()) {
            continue;
        }

        const auto& fieldInfo = serializerFields[fieldIdx];
        const PropertyValue newVal = DecodeFieldValue(stream, fieldInfo);

        PropertyValue oldVal;
        auto propIt = pEntity->m_Properties.find(fieldInfo.varName);
        if (propIt != pEntity->m_Properties.end()) {
            oldVal = propIt->second;
        }

        pEntity->m_Properties[fieldInfo.varName] = newVal;
        pEntity->m_DirtyBitmask.Set(fieldIdx);

        if (oldVal != newVal) {
            m_Dispatcher.Dispatch(header.entityIndex, fieldInfo.varName, fp, oldVal, newVal);
        }
    }

    return true;
}

bool CEntityDeltaCodec::DecodePacketEntities(const sdk::CSVCMsg_PacketEntities& msg,
                                            const uint8_t* pPayloadData,
                                            size_t nPayloadBytes) {
    if (!pPayloadData || nPayloadBytes == 0) {
        return false;
    }

    m_nServerTick = msg.server_tick;
    CBitReadStream stream(pPayloadData, nPayloadBytes, true);

    const int32_t totalUpdated = msg.updated_entries;
    const bool isDelta = !msg.pending_full_frame && msg.legacy_is_delta;
    const int32_t baselineIdx = msg.baseline;

    uint32_t currentEntityIndex = 0;
    int32_t entriesRead = 0;

    while (entriesRead < totalUpdated && !stream.HasOverflowed() && stream.GetBitsRead() < stream.GetTotalBits()) {
        const EntityDeltaHeader header = ReadEntityHeader(stream, currentEntityIndex, isDelta);
        currentEntityIndex = header.entityIndex;

        if (!DecodeSingleEntity(stream, header, baselineIdx)) {
            return false;
        }
        entriesRead++;
    }

    if (msg.update_baseline && baselineIdx >= 0) {
        for (const auto& [idx, ent] : m_ActiveEntities) {
            m_BaselineStorage.SetBaseline(static_cast<uint32_t>(baselineIdx), idx, ent.m_Properties);
        }
    }

    return true;
}

bool CEntityDeltaCodec::EncodePacketEntities(const std::vector<uint32_t>& updatedEntityIndices,
                                            bool isDelta,
                                            int32_t deltaFrom,
                                            int32_t baselineIndex,
                                            sdk::CSVCMsg_PacketEntities& outMsg,
                                            CBitWriteStream& outStream) {
    outMsg.delta_from = deltaFrom;
    outMsg.baseline = baselineIndex;
    outMsg.legacy_is_delta = isDelta;
    outMsg.pending_full_frame = !isDelta;
    outMsg.updated_entries = static_cast<int32_t>(updatedEntityIndices.size());
    outMsg.server_tick = m_nServerTick;

    uint32_t prevEntityIndex = 0;

    FieldPathHuffmanCodec huffCodec;
    FieldPathStreamEngine fpEngine(huffCodec);

    for (uint32_t entIdx : updatedEntityIndices) {
        auto it = m_ActiveEntities.find(entIdx);
        if (it == m_ActiveEntities.end()) continue;

        const auto& ent = it->second;
        EntityDeltaHeader header;
        header.entityIndex = entIdx;
        header.classId = ent.m_nClassId;
        header.serialNumber = ent.m_nSerialNumber;
        header.updateType = isDelta ? EntityUpdateType::DeltaUpdate : EntityUpdateType::EnterPVS;

        WriteEntityHeader(outStream, header, prevEntityIndex, isDelta);
        prevEntityIndex = entIdx;

        const auto* pSerializer = GetSerializer(ent.m_nClassId);
        if (!pSerializer) continue;

        const auto& fields = pSerializer->GetFields();

        // Collect changed field paths
        std::vector<size_t> changedIndices;
        std::vector<FieldPath> pathsToEmit;

        for (size_t i = 0; i < fields.size(); ++i) {
            if (!ent.m_DirtyBitmask.IsSet(i) && isDelta) continue;

            const auto& fInfo = fields[i];
            if (!ent.m_Properties.contains(fInfo.varName)) continue;

            changedIndices.push_back(i);
            pathsToEmit.push_back(FieldPath{static_cast<int32_t>(i)});
        }

        // Phase 1: Emit all Huffman FieldPaths using the 40-operation VM
        BitWriter bw;
        fpEngine.WriteFieldPaths(bw, pathsToEmit);

        for (size_t b = 0; b < bw.GetBitPosition(); ++b) {
            bool bit = (bw.GetData()[b / 8] >> (b % 8)) & 1;
            outStream.WriteUBits(bit ? 1 : 0, 1);
        }

        // Phase 2: Encode property values in order of changed field paths
        for (size_t idx : changedIndices) {
            const auto& fInfo = fields[idx];
            auto pIt = ent.m_Properties.find(fInfo.varName);
            if (pIt != ent.m_Properties.end()) {
                EncodeFieldValue(outStream, fInfo, pIt->second);
            }
        }
    }

    return true;
}

} // namespace cs2::networksystem
