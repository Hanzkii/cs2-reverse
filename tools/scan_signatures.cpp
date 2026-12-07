// scan_signatures.cpp - Native C++20 Multi-Threaded Source 2 Signature Scanner
// Zero external dependencies; compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

namespace fs = std::filesystem;

namespace {

// ============================================================================
// Minimal Lossless JSON Value (preserves key order for --update-db)
// ============================================================================
struct JsonVal {
    enum Type { Null, Bool, Int, Double, Str, Array, Object } type = Null;
    bool bval = false;
    int64_t ival = 0;
    double dval = 0.0;
    std::string sval;
    std::vector<JsonVal> arr;
    std::vector<std::pair<std::string, JsonVal>> obj;

    JsonVal* Find(std::string_view key) noexcept {
        if (type != Object) return nullptr;
        for (auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
    const JsonVal* Find(std::string_view key) const noexcept {
        if (type != Object) return nullptr;
        for (const auto& kv : obj) {
            if (kv.first == key) return &kv.second;
        }
        return nullptr;
    }
    void SetString(std::string_view key, std::string val) {
        if (auto* p = Find(key)) {
            p->type = Str;
            p->sval = std::move(val);
        } else {
            JsonVal v;
            v.type = Str;
            v.sval = std::move(val);
            obj.emplace_back(std::string(key), std::move(v));
        }
    }
    void SetInt(std::string_view key, int64_t val) {
        if (auto* p = Find(key)) {
            p->type = Int;
            p->ival = val;
        } else {
            JsonVal v;
            v.type = Int;
            v.ival = val;
            obj.emplace_back(std::string(key), std::move(v));
        }
    }
    std::string GetStr(std::string_view key, std::string_view def = "") const {
        const auto* p = Find(key);
        return (p && p->type == Str) ? p->sval : std::string(def);
    }
};

class JsonParser {
public:
    explicit JsonParser(std::string_view src) : s_(src) {}

    bool Parse(JsonVal& out) {
        SkipWs();
        return ParseValue(out);
    }

private:
    std::string_view s_;
    size_t pos_ = 0;

    void SkipWs() noexcept {
        while (pos_ < s_.size()) {
            const char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') ++pos_;
            else break;
        }
    }

    bool ParseString(std::string& out) {
        if (pos_ >= s_.size() || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < s_.size()) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c == '\\') {
                if (pos_ >= s_.size()) return false;
                char esc = s_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > s_.size()) return false;
                        uint32_t cp = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = s_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(h - 'A' + 10);
                            else return false;
                        }
                        if (cp < 0x80) {
                            out.push_back(static_cast<char>(cp));
                        } else if (cp < 0x800) {
                            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                        break;
                    }
                    default: out.push_back(esc); break;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool ParseValue(JsonVal& out) {
        SkipWs();
        if (pos_ >= s_.size()) return false;
        const char c = s_[pos_];
        if (c == '"') {
            out.type = JsonVal::Str;
            return ParseString(out.sval);
        }
        if (c == '{') {
            out.type = JsonVal::Object;
            ++pos_;
            SkipWs();
            if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
            while (pos_ < s_.size()) {
                SkipWs();
                std::string key;
                if (!ParseString(key)) return false;
                SkipWs();
                if (pos_ >= s_.size() || s_[pos_] != ':') return false;
                ++pos_;
                JsonVal val;
                if (!ParseValue(val)) return false;
                out.obj.emplace_back(std::move(key), std::move(val));
                SkipWs();
                if (pos_ < s_.size() && s_[pos_] == ',') { ++pos_; continue; }
                if (pos_ < s_.size() && s_[pos_] == '}') { ++pos_; return true; }
                return false;
            }
            return false;
        }
        if (c == '[') {
            out.type = JsonVal::Array;
            ++pos_;
            SkipWs();
            if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
            while (pos_ < s_.size()) {
                JsonVal val;
                if (!ParseValue(val)) return false;
                out.arr.push_back(std::move(val));
                SkipWs();
                if (pos_ < s_.size() && s_[pos_] == ',') { ++pos_; continue; }
                if (pos_ < s_.size() && s_[pos_] == ']') { ++pos_; return true; }
                return false;
            }
            return false;
        }
        if (c == 't' && s_.substr(pos_, 4) == "true") {
            out.type = JsonVal::Bool; out.bval = true; pos_ += 4; return true;
        }
        if (c == 'f' && s_.substr(pos_, 5) == "false") {
            out.type = JsonVal::Bool; out.bval = false; pos_ += 5; return true;
        }
        if (c == 'n' && s_.substr(pos_, 4) == "null") {
            out.type = JsonVal::Null; pos_ += 4; return true;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            size_t start = pos_;
            bool isFloat = false;
            if (s_[pos_] == '-') ++pos_;
            while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
            if (pos_ < s_.size() && s_[pos_] == '.') {
                isFloat = true;
                ++pos_;
                while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
            }
            if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
                isFloat = true;
                ++pos_;
                if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
                while (pos_ < s_.size() && s_[pos_] >= '0' && s_[pos_] <= '9') ++pos_;
            }
            std::string numStr(s_.substr(start, pos_ - start));
            if (isFloat) {
                out.type = JsonVal::Double;
                out.dval = std::strtod(numStr.c_str(), nullptr);
            } else {
                out.type = JsonVal::Int;
                out.ival = std::strtoll(numStr.c_str(), nullptr, 10);
            }
            return true;
        }
        return false;
    }
};

void WriteEscapedJsonStr(std::ostream& os, std::string_view s) {
    os << '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': os << "\\\""; break;
            case '\\': os << "\\\\"; break;
            case '\b': os << "\\b"; break;
            case '\f': os << "\\f"; break;
            case '\n': os << "\\n"; break;
            case '\r': os << "\\r"; break;
            case '\t': os << "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    os << buf;
                } else {
                    os << static_cast<char>(c);
                }
                break;
        }
    }
    os << '"';
}

