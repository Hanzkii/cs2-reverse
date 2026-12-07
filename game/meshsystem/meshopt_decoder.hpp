#pragma once

// ============================================================================
// Source 2 Clean-Room MeshOptimizer Vertex (0xA0/0xA1) & Index (0xE0/0xE1) Decoder
// Implements the standard meshoptimizer v0/v1 bitstream decoding for MVTX/MIDX.
// Provenance: meshsystem.dll @ 0x18012b970 (meshopt_decodeIndexBuffer)
// ============================================================================

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace cs2::meshsystem::meshopt {

namespace detail {

inline std::uint32_t ReadVByte(const std::uint8_t*& p, const std::uint8_t* end) noexcept {
    if (p >= end) return 0;
    std::uint8_t lead = *p++;
    if (lead < 128) return lead;
    std::uint32_t res = lead & 127U;
    std::uint32_t shift = 7;
    while (p < end) {
        std::uint8_t b = *p++;
        res |= static_cast<std::uint32_t>(b & 127U) << shift;
        if (b < 128) break;
        shift += 7;
    }
    return res;
}

inline std::uint32_t Unzigzag32(std::uint32_t v) noexcept {
    return (v >> 1) ^ (~(v & 1U) + 1U);
}

template <typename T>
inline T Unzigzag(T v) noexcept {
    return static_cast<T>((v >> 1) ^ (~(v & T(1)) + T(1)));
}

inline std::uint32_t Rotate32(std::uint32_t v, int r) noexcept {
    return (r == 0) ? v : ((v << r) | (v >> (32 - r)));
}

inline std::uint32_t DecodeIndex(const std::uint8_t*& p, const std::uint8_t* end, std::uint32_t& last) noexcept {
    std::uint32_t v = ReadVByte(p, end);
    std::uint32_t d = Unzigzag32(v);
    last += d;
    return last;
}

inline const std::uint8_t* DecodeBytesGroup(const std::uint8_t* data, const std::uint8_t* end,
                                            std::uint8_t* buffer, int bits) noexcept {
    auto nextVal = [&](std::uint8_t& byte, int b, const std::uint8_t*& data_var) -> std::uint8_t {
        std::uint8_t enc = static_cast<std::uint8_t>(byte >> (8 - b));
        byte = static_cast<std::uint8_t>(byte << b);
        if (enc == static_cast<std::uint8_t>((1 << b) - 1)) {
            return (data_var < end) ? *data_var++ : 0;
        }
        return enc;
    };

    switch (bits) {
    case 0:
        std::memset(buffer, 0, 16);
        return data;
    case 1: {
        if (data + 2 > end) return nullptr;
        const std::uint8_t* data_var = data + 2;
        for (int g = 0; g < 2; ++g) {
            std::uint8_t byte = *data++;
            byte = static_cast<std::uint8_t>((((static_cast<std::uint64_t>(byte) * 0x80200802ULL) & 0x0884422110ULL) * 0x0101010101ULL) >> 32);
            for (int k = 0; k < 8; ++k) *buffer++ = nextVal(byte, 1, data_var);
        }
        return data_var;
    }
    case 2: {
        if (data + 4 > end) return nullptr;
        const std::uint8_t* data_var = data + 4;
        for (int g = 0; g < 4; ++g) {
            std::uint8_t byte = *data++;
            for (int k = 0; k < 4; ++k) *buffer++ = nextVal(byte, 2, data_var);
        }
        return data_var;
    }
    case 4: {
        if (data + 8 > end) return nullptr;
        const std::uint8_t* data_var = data + 8;
        for (int g = 0; g < 8; ++g) {
            std::uint8_t byte = *data++;
            for (int k = 0; k < 2; ++k) *buffer++ = nextVal(byte, 4, data_var);
        }
        return data_var;
    }
    case 8:
        if (data + 16 > end) return nullptr;
        std::memcpy(buffer, data, 16);
        return data + 16;
    default:
        return nullptr;
    }
}

inline const std::uint8_t* DecodeBytes(const std::uint8_t* data, const std::uint8_t* end,
                                       std::uint8_t* buffer, std::size_t buffer_size_aligned,
                                       const int* bits_table) noexcept {
    const std::size_t header_size = ((buffer_size_aligned / 16) + 3) / 4;
    if (data + header_size > end) return nullptr;

    const std::uint8_t* header = data;
    data += header_size;

    for (std::size_t i = 0; i < buffer_size_aligned; i += 16) {
        const std::size_t header_offset = i / 16;
        const int bitsk = (header[header_offset / 4] >> ((header_offset % 4) * 2)) & 3;
        data = DecodeBytesGroup(data, end, buffer + i, bits_table[bitsk]);
        if (!data) return nullptr;
    }
    return data;
}

template <typename T, bool Xor>
inline void DecodeDeltas4(const std::uint8_t* buffer, std::uint8_t* transposed,
                          std::size_t vertex_count, std::size_t vertex_size,
                          const std::uint8_t* last_vertex, int rot) noexcept {
    for (std::size_t k = 0; k < 4; k += sizeof(T)) {
        std::size_t vertex_offset = k;

        T p = 0;
        for (std::size_t j = 0; j < sizeof(T); ++j) {
            p |= static_cast<T>(last_vertex[j]) << (8 * j);
        }

        for (std::size_t i = 0; i < vertex_count; ++i) {
            T v = 0;
            for (std::size_t j = 0; j < sizeof(T); ++j) {
                v |= static_cast<T>(buffer[i + vertex_count * j]) << (8 * j);
            }

            if constexpr (Xor) {
                v = static_cast<T>(Rotate32(static_cast<std::uint32_t>(v), rot)) ^ p;
            } else {
                v = static_cast<T>(Unzigzag<T>(v) + p);
            }

            for (std::size_t j = 0; j < sizeof(T); ++j) {
                transposed[vertex_offset + j] = static_cast<std::uint8_t>(v >> (j * 8));
            }
            p = v;
            vertex_offset += vertex_size;
        }

        buffer += vertex_count * sizeof(T);
        last_vertex += sizeof(T);
    }
}

} // namespace detail

inline bool DecodeIndexBuffer(std::span<const std::uint8_t> src,
                              std::size_t index_count,
                              std::size_t index_size,
                              std::vector<std::uint32_t>& out_indices) {
    out_indices.clear();
    if (index_count == 0) return true;
    if ((index_count % 3) != 0 || src.size() < 17) return false;
    if (index_size != 2 && index_size != 4) return false;

    const std::uint8_t header = src[0];
    if ((header & 0xF0U) != 0xE0U) return false;
    const std::uint8_t version = header & 0x0FU;
    if (version > 1) return false;

    const std::size_t tri_count = index_count / 3;
    if (1 + tri_count + 16 > src.size()) return false;

    const std::uint8_t* code = src.data() + 1;
    const std::uint8_t* data = code + tri_count;
    const std::uint8_t* data_end = src.data() + src.size() - 16;
    const std::uint8_t* codeaux_table = data_end;

    std::array<std::pair<std::uint32_t, std::uint32_t>, 16> edgefifo;
    edgefifo.fill({0xFFFFFFFFU, 0xFFFFFFFFU});
    std::array<std::uint32_t, 16> vertexfifo;
    vertexfifo.fill(0xFFFFFFFFU);

    std::size_t edgefifo_off = 0;
    std::size_t vertexfifo_off = 0;
    std::uint32_t next = 0;
    std::uint32_t last = 0;

    auto push_edge = [&](std::uint32_t a, std::uint32_t b) {
        edgefifo[edgefifo_off] = {a, b};
        edgefifo_off = (edgefifo_off + 1) & 15;
    };
    auto push_vert = [&](std::uint32_t v) {
        vertexfifo[vertexfifo_off] = v;
        vertexfifo_off = (vertexfifo_off + 1) & 15;
    };

    const std::uint32_t fec_limit = (version == 0) ? 15U : 13U;
    out_indices.resize(index_count);

    for (std::size_t i = 0; i < tri_count; ++i) {
        const std::uint8_t codetri = code[i];
        if (codetri < 0xF0U) {
            const std::uint8_t fe = codetri >> 4;
            const auto [a, b] = edgefifo[(edgefifo_off - 1 - fe) & 15];
            const std::uint8_t fec = codetri & 15U;

            std::uint32_t c = 0;
            if (fec < fec_limit) {
                if (fec == 0) {
                    c = next++;
                    push_vert(c);
                } else {
                    c = vertexfifo[(vertexfifo_off - 1 - fec) & 15];
                }
            } else {
                if (fec == 15) {
                    c = detail::DecodeIndex(data, data_end, last);
                } else {
                    const std::int32_t delta = static_cast<std::int32_t>(fec) - static_cast<std::int32_t>(fec ^ 3U);
                    last = static_cast<std::uint32_t>(static_cast<std::int32_t>(last) + delta);
                    c = last;
                }
                push_vert(c);
            }

            push_edge(c, b);
            push_edge(a, c);

            out_indices[i * 3 + 0] = a;
            out_indices[i * 3 + 1] = b;
            out_indices[i * 3 + 2] = c;
        } else {
            std::uint8_t codeaux = 0;
            if (codetri < 0xFEU) {
                codeaux = codeaux_table[codetri & 15U];
            } else {
                if (data >= data_end) return false;
                codeaux = *data++;
            }

            const std::uint8_t feb = codeaux >> 4;
            const std::uint8_t fec = codeaux & 15U;

            if (codetri >= 0xFEU && codeaux == 0) next = 0;

            std::uint32_t a = (codetri == 0xFFU) ? 0U : next++;
            std::uint32_t b = (feb == 0) ? next++ : vertexfifo[(vertexfifo_off - feb) & 15];
            std::uint32_t c = (fec == 0) ? next++ : vertexfifo[(vertexfifo_off - fec) & 15];

            if (codetri == 0xFFU) a = detail::DecodeIndex(data, data_end, last);
            if (feb == 15) b = detail::DecodeIndex(data, data_end, last);
            if (fec == 15) c = detail::DecodeIndex(data, data_end, last);

            push_vert(a);
            if (feb == 0 || feb == 15) push_vert(b);
            if (fec == 0 || fec == 15) push_vert(c);

            push_edge(b, a);
            push_edge(c, b);
            push_edge(a, c);

            out_indices[i * 3 + 0] = a;
            out_indices[i * 3 + 1] = b;
            out_indices[i * 3 + 2] = c;
        }
    }

    return true;
}

inline bool DecodeVertexBuffer(std::span<const std::uint8_t> src,
                               std::size_t vertex_count,
                               std::size_t vertex_size,
                               std::vector<std::uint8_t>& out_vertices) {
    out_vertices.clear();
    if (vertex_count == 0) return true;
    if (vertex_size == 0 || (vertex_size % 4) != 0 || vertex_size > 256) return false;

    const std::uint8_t header = src.empty() ? 0 : src[0];
    if ((header & 0xF0U) != 0xA0U) return false;
    const int version = header & 0x0FU;
    if (version > 1) return false;

    const std::size_t tail_size = vertex_size + (version == 0 ? 0 : vertex_size / 4);
    if (src.size() < 1 + tail_size) return false;

    const std::uint8_t* data = src.data() + 1;
    const std::uint8_t* tail = src.data() + src.size() - tail_size;
    const std::uint8_t* data_end = tail;
    const std::uint8_t* channels = tail + vertex_size;

    out_vertices.resize(vertex_count * vertex_size);

    std::size_t block_size = (8192 / vertex_size) & ~std::size_t(15);
    if (block_size > 256) block_size = 256;
    if (block_size == 0) block_size = 16;

    static constexpr int kBitsV0[4] = {0, 2, 4, 8};
    static constexpr int kBitsV1[5] = {0, 1, 2, 4, 8};

    std::array<std::uint8_t, 256> last_vertex{};
    std::memcpy(last_vertex.data(), tail, vertex_size);

    std::vector<std::uint8_t> buffer((block_size + 16) * 4);

    for (std::size_t offset = 0; offset < vertex_count; offset += block_size) {
        const std::size_t count = std::min(block_size, vertex_count - offset);
        const std::size_t count_aligned = (count + 15) & ~std::size_t(15);

        const std::size_t control_size = (version == 0) ? 0 : (vertex_size / 4);
        if (data + control_size > data_end) return false;
        const std::uint8_t* control = data;
        data += control_size;

        std::uint8_t* target = out_vertices.data() + offset * vertex_size;

        for (std::size_t k = 0; k < vertex_size; k += 4) {
            const std::uint8_t ctrl_byte = (version == 0) ? 0 : control[k / 4];

            for (std::size_t j = 0; j < 4; ++j) {
                const int ctrl = (ctrl_byte >> (j * 2)) & 3;
                std::uint8_t* dst_chan = buffer.data() + j * count;

                if (ctrl == 3) {
                    if (data + count > data_end) return false;
                    std::memcpy(dst_chan, data, count);
                    data += count;
                } else if (ctrl == 2) {
                    std::memset(dst_chan, 0, count);
                } else {
                    std::vector<std::uint8_t> tmp(count_aligned);
                    data = detail::DecodeBytes(data, data_end, tmp.data(), count_aligned,
                                               version == 0 ? kBitsV0 : (kBitsV1 + ctrl));
                    if (!data) return false;
                    std::memcpy(dst_chan, tmp.data(), count);
                }
            }

            const std::uint8_t channel = (version == 0) ? 0 : channels[k / 4];
            switch (channel & 3) {
            case 0:
                detail::DecodeDeltas4<std::uint8_t, false>(buffer.data(), target + k, count, vertex_size, last_vertex.data() + k, 0);
                break;
            case 1:
                detail::DecodeDeltas4<std::uint16_t, false>(buffer.data(), target + k, count, vertex_size, last_vertex.data() + k, 0);
                break;
            case 2:
                detail::DecodeDeltas4<std::uint32_t, true>(buffer.data(), target + k, count, vertex_size, last_vertex.data() + k, (32 - (channel >> 4)) & 31);
                break;
            default:
                return false;
            }
        }

        std::memcpy(last_vertex.data(), target + vertex_size * (count - 1), vertex_size);
    }

    return true;
}

} // namespace cs2::meshsystem::meshopt

namespace cs2::resourcesystem {
namespace meshopt = cs2::meshsystem::meshopt;
} // namespace cs2::resourcesystem
