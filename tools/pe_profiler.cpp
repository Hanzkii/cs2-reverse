// pe_profiler.cpp - Native C++20 Multi-Threaded Source 2 Binary Profiler
// Extracts SHA-256, sections, exports, InterfaceReg tokens, ConVars, and SchemaClassInfoData_t
// across all CS2 binaries in parallel. Compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <bcrypt.h>
#pragma comment(lib, "bcrypt.lib")

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string Sha256Hex(const uint8_t* data, size_t len) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0) return {};
    DWORD hashLen = 0, cbData = 0;
    BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, reinterpret_cast<PUCHAR>(&hashLen), sizeof(hashLen), &cbData, 0);
    std::vector<uint8_t> hash(hashLen, 0);
    if (BCryptCreateHash(hAlg, &hHash, nullptr, 0, nullptr, 0, 0) == 0) {
        if (len > 0) BCryptHashData(hHash, const_cast<PUCHAR>(data), static_cast<ULONG>(len), 0);
        BCryptFinishHash(hHash, hash.data(), hashLen, 0);
        BCryptDestroyHash(hHash);
    }
    BCryptCloseAlgorithmProvider(hAlg, 0);
    static constexpr char kHex[] = "0123456789abcdef";
    std::string out;
    out.reserve(hash.size() * 2);
    for (uint8_t b : hash) {
        out.push_back(kHex[b >> 4]);
        out.push_back(kHex[b & 0xF]);
    }
    return out;
}