void WriteJson(std::ostream& os, const JsonVal& v, int indent = 0) {
    auto pad = [&](int n) {
        for (int i = 0; i < n; ++i) os << ' ';
    };
    switch (v.type) {
        case JsonVal::Null: os << "null"; break;
        case JsonVal::Bool: os << (v.bval ? "true" : "false"); break;
        case JsonVal::Int: os << v.ival; break;
        case JsonVal::Double: os << v.dval; break;
        case JsonVal::Str: WriteEscapedJsonStr(os, v.sval); break;
        case JsonVal::Array: {
            if (v.arr.empty()) { os << "[]"; break; }
            os << "[\n";
            for (size_t i = 0; i < v.arr.size(); ++i) {
                pad(indent + 2);
                WriteJson(os, v.arr[i], indent + 2);
                if (i + 1 < v.arr.size()) os << ',';
                os << '\n';
            }
            pad(indent);
            os << ']';
            break;
        }
        case JsonVal::Object: {
            if (v.obj.empty()) { os << "{}"; break; }
            os << "{\n";
            for (size_t i = 0; i < v.obj.size(); ++i) {
                pad(indent + 2);
                WriteEscapedJsonStr(os, v.obj[i].first);
                os << ": ";
                WriteJson(os, v.obj[i].second, indent + 2);
                if (i + 1 < v.obj.size()) os << ',';
                os << '\n';
            }
            pad(indent);
            os << '}';
            break;
        }
    }
}

// ============================================================================
// Minimal PE64 File Loader & Offset->VA Mapper
// ============================================================================
struct PESection {
    uint32_t virtualAddr = 0;
    uint32_t virtualSize = 0;
    uint32_t rawOffset = 0;
    uint32_t rawSize = 0;
};

struct PEBinary {
    std::string filename;
    uint64_t imageBase = 0;
    std::vector<uint8_t> data;
    std::vector<PESection> sections;

    bool Load(const fs::path& path) {
        filename = path.filename().string();
        std::ifstream ifs(path, std::ios::binary | std::ios::ate);
        if (!ifs) return false;
        const auto sz = static_cast<size_t>(ifs.tellg());
        if (sz < 0x100) return false;
        ifs.seekg(0);
        data.resize(sz);
        if (!ifs.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(sz))) return false;

        if (data[0] != 'M' || data[1] != 'Z') return false;
        uint32_t e_lfanew = 0;
        std::memcpy(&e_lfanew, data.data() + 0x3C, 4);
        if (static_cast<size_t>(e_lfanew) + 24 > sz) return false;
        if (std::memcmp(data.data() + e_lfanew, "PE\0\0", 4) != 0) return false;