void WriteEscapedJson(std::ostream& os, std::string_view s) {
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

struct PESection {
    std::string name;
    uint32_t vsize = 0;
    uint32_t rva = 0;
    uint32_t rsize = 0;
    uint32_t roff = 0;
    std::string sha256Short;
};

struct ExportEntry {
    std::string name;
    uint32_t rva = 0;
    uint64_t va = 0;
    uint16_t ordinal = 0;
};

struct InterfaceEntry {
    std::string token;
    uint64_t fnVa = 0;
    std::string binary;
};

struct SchemaField {
    std::string name;
    std::string type;
    uint32_t offset = 0;
};

struct SchemaClass {
    std::string name;
    std::string binary;
    uint32_t size = 0;
    std::string base;
    std::vector<SchemaField> fields;
};

struct BinaryProfile {
    std::string filename;
    size_t fileSize = 0;
    std::string sha256;
    uint32_t timestamp = 0;
    uint64_t imageBase = 0;
    std::vector<PESection> sections;
    std::vector<ExportEntry> exports;
    std::vector<InterfaceEntry> interfaces;
    std::vector<std::string> cvars;
    std::vector<SchemaClass> schemas;
    bool ok = false;
};

inline bool IsIdentChar(unsigned char c) noexcept {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == ':';
}

inline bool IsValidIdent(std::string_view s) noexcept {
    if (s.size() < 3) return false;
    unsigned char c0 = static_cast<unsigned char>(s[0]);
    if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_')) return false;
    for (unsigned char c : s) {
        if (!IsIdentChar(c)) return false;
    }
    return true;
}

BinaryProfile ProfileOneBinary(const fs::path& path) {
    BinaryProfile prof;
    prof.filename = path.filename().string();

    std::ifstream ifs(path, std::ios::binary | std::ios::ate);
    if (!ifs) return prof;
    const size_t sz = static_cast<size_t>(ifs.tellg());
    if (sz < 0x100) return prof;
    ifs.seekg(0);
    std::vector<uint8_t> data(sz);
    if (!ifs.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(sz))) return prof;
    const uint8_t* raw = data.data();

    if (raw[0] != 'M' || raw[1] != 'Z') return prof;
    uint32_t e_lfanew = 0;
    std::memcpy(&e_lfanew, raw + 0x3C, 4);
    if (static_cast<size_t>(e_lfanew) + 24 > sz) return prof;
    if (std::memcmp(raw + e_lfanew, "PE\0\0", 4) != 0) return prof;

    prof.fileSize = sz;
    prof.sha256 = Sha256Hex(raw, sz);

    uint16_t numSections = 0, optHdrSize = 0;
    std::memcpy(&numSections, raw + e_lfanew + 6, 2);
    std::memcpy(&prof.timestamp, raw + e_lfanew + 8, 4);
    std::memcpy(&optHdrSize, raw + e_lfanew + 20, 2);
    const size_t optStart = static_cast<size_t>(e_lfanew) + 24;
    if (optStart + optHdrSize > sz || optHdrSize < 120) return prof;

    std::memcpy(&prof.imageBase, raw + optStart + 24, 8);
    uint32_t exportRva = 0, exportSize = 0;
    std::memcpy(&exportRva, raw + optStart + 112, 4);
    std::memcpy(&exportSize, raw + optStart + 116, 4);

    const size_t secTable = optStart + optHdrSize;
    prof.sections.reserve(numSections);
    for (uint16_t i = 0; i < numSections; ++i) {
        const size_t off = secTable + static_cast<size_t>(i) * 40;
        if (off + 40 > sz) break;
        PESection s;
        char nbuf[9]{};
        std::memcpy(nbuf, raw + off, 8);
        s.name = nbuf;
        std::memcpy(&s.vsize, raw + off + 8, 4);
        std::memcpy(&s.rva, raw + off + 12, 4);
        std::memcpy(&s.rsize, raw + off + 16, 4);
        std::memcpy(&s.roff, raw + off + 20, 4);
        if (s.rsize > 0 && static_cast<size_t>(s.roff) + s.rsize <= sz) {
            s.sha256Short = Sha256Hex(raw + s.roff, s.rsize).substr(0, 16);
        }
        prof.sections.push_back(std::move(s));
    }

    auto rvaToOff = [&](uint64_t rva) -> size_t {
        for (const auto& s : prof.sections) {
            if (rva >= s.rva && rva < static_cast<uint64_t>(s.rva) + s.vsize) {
                size_t off = s.roff + static_cast<size_t>(rva - s.rva);
                if (off < sz) return off;
            }
        }
        return SIZE_MAX;
    };
    auto vaToOff = [&](uint64_t va) -> size_t {
        if (va < prof.imageBase) return SIZE_MAX;
        return rvaToOff(va - prof.imageBase);
    };
    auto offToVa = [&](size_t off) -> uint64_t {
        for (const auto& s : prof.sections) {
            if (off >= s.roff && off < static_cast<size_t>(s.roff) + s.rsize) {
                return prof.imageBase + s.rva + (off - s.roff);
            }
        }
        return 0;
    };
    auto readStr = [&](uint64_t va, size_t maxLen = 128) -> std::string {
        size_t off = vaToOff(va);
        if (off >= sz) return {};
        size_t end = off;
        while (end < sz && end - off <= maxLen && raw[end] != 0) ++end;
        if (end >= sz || end - off > maxLen) return {};
        return std::string(reinterpret_cast<const char*>(raw + off), end - off);
    };

    // 1. Exports
    if (exportRva && exportSize) {
        size_t expOff = rvaToOff(exportRva);
        if (expOff != SIZE_MAX && expOff + 40 <= sz) {
            uint32_t numFuncs = 0, numNames = 0, funcRva = 0, nameRva = 0, ordRva = 0;
            std::memcpy(&numFuncs, raw + expOff + 20, 4);
            std::memcpy(&numNames, raw + expOff + 24, 4);
            std::memcpy(&funcRva, raw + expOff + 28, 4);
            std::memcpy(&nameRva, raw + expOff + 32, 4);
            std::memcpy(&ordRva, raw + expOff + 36, 4);
            size_t namesOff = rvaToOff(nameRva);
            size_t funcsOff = rvaToOff(funcRva);
            size_t ordsOff  = rvaToOff(ordRva);
            if (namesOff != SIZE_MAX && funcsOff != SIZE_MAX && ordsOff != SIZE_MAX) {
                uint32_t count = std::min<uint32_t>(numNames, 4096u);
                for (uint32_t i = 0; i < count; ++i) {
                    if (namesOff + i * 4 + 4 > sz || ordsOff + i * 2 + 2 > sz) break;
                    uint32_t nrva = 0;
                    std::memcpy(&nrva, raw + namesOff + i * 4, 4);
                    size_t noff = rvaToOff(nrva);
                    if (noff >= sz) continue;
                    size_t end = noff;
                    while (end < sz && raw[end] != 0) ++end;
                    uint16_t ord = 0;
                    std::memcpy(&ord, raw + ordsOff + i * 2, 2);
                    if (funcsOff + static_cast<size_t>(ord) * 4 + 4 > sz) continue;
                    uint32_t frva = 0;
                    std::memcpy(&frva, raw + funcsOff + static_cast<size_t>(ord) * 4, 4);
                    prof.exports.push_back({
                        std::string(reinterpret_cast<const char*>(raw + noff), end - noff),
                        frva,
                        prof.imageBase + frva,
                        ord
                    });
                }
            }
        }
    }

    // 2. Interfaces & ConVars (single fast linear scan of null-terminated ASCII strings in binary)
    std::unordered_map<uint64_t, std::string> ifStrVaToToken;
    std::set<std::string> cvarSet;
    {
        static const char* kCvarPrefixes[] = {"sv_", "cl_", "net_", "fps_", "r_", "snd_", "host_", "mp_", "rate"};
        size_t i = 0;
        while (i < sz) {
            if (raw[i] == 0) { ++i; continue; }
            size_t start = i;
            bool ok = true;
            while (i < sz && raw[i] != 0) {
                unsigned char c = raw[i];
                if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) {
                    ok = false;
                }
                ++i;
            }
            size_t len = i - start;
            if (ok && i < sz && raw[i] == 0) {
                std::string_view sv(reinterpret_cast<const char*>(raw + start), len);
                // Interface token: 3..48 chars + 3 digits
                if (len >= 6 && len <= 51 &&
                    std::isdigit(static_cast<unsigned char>(sv[len - 1])) &&
                    std::isdigit(static_cast<unsigned char>(sv[len - 2])) &&
                    std::isdigit(static_cast<unsigned char>(sv[len - 3]))) {
                    uint64_t va = offToVa(start);
                    if (va) ifStrVaToToken[va] = std::string(sv);
                }
                // ConVar prefix check
                for (const char* pre : kCvarPrefixes) {
                    size_t plen = std::strlen(pre);
                    if (len >= plen + 3 && len <= plen + 36 && sv.substr(0, plen) == pre) {
                        cvarSet.emplace(sv);
                        break;
                    }
                }
            }
            ++i;
        }
        prof.cvars.assign(cvarSet.begin(), cvarSet.end());
    }

    // Match InterfaceReg { fn_ptr, name_ptr, next_ptr } in .data/.rdata
    if (!ifStrVaToToken.empty()) {
        std::set<std::string> seenTokens;
        for (const auto& s : prof.sections) {
            if (s.name != ".data" && s.name != ".rdata") continue;
            if (static_cast<size_t>(s.roff) + s.rsize > sz) continue;
            for (size_t off = s.roff; off + 24 <= static_cast<size_t>(s.roff) + s.rsize; off += 8) {
                uint64_t namePtr = 0;
                std::memcpy(&namePtr, raw + off + 8, 8);
                auto it = ifStrVaToToken.find(namePtr);
                if (it != ifStrVaToToken.end() && !seenTokens.count(it->second)) {
                    uint64_t fnPtr = 0;
                    std::memcpy(&fnPtr, raw + off, 8);
                    if (fnPtr > prof.imageBase || fnPtr == 0) {
                        seenTokens.insert(it->second);
                        prof.interfaces.push_back({it->second, fnPtr, prof.filename});
                    }
                }
            }
        }
        std::sort(prof.interfaces.begin(), prof.interfaces.end(),
                  [](const InterfaceEntry& a, const InterfaceEntry& b) { return a.token < b.token; });
    }

    // 3. Schemas (SchemaClassInfoData_t in .data / .rdata)
    for (const auto& s : prof.sections) {
        if (s.name != ".data" && s.name != ".rdata") continue;
        if (static_cast<size_t>(s.roff) + s.rsize > sz || s.rsize < 0x40) continue;
        const size_t endOff = static_cast<size_t>(s.roff) + s.rsize - 0x40;
        for (size_t off = s.roff; off < endOff; off += 8) {
            uint32_t csize = 0;
            uint16_t numFields = 0;
            std::memcpy(&csize, raw + off + 0x20, 4);
            std::memcpy(&numFields, raw + off + 0x24, 2);
            if (csize == 0 || csize >= 3000000 || numFields == 0 || numFields >= 500) continue;

            uint64_t nameVa = 0, fieldsVa = 0, baseVa = 0;
            std::memcpy(&nameVa, raw + off + 8, 8);
            std::memcpy(&fieldsVa, raw + off + 0x30, 8);
            std::memcpy(&baseVa, raw + off + 0x38, 8);

            std::string cname = readStr(nameVa);
            if (!IsValidIdent(cname)) continue;

            size_t fOff = vaToOff(fieldsVa);
            if (fOff >= sz || fOff + static_cast<size_t>(numFields) * 0x20 > sz) continue;

            uint64_t fn1Va = 0;
            std::memcpy(&fn1Va, raw + fOff, 8);
            std::string fn1 = readStr(fn1Va);
            if (!IsValidIdent(fn1)) continue;

            std::string baseName;
            if (baseVa != 0) {
                size_t bOff = vaToOff(baseVa);
                if (bOff + 16 <= sz) {
                    uint64_t binfoVa = 0;
                    std::memcpy(&binfoVa, raw + bOff + 8, 8);
                    size_t biOff = vaToOff(binfoVa);
                    if (biOff + 16 <= sz) {
                        uint64_t bnamePtr = 0;
                        std::memcpy(&bnamePtr, raw + biOff + 8, 8);
                        baseName = readStr(bnamePtr);
                    }
                }
            }

            SchemaClass sc;
            sc.name = std::move(cname);
            sc.binary = prof.filename;
            sc.size = csize;
            sc.base = std::move(baseName);
            sc.fields.reserve(numFields);
            for (uint16_t fi = 0; fi < numFields; ++fi) {
                const size_t fpos = fOff + static_cast<size_t>(fi) * 0x20;
                uint64_t fnVa = 0, ftVa = 0;
                uint32_t foffset = 0;
                std::memcpy(&fnVa, raw + fpos, 8);
                std::memcpy(&ftVa, raw + fpos + 8, 8);
                std::memcpy(&foffset, raw + fpos + 0x10, 4);
                std::string fname = readStr(fnVa);
                std::string ftype;
                size_t tOff = vaToOff(ftVa);
                if (tOff + 16 <= sz) {
                    uint64_t tnameVa = 0;
                    std::memcpy(&tnameVa, raw + tOff + 8, 8);
                    ftype = readStr(tnameVa);
                }
                if (ftype.empty()) ftype = "void*";
                sc.fields.push_back({std::move(fname), std::move(ftype), foffset});
            }
            prof.schemas.push_back(std::move(sc));
        }
    }

    prof.ok = true;
    return prof;
}