        uint16_t numSections = 0;
        uint16_t optHdrSize = 0;
        std::memcpy(&numSections, data.data() + e_lfanew + 6, 2);
        std::memcpy(&optHdrSize, data.data() + e_lfanew + 20, 2);

        const size_t optStart = static_cast<size_t>(e_lfanew) + 24;
        if (optStart + optHdrSize > sz || optHdrSize < 32) return false;
        uint16_t magic = 0;
        std::memcpy(&magic, data.data() + optStart, 2);
        if (magic == 0x20B) { // PE32+
            std::memcpy(&imageBase, data.data() + optStart + 24, 8);
        } else {
            uint32_t ib32 = 0;
            std::memcpy(&ib32, data.data() + optStart + 28, 4);
            imageBase = ib32;
        }

        const size_t secTable = optStart + optHdrSize;
        sections.reserve(numSections);
        for (uint16_t i = 0; i < numSections; ++i) {
            const size_t off = secTable + static_cast<size_t>(i) * 40;
            if (off + 40 > sz) break;
            PESection s{};
            std::memcpy(&s.virtualSize, data.data() + off + 8, 4);
            std::memcpy(&s.virtualAddr, data.data() + off + 12, 4);
            std::memcpy(&s.rawSize,     data.data() + off + 16, 4);
            std::memcpy(&s.rawOffset,   data.data() + off + 20, 4);
            sections.push_back(s);
        }
        return true;
    }

    uint64_t OffsetToVA(uint32_t fileOff) const noexcept {
        for (const auto& s : sections) {
            const uint32_t span = std::max(s.rawSize, s.virtualSize);
            if (fileOff >= s.rawOffset && fileOff < s.rawOffset + s.rawSize &&
                (fileOff - s.rawOffset) < span) {
                return imageBase + s.virtualAddr + (fileOff - s.rawOffset);
            }
        }
        return 0;
    }
};

// ============================================================================
// Compiled Signature Pattern + Multi-Threaded 20-bit Hash Index Scanner
// ============================================================================
struct ByteCheck {
    uint16_t offset;
    uint8_t value;
};

struct CompiledSig {
    size_t jsonIndex = 0;
    uint32_t patLen = 0;
    uint32_t anchorOff = 0;
    uint32_t anchorLen = 0;
    uint32_t anchorU32 = 0;
    std::vector<ByteCheck> checks;
    bool valid = true;
};

bool CompilePattern(std::string_view patStr, CompiledSig& out) {
    std::vector<int> parsed;
    parsed.reserve(64);
    size_t i = 0;
    while (i < patStr.size()) {
        while (i < patStr.size() && std::isspace(static_cast<unsigned char>(patStr[i]))) ++i;
        if (i >= patStr.size()) break;
        size_t start = i;
        while (i < patStr.size() && !std::isspace(static_cast<unsigned char>(patStr[i]))) ++i;
        std::string_view tok = patStr.substr(start, i - start);
        if (tok == "?" || tok == "??") {
            parsed.push_back(-1);
        } else {
            if (tok.size() > 2) return false;
            unsigned int val = 0;
            for (char ch : tok) {
                val <<= 4;
                if (ch >= '0' && ch <= '9') val |= static_cast<unsigned int>(ch - '0');
                else if (ch >= 'a' && ch <= 'f') val |= static_cast<unsigned int>(ch - 'a' + 10);
                else if (ch >= 'A' && ch <= 'F') val |= static_cast<unsigned int>(ch - 'A' + 10);
                else return false;
            }
            parsed.push_back(static_cast<int>(val));
        }
    }
    if (parsed.empty()) return false;
    out.patLen = static_cast<uint32_t>(parsed.size());

    uint32_t bestOff = 0, bestLen = 0, curOff = 0, curLen = 0;
    for (uint32_t k = 0; k < out.patLen; ++k) {
        if (parsed[k] >= 0) {
            if (curLen == 0) curOff = k;
            ++curLen;
            if (curLen > bestLen) {
                bestOff = curOff;
                bestLen = curLen;
            }
        } else {
            curLen = 0;
        }
    }
    out.anchorOff = bestOff;
    out.anchorLen = bestLen;
    if (bestLen >= 4) {
        out.anchorU32 = static_cast<uint32_t>(parsed[bestOff]) |
                        (static_cast<uint32_t>(parsed[bestOff + 1]) << 8) |
                        (static_cast<uint32_t>(parsed[bestOff + 2]) << 16) |
                        (static_cast<uint32_t>(parsed[bestOff + 3]) << 24);
    }
    out.checks.clear();
    for (uint32_t k = 0; k < out.patLen; ++k) {
        if (parsed[k] < 0) continue;
        if (bestLen >= 4 && k >= bestOff && k < bestOff + 4) continue;
        out.checks.push_back({static_cast<uint16_t>(k), static_cast<uint8_t>(parsed[k])});
    }
    return true;
}

inline uint32_t HashU32_20(uint32_t v) noexcept {
    return ((v * 2654435761u) >> 12) & 0xFFFFFu;
}

struct ScanResult {
    size_t jsonIndex = 0;
    std::string id;
    std::string name;
    std::string binary;
    std::string category;
    std::string baselineRvaStr;
    std::string pattern;
    std::string description;
    std::string status;
    uint32_t matches = 0;
    bool hasCurr = false;
    uint64_t currRva = 0;
    uint64_t currVa = 0;
    int64_t deltaBytes = 0;
    std::string deltaStr = "N/A";
};

std::string FormatHex32(uint64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "0x%08llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

std::string FormatHex36(uint64_t v) {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "0x%09llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

std::string FormatDelta(int64_t d) {
    char buf[32];
    if (d > 0) std::snprintf(buf, sizeof(buf), "+0x%llx", static_cast<unsigned long long>(d));
    else if (d < 0) std::snprintf(buf, sizeof(buf), "-0x%llx", static_cast<unsigned long long>(-d));
    else return "+0x0";
    return std::string(buf);
}

std::string LowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

std::vector<ScanResult> ScanPE(const PEBinary& pe, const std::vector<JsonVal>& allSigs,
                               const std::vector<size_t>& sigIndices, unsigned numThreads) {
    const size_t nSigs = sigIndices.size();
    std::vector<ScanResult> results(nSigs);
    if (nSigs == 0) return results;

    std::vector<CompiledSig> compiled(nSigs);
    std::vector<size_t> indexedSigs;
    std::vector<size_t> fallbackSigs;
    indexedSigs.reserve(nSigs);

    for (size_t i = 0; i < nSigs; ++i) {
        const auto& s = allSigs[sigIndices[i]];
        auto& r = results[i];
        r.jsonIndex = sigIndices[i];
        r.id = s.GetStr("id");
        r.name = s.GetStr("name");
        r.binary = pe.filename;
        r.category = s.GetStr("category");
        r.baselineRvaStr = s.GetStr("baseline_rva", "0x0");
        r.pattern = s.GetStr("pattern");
        r.description = s.GetStr("description");

        compiled[i].jsonIndex = sigIndices[i];
        if (!CompilePattern(r.pattern, compiled[i])) {
            compiled[i].valid = false;
            r.status = "PATTERN_ERROR";
        } else if (compiled[i].anchorLen >= 4) {
            indexedSigs.push_back(i);
        } else {
            fallbackSigs.push_back(i);
        }
    }

    // Build 20-bit hash bucket table + 128KB L2-cached bitset
    constexpr size_t kNumBuckets = 1u << 20;
    std::vector<uint64_t> bitset(kNumBuckets / 64, 0);
    std::vector<uint32_t> bucketCounts(kNumBuckets, 0);
    for (size_t idx : indexedSigs) {
        const uint32_t h = HashU32_20(compiled[idx].anchorU32);
        bitset[h >> 6] |= (1ULL << (h & 63));
        ++bucketCounts[h];
    }

    std::vector<uint32_t> bucketOffsets(kNumBuckets + 1, 0);
    for (size_t b = 0; b < kNumBuckets; ++b) {
        bucketOffsets[b + 1] = bucketOffsets[b] + bucketCounts[b];
    }
    struct BucketEntry {
        uint32_t anchorU32;
        uint32_t sigLocalIdx;
        uint32_t anchorOff;
    };
    std::vector<BucketEntry> flatBuckets(indexedSigs.size());
    std::vector<uint32_t> writePos = bucketOffsets;
    for (size_t idx : indexedSigs) {
        const uint32_t h = HashU32_20(compiled[idx].anchorU32);
        flatBuckets[writePos[h]++] = {
            compiled[idx].anchorU32,
            static_cast<uint32_t>(idx),
            compiled[idx].anchorOff
        };
    }

    const size_t dataLen = pe.data.size();
    const uint8_t* raw = pe.data.data();

    // Thread-local match accumulators
    const unsigned T = std::max(1u, std::min<unsigned>(numThreads, 32u));
    std::vector<std::vector<uint32_t>> tlCounts(T, std::vector<uint32_t>(nSigs, 0));
    std::vector<std::vector<uint32_t>> tlFirstOff(T, std::vector<uint32_t>(nSigs, 0));

    if (dataLen >= 4 && !indexedSigs.empty()) {
        const size_t scanEnd = dataLen - 3;
        std::vector<std::thread> workers;
        workers.reserve(T);
        for (unsigned tid = 0; tid < T; ++tid) {
            const size_t cStart = (scanEnd * tid) / T;
            const size_t cEnd   = (scanEnd * (tid + 1)) / T;
            workers.emplace_back([&, tid, cStart, cEnd]() {
                auto& counts = tlCounts[tid];
                auto& firsts = tlFirstOff[tid];
                for (size_t pos = cStart; pos < cEnd; ++pos) {
                    uint32_t val = 0;
                    std::memcpy(&val, raw + pos, 4);
                    const uint32_t h = HashU32_20(val);
                    if (((bitset[h >> 6] >> (h & 63)) & 1ULL) == 0) continue;

                    const uint32_t bStart = bucketOffsets[h];
                    const uint32_t bEnd   = bucketOffsets[h + 1];
                    for (uint32_t bi = bStart; bi < bEnd; ++bi) {
                        const auto& be = flatBuckets[bi];
                        if (be.anchorU32 != val) continue;
                        if (pos < be.anchorOff) continue;
                        const size_t start = pos - be.anchorOff;
                        const auto& cs = compiled[be.sigLocalIdx];
                        if (start + cs.patLen > dataLen) continue;
                        bool ok = true;
                        for (const auto& chk : cs.checks) {
                            if (raw[start + chk.offset] != chk.value) {
                                ok = false;
                                break;
                            }
                        }
                        if (ok) {
                            if (counts[be.sigLocalIdx] == 0) {
                                firsts[be.sigLocalIdx] = static_cast<uint32_t>(start);
                            }
                            ++counts[be.sigLocalIdx];
                        }
                    }
                }
            });
        }
        for (auto& w : workers) w.join();
    }

    // Fallback scan for short/wildcard-only patterns (< 4 literal bytes)
    for (size_t idx : fallbackSigs) {
        const auto& cs = compiled[idx];
        if (cs.patLen > dataLen) continue;
        if (cs.checks.empty()) continue; // all wildcards
        const uint8_t firstByte = cs.checks[0].value;
        const uint16_t firstOff = cs.checks[0].offset;
        size_t pos = firstOff;
        while (pos < dataLen) {
            const void* found = std::memchr(raw + pos, firstByte, dataLen - pos);
            if (!found) break;
            const size_t hit = static_cast<const uint8_t*>(found) - raw;
            const size_t start = hit - firstOff;
            if (start + cs.patLen <= dataLen) {
                bool ok = true;
                for (const auto& chk : cs.checks) {
                    if (raw[start + chk.offset] != chk.value) {
                        ok = false;
                        break;
                    }
                }
                if (ok) {
                    if (tlCounts[0][idx] == 0) tlFirstOff[0][idx] = static_cast<uint32_t>(start);
                    ++tlCounts[0][idx];
                }
            }
            pos = hit + 1;
        }
    }

    // Reduce thread-local results
    for (size_t i = 0; i < nSigs; ++i) {
        if (!compiled[i].valid) continue;
        uint32_t totalMatches = 0;
        uint32_t firstOff = UINT32_MAX;
        for (unsigned tid = 0; tid < T; ++tid) {
            if (tlCounts[tid][i] > 0) {
                if (totalMatches == 0 || tlFirstOff[tid][i] < firstOff) {
                    firstOff = tlFirstOff[tid][i];
                }
                totalMatches += tlCounts[tid][i];
            }
        }
        auto& r = results[i];
        r.matches = totalMatches;
        const uint64_t baseRva = std::strtoull(r.baselineRvaStr.c_str(), nullptr, 16);
        if (totalMatches == 0) {
            r.status = "BROKEN";
        } else if (totalMatches == 1) {
            const uint64_t va = pe.OffsetToVA(firstOff);
            if (va != 0 && va >= pe.imageBase) {
                r.hasCurr = true;
                r.currVa = va;
                r.currRva = va - pe.imageBase;
                r.deltaBytes = static_cast<int64_t>(r.currRva) - static_cast<int64_t>(baseRva);
                r.deltaStr = FormatDelta(r.deltaBytes);
                r.status = (r.deltaBytes == 0) ? "UNCHANGED" : "SHIFTED";
            } else {
                r.status = "UNCHANGED";
            }
        } else {
            r.status = "AMBIGUOUS";
        }
    }
    return results;
}

void PrintReport(const std::string& sourceLabel, double durationSec, const std::vector<ScanResult>& results) {
    uint32_t unchanged = 0, shifted = 0, broken = 0, ambiguous = 0, missing = 0;
    for (const auto& r : results) {
        if (r.status == "UNCHANGED") ++unchanged;
        else if (r.status == "SHIFTED") ++shifted;
        else if (r.status == "BROKEN") ++broken;
        else if (r.status == "AMBIGUOUS") ++ambiguous;
        else if (r.status == "FILE_MISSING") ++missing;
    }
    std::cout << std::string(130, '=') << '\n'
              << "  SOURCE 2 FUNCTION SIGNATURE & OFFSET VERIFICATION REPORT (C++20 Native)\n"
              << "  Directory: " << sourceLabel << '\n'
              << "  Duration: " << std::fixed << std::setprecision(3) << durationSec << "s\n"
              << std::string(130, '=') << '\n'
              << "  Summary: Total: " << results.size()
              << " | Unchanged: " << unchanged
              << " | Shifted: " << shifted
              << " | Broken: " << broken
              << " | Ambiguous: " << ambiguous << '\n'
              << std::string(130, '-') << '\n'
              << ' ' << std::left << std::setw(18) << "Binary" << " | "
              << std::setw(32) << "Function Symbol" << " | "
              << std::setw(10) << "Status" << " | "
              << std::setw(11) << "Base RVA" << " | "
              << std::setw(11) << "Curr RVA" << " | "
              << std::setw(13) << "Curr VA" << " | "
              << std::setw(8) << "Delta" << " | Matches\n"
              << std::string(130, '-') << '\n';

    for (const auto& r : results) {
        std::string tag = "[" + r.status.substr(0, 5) + "]";
        if (r.status == "UNCHANGED") tag = "[PASS]";
        else if (r.status == "SHIFTED") tag = "[SHIFT]";
        else if (r.status == "BROKEN") tag = "[FAIL]";
        else if (r.status == "AMBIGUOUS") tag = "[AMBIG]";

        std::string currRva = r.hasCurr ? FormatHex32(r.currRva) : "-";
        std::string currVa  = r.hasCurr ? FormatHex36(r.currVa) : "-";
        std::string nm = r.name.size() > 32 ? r.name.substr(0, 32) : r.name;
        std::cout << ' ' << std::left << std::setw(18) << r.binary << " | "
                  << std::setw(32) << nm << " | "
                  << std::setw(10) << tag << " | "
                  << std::setw(11) << r.baselineRvaStr << " | "
                  << std::setw(11) << currRva << " | "
                  << std::setw(13) << currVa << " | "
                  << std::setw(8) << r.deltaStr << " | " << r.matches << '\n';
    }
    std::cout << std::string(130, '=') << '\n';
}

fs::path GetLatestArchiveDir(const fs::path& repoRoot) {
    fs::path archRoot = repoRoot / "versions" / "archive";
    std::vector<fs::path> dirs;
    if (fs::exists(archRoot)) {
        for (const auto& e : fs::directory_iterator(archRoot)) {
            if (e.is_directory()) dirs.push_back(e.path());
        }
    }
    std::sort(dirs.begin(), dirs.end());
    if (!dirs.empty()) return dirs.back();
    return archRoot / "2026-10-15_25966348";
}

} // namespace

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);

    fs::path exeDir = fs::absolute(argv[0]).parent_path();
    fs::path repoRoot = (exeDir.filename() == "tools") ? exeDir.parent_path() : fs::current_path();
    fs::path dbPath = repoRoot / "data" / "function_signatures.json";
    fs::path targetDir;
    fs::path targetDll;
    fs::path outJson;
    std::string filterSubstr;
    bool updateDb = false;
    unsigned numThreads = std::max(1u, std::thread::hardware_concurrency());

    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--dir" && i + 1 < argc) targetDir = argv[++i];
        else if (arg == "--dll" && i + 1 < argc) targetDll = argv[++i];
        else if (arg == "--db" && i + 1 < argc) dbPath = argv[++i];
        else if (arg == "--filter" && i + 1 < argc) filterSubstr = LowerAscii(argv[++i]);
        else if (arg == "--json" && i + 1 < argc) outJson = argv[++i];
        else if (arg == "--update-db") updateDb = true;
        else if (arg == "--threads" && i + 1 < argc) numThreads = static_cast<unsigned>(std::max(1, std::atoi(argv[++i])));
    }

    std::ifstream dbIfs(dbPath, std::ios::binary | std::ios::ate);
    if (!dbIfs) {
        std::cerr << "Error: Cannot open signatures DB: " << dbPath << '\n';
        return 1;
    }
    const size_t dbSize = static_cast<size_t>(dbIfs.tellg());
    dbIfs.seekg(0);
    std::string dbRaw(dbSize, '\0');
    dbIfs.read(dbRaw.data(), static_cast<std::streamsize>(dbSize));
    dbIfs.close();

    JsonVal dbRoot;
    JsonParser parser(dbRaw);
    if (!parser.Parse(dbRoot) || dbRoot.type != JsonVal::Array) {
        std::cerr << "Error: Failed to parse JSON array in " << dbPath << '\n';
        return 1;
    }

    const auto t0 = std::chrono::steady_clock::now();
    std::vector<ScanResult> allResults;
    std::string sourceLabel;

    auto matchesFilter = [&](const JsonVal& s) -> bool {
        if (filterSubstr.empty()) return true;
        return LowerAscii(s.GetStr("id")).find(filterSubstr) != std::string::npos ||
               LowerAscii(s.GetStr("name")).find(filterSubstr) != std::string::npos;
    };

    if (!targetDll.empty()) {
        PEBinary pe;
        if (!pe.Load(targetDll)) {
            std::cerr << "Error: Cannot load PE binary: " << targetDll << '\n';
            return 1;
        }
        const std::string binLower = LowerAscii(pe.filename);
        // Also merge per-DLL shard if present (data/signatures/<dll>.json)
        fs::path shardPath = dbPath.parent_path() / "signatures" / (targetDll.filename().string() + ".json");
        if (fs::exists(shardPath)) {
            std::ifstream shIfs(shardPath, std::ios::binary | std::ios::ate);
            if (shIfs) {
                const size_t shSize = static_cast<size_t>(shIfs.tellg());
                shIfs.seekg(0);
                std::string shRaw(shSize, '\0');
                shIfs.read(shRaw.data(), static_cast<std::streamsize>(shSize));
                JsonVal shRoot;
                JsonParser shParser(shRaw);
                if (shParser.Parse(shRoot) && shRoot.type == JsonVal::Array) {
                    std::unordered_map<std::string, bool> seen;
                    for (const auto& e : dbRoot.arr) seen[e.GetStr("id")] = true;
                    for (auto& e : shRoot.arr) {
                        std::string eid = e.GetStr("id");
                        if (!seen[eid]) {
                            seen[eid] = true;
                            dbRoot.arr.push_back(std::move(e));
                        }
                    }
                }
            }
        }
        std::vector<size_t> indices;
        for (size_t i = 0; i < dbRoot.arr.size(); ++i) {
            if (LowerAscii(dbRoot.arr[i].GetStr("binary")) == binLower && matchesFilter(dbRoot.arr[i])) {
                indices.push_back(i);
            }
        }
        allResults = ScanPE(pe, dbRoot.arr, indices, numThreads);
        sourceLabel = targetDll.parent_path().string();
    } else {
        if (targetDir.empty()) targetDir = GetLatestArchiveDir(repoRoot);
        if (!fs::exists(targetDir)) {
            std::cerr << "Error: Directory does not exist: " << targetDir << '\n';
            return 1;
        }
        sourceLabel = fs::relative(targetDir, repoRoot).generic_string();
        std::unordered_map<std::string, std::vector<size_t>> byBin;
        std::vector<std::string> binOrder;
        for (size_t i = 0; i < dbRoot.arr.size(); ++i) {
            if (!matchesFilter(dbRoot.arr[i])) continue;
            std::string b = LowerAscii(dbRoot.arr[i].GetStr("binary"));
            if (byBin.find(b) == byBin.end()) binOrder.push_back(b);
            byBin[b].push_back(i);
        }
        for (const auto& binName : binOrder) {
            const fs::path binPath = targetDir / binName;
            const auto& indices = byBin[binName];
            if (!fs::exists(binPath)) {
                for (size_t idx : indices) {
                    const auto& s = dbRoot.arr[idx];
                    ScanResult mr;
                    mr.jsonIndex = idx;
                    mr.id = s.GetStr("id");
                    mr.name = s.GetStr("name");
                    mr.binary = binName;
                    mr.baselineRvaStr = s.GetStr("baseline_rva", "0x0");
                    mr.status = "FILE_MISSING";
                    allResults.push_back(std::move(mr));
                }
                continue;
            }
            PEBinary pe;
            if (!pe.Load(binPath)) continue;
            auto res = ScanPE(pe, dbRoot.arr, indices, numThreads);
            allResults.insert(allResults.end(), std::make_move_iterator(res.begin()), std::make_move_iterator(res.end()));
        }
    }

    const double dur = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    PrintReport(sourceLabel, dur, allResults);

    if (updateDb && targetDll.empty()) {
        std::string dirName = targetDir.filename().string();
        auto us = dirName.rfind('_');
        std::string buildId = (us != std::string::npos) ? dirName.substr(us + 1) : dirName;
        size_t updatedCount = 0;
        for (const auto& r : allResults) {
            auto& entry = dbRoot.arr[r.jsonIndex];
            entry.SetString("status", r.status);
            entry.SetString("last_verified_build", buildId);
            if (r.matches == 1 && r.hasCurr) {
                entry.SetString("current_rva", FormatHex32(r.currRva));
                entry.SetString("current_va", FormatHex36(r.currVa));
                entry.SetInt("delta_bytes", r.deltaBytes);
                entry.SetString("delta_str", r.deltaStr);
                ++updatedCount;
            } else if (r.status == "BROKEN") {
                entry.SetString("delta_str", "BROKEN");
                ++updatedCount;
            } else if (r.status == "AMBIGUOUS") {
                entry.SetString("delta_str", "AMBIGUOUS (" + std::to_string(r.matches) + " matches)");
                ++updatedCount;
            }
        }
        std::ofstream dbOfs(dbPath, std::ios::binary | std::ios::trunc);
        WriteJson(dbOfs, dbRoot, 0);
        dbOfs << '\n';
        std::cout << "[+] Updated " << updatedCount << " function signatures in " << dbPath.string()
                  << " (Build: " << buildId << ")\n";
    }

    if (!outJson.empty()) {
        JsonVal rep;
        rep.type = JsonVal::Object;
        rep.SetString("source_dir", sourceLabel);
        rep.SetInt("total_signatures", static_cast<int64_t>(allResults.size()));
        JsonVal sigArr;
        sigArr.type = JsonVal::Array;
        for (const auto& r : allResults) {
            JsonVal item;
            item.type = JsonVal::Object;
            item.SetString("id", r.id);
            item.SetString("name", r.name);
            item.SetString("binary", r.binary);
            item.SetString("status", r.status);
            item.SetInt("matches", r.matches);
            item.SetString("baseline_rva", r.baselineRvaStr);
            if (r.hasCurr) {
                item.SetString("current_rva", FormatHex32(r.currRva));
                item.SetString("current_va", FormatHex36(r.currVa));
                item.SetInt("delta_bytes", r.deltaBytes);
                item.SetString("delta_str", r.deltaStr);
            }
            sigArr.arr.push_back(std::move(item));
        }
        rep.obj.emplace_back("signatures", std::move(sigArr));
        std::ofstream jOfs(outJson, std::ios::binary | std::ios::trunc);
        WriteJson(jOfs, rep, 0);
        jOfs << '\n';
        std::cout << "[+] Exported results to " << outJson.string() << '\n';
    }
    return 0;
}