std::string HexStr(uint64_t v) {
    char buf[32];
    std::snprintf(buf, sizeof(buf), "0x%llx", static_cast<unsigned long long>(v));
    return std::string(buf);
}

std::string Hex4(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "+0x%04x", v);
    return std::string(buf);
}

} // namespace

int main(int argc, char** argv) {
    fs::path sourceDir;
    fs::path outDir;
    std::string tag = "unknown";
    std::string buildId;
    std::string dateStr;

    for (int i = 1; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "--source" && i + 1 < argc) sourceDir = argv[++i];
        else if (a == "--out" && i + 1 < argc) outDir = argv[++i];
        else if (a == "--tag" && i + 1 < argc) tag = argv[++i];
        else if (a == "--build-id" && i + 1 < argc) buildId = argv[++i];
        else if (a == "--date" && i + 1 < argc) dateStr = argv[++i];
    }
    if (sourceDir.empty() || outDir.empty() || !fs::exists(sourceDir)) {
        std::cerr << "Usage: pe_profiler.exe --source <dir> --out <profile_dir> --tag <tag> [--build-id <id>] [--date <yyyy-mm-dd>]\n";
        return 1;
    }
    if (buildId.empty()) buildId = tag;
    if (dateStr.empty()) dateStr = "unknown";

    const auto t0 = std::chrono::steady_clock::now();
    fs::create_directories(outDir);

    std::vector<fs::path> binPaths;
    for (const auto& e : fs::directory_iterator(sourceDir)) {
        if (!e.is_regular_file()) continue;
        std::string ext = e.path().extension().string();
        for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (ext == ".dll" || ext == ".exe") binPaths.push_back(e.path());
    }
    std::sort(binPaths.begin(), binPaths.end());

    std::vector<BinaryProfile> profiles(binPaths.size());
    const unsigned T = std::max(1u, std::min<unsigned>(std::thread::hardware_concurrency(), static_cast<unsigned>(binPaths.size())));
    std::vector<std::thread> workers;
    std::atomic<size_t> nextIdx{0};
    for (unsigned t = 0; t < T; ++t) {
        workers.emplace_back([&]() {
            while (true) {
                size_t idx = nextIdx.fetch_add(1);
                if (idx >= binPaths.size()) break;
                profiles[idx] = ProfileOneBinary(binPaths[idx]);
            }
        });
    }
    for (auto& w : workers) w.join();

    // Write manifest.json
    {
        std::ofstream os(outDir / "manifest.json", std::ios::binary | std::ios::trunc);
        os << "{\n  \"tag\": "; WriteEscapedJson(os, tag);
        os << ",\n  \"build_id\": "; WriteEscapedJson(os, buildId);
        os << ",\n  \"date\": "; WriteEscapedJson(os, dateStr);
        os << ",\n  \"binaries\": {\n";
        bool firstBin = true;
        for (const auto& p : profiles) {
            if (!p.ok) continue;
            if (!firstBin) os << ",\n";
            firstBin = false;
            os << "    "; WriteEscapedJson(os, p.filename); os << ": {\n"
               << "      \"size\": " << p.fileSize << ",\n"
               << "      \"sha256\": "; WriteEscapedJson(os, p.sha256); os << ",\n"
               << "      \"timestamp\": " << p.timestamp << ",\n"
               << "      \"sections\": {";
            for (size_t si = 0; si < p.sections.size(); ++si) {
                if (si > 0) os << ", ";
                WriteEscapedJson(os, p.sections[si].name);
                os << ": " << p.sections[si].vsize;
            }
            os << "}\n    }";
        }
        os << "\n  }\n}\n";
    }

    // Write pe_summary.json
    {
        std::ofstream os(outDir / "pe_summary.json", std::ios::binary | std::ios::trunc);
        os << "{\n";
        bool firstBin = true;
        for (const auto& p : profiles) {
            if (!p.ok) continue;
            if (!firstBin) os << ",\n";
            firstBin = false;
            os << "  "; WriteEscapedJson(os, p.filename); os << ": {\n"
               << "    \"size\": " << p.fileSize << ",\n"
               << "    \"image_base\": "; WriteEscapedJson(os, HexStr(p.imageBase)); os << ",\n"
               << "    \"sections\": [\n";
            for (size_t si = 0; si < p.sections.size(); ++si) {
                const auto& s = p.sections[si];
                os << "      {\"name\": "; WriteEscapedJson(os, s.name);
                os << ", \"vsize\": " << s.vsize << ", \"rva\": " << s.rva
                   << ", \"rsize\": " << s.rsize << ", \"roff\": " << s.roff
                   << ", \"sha256_short\": "; WriteEscapedJson(os, s.sha256Short);
                os << "}" << (si + 1 < p.sections.size() ? "," : "") << "\n";
            }
            os << "    ]\n  }";
        }
        os << "\n}\n";
    }

    // Write exports.json
    {
        std::ofstream os(outDir / "exports.json", std::ios::binary | std::ios::trunc);
        os << "{\n";
        bool firstBin = true;
        for (const auto& p : profiles) {
            if (!p.ok || p.exports.empty()) continue;
            if (!firstBin) os << ",\n";
            firstBin = false;
            os << "  "; WriteEscapedJson(os, p.filename); os << ": [\n";
            for (size_t ei = 0; ei < p.exports.size(); ++ei) {
                const auto& e = p.exports[ei];
                os << "    {\"name\": "; WriteEscapedJson(os, e.name);
                os << ", \"rva\": "; WriteEscapedJson(os, HexStr(e.rva));
                os << ", \"va\": "; WriteEscapedJson(os, HexStr(e.va));
                os << ", \"ordinal\": " << e.ordinal << "}" << (ei + 1 < p.exports.size() ? "," : "") << "\n";
            }
            os << "  ]";
        }
        os << "\n}\n";
    }

    // Write interfaces.json
    {
        std::ofstream os(outDir / "interfaces.json", std::ios::binary | std::ios::trunc);
        os << "[\n";
        bool first = true;
        for (const auto& p : profiles) {
            for (const auto& itf : p.interfaces) {
                if (!first) os << ",\n";
                first = false;
                os << "  {\"token\": "; WriteEscapedJson(os, itf.token);
                os << ", \"fn_va\": "; WriteEscapedJson(os, HexStr(itf.fnVa));
                os << ", \"binary\": "; WriteEscapedJson(os, itf.binary); os << "}";
            }
        }
        os << "\n]\n";
    }

    // Write cvars.json
    {
        std::ofstream os(outDir / "cvars.json", std::ios::binary | std::ios::trunc);
        os << "{\n";
        bool firstBin = true;
        for (const auto& p : profiles) {
            if (!p.ok || p.cvars.empty()) continue;
            if (!firstBin) os << ",\n";
            firstBin = false;
            os << "  "; WriteEscapedJson(os, p.filename); os << ": [";
            for (size_t ci = 0; ci < p.cvars.size(); ++ci) {
                if (ci > 0) os << ", ";
                WriteEscapedJson(os, p.cvars[ci]);
            }
            os << "]";
        }
        os << "\n}\n";
    }

    // Write schemas.json
    size_t totalSchemas = 0;
    {
        std::unordered_map<std::string, const SchemaClass*> dedup;
        std::vector<std::string> order;
        for (const auto& p : profiles) {
            for (const auto& sc : p.schemas) {
                if (dedup.find(sc.name) == dedup.end()) order.push_back(sc.name);
                dedup[sc.name] = &sc;
            }
        }
        totalSchemas = order.size();
        std::ofstream os(outDir / "schemas.json", std::ios::binary | std::ios::trunc);
        os << "{\n";
        for (size_t i = 0; i < order.size(); ++i) {
            const auto* sc = dedup[order[i]];
            os << "  "; WriteEscapedJson(os, sc->name); os << ": {\n"
               << "    \"class\": "; WriteEscapedJson(os, sc->name); os << ",\n"
               << "    \"binary\": "; WriteEscapedJson(os, sc->binary); os << ",\n"
               << "    \"size\": " << sc->size << ",\n"
               << "    \"size_hex\": "; WriteEscapedJson(os, HexStr(sc->size)); os << ",\n"
               << "    \"base\": "; WriteEscapedJson(os, sc->base); os << ",\n"
               << "    \"fields_count\": " << sc->fields.size() << ",\n"
               << "    \"fields\": [\n";
            for (size_t fi = 0; fi < sc->fields.size(); ++fi) {
                const auto& f = sc->fields[fi];
                os << "      {\"name\": "; WriteEscapedJson(os, f.name);
                os << ", \"type\": "; WriteEscapedJson(os, f.type);
                os << ", \"offset\": " << f.offset
                   << ", \"offset_hex\": "; WriteEscapedJson(os, Hex4(f.offset));
                os << "}" << (fi + 1 < sc->fields.size() ? "," : "") << "\n";
            }
            os << "    ]\n  }" << (i + 1 < order.size() ? "," : "") << "\n";
        }
        os << "}\n";
    }

    const double dur = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    size_t okCount = 0, cvarTotal = 0, ifTotal = 0;
    for (const auto& p : profiles) {
        if (p.ok) { ++okCount; cvarTotal += p.cvars.size(); ifTotal += p.interfaces.size(); }
    }
    std::cout << "[+] Native C++20 PE Profiled " << okCount << " binaries in "
              << std::fixed << std::setprecision(3) << dur << "s"
              << " | Schemas: " << totalSchemas
              << " | Interfaces: " << ifTotal
              << " | ConVars: " << cvarTotal << "\n";
    return 0;
}
