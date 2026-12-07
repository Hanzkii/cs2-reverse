// xref_scan.cpp - Native C++20 Multi-Threaded x86_64 RIP-Relative XREF & String Scanner
// Zero external dependencies; compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct PESection {
    std::string name;
    uint32_t vsize = 0;
    uint32_t rva = 0;
    uint32_t rsize = 0;
    uint32_t roff = 0;
};

struct PEImage {
    uint64_t imageBase = 0;
    std::vector<uint8_t> data;
    std::vector<PESection> sections;

    bool Load(const fs::path& p) {
        std::ifstream ifs(p, std::ios::binary | std::ios::ate);
        if (!ifs) return false;
        const size_t sz = static_cast<size_t>(ifs.tellg());
        if (sz < 0x100) return false;
        ifs.seekg(0);
        data.resize(sz);
        if (!ifs.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(sz))) return false;
        if (data[0] != 'M' || data[1] != 'Z') return false;
        uint32_t e_lfanew = 0;
        std::memcpy(&e_lfanew, data.data() + 0x3C, 4);
        if (static_cast<size_t>(e_lfanew) + 24 > sz) return false;
        if (std::memcmp(data.data() + e_lfanew, "PE\0\0", 4) != 0) return false;
        uint16_t numSec = 0, optSize = 0;
        std::memcpy(&numSec, data.data() + e_lfanew + 6, 2);
        std::memcpy(&optSize, data.data() + e_lfanew + 20, 2);
        const size_t optStart = static_cast<size_t>(e_lfanew) + 24;
        if (optStart + optSize > sz || optSize < 32) return false;
        std::memcpy(&imageBase, data.data() + optStart + 24, 8);
        const size_t secTable = optStart + optSize;
        for (uint16_t i = 0; i < numSec; ++i) {
            const size_t off = secTable + static_cast<size_t>(i) * 40;
            if (off + 40 > sz) break;
            PESection s;
            char nbuf[9]{};
            std::memcpy(nbuf, data.data() + off, 8);
            s.name = nbuf;
            std::memcpy(&s.vsize, data.data() + off + 8, 4);
            std::memcpy(&s.rva, data.data() + off + 12, 4);
            std::memcpy(&s.rsize, data.data() + off + 16, 4);
            std::memcpy(&s.roff, data.data() + off + 20, 4);
            sections.push_back(std::move(s));
        }
        return true;
    }

    uint64_t OffsetToVA(size_t off) const noexcept {
        for (const auto& s : sections) {
            if (off >= s.roff && off < static_cast<size_t>(s.roff) + s.rsize) {
                return imageBase + s.rva + (off - s.roff);
            }
        }
        return 0;
    }
};

std::string Lower(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: xref_scan.exe <binary.dll> (--str <substring> | --va <0xHEX>) [--case-sensitive]\n";
        return 1;
    }

    fs::path binPath = argv[1];
    std::string strQuery;
    uint64_t targetVa = 0;
    bool hasVa = false;
    bool caseSensitive = false;

    for (int i = 2; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "--str" && i + 1 < argc) strQuery = argv[++i];
        else if (a == "--va" && i + 1 < argc) {
            targetVa = std::strtoull(argv[++i], nullptr, 16);
            hasVa = true;
        } else if (a == "--case-sensitive") {
            caseSensitive = true;
        }
    }

    if (strQuery.empty() && !hasVa) {
        std::cerr << "Error: Specify --str <substring> or --va <0xHEX>\n";
        return 1;
    }

    const auto t0 = std::chrono::steady_clock::now();
    PEImage pe;
    if (!pe.Load(binPath)) {
        std::cerr << "Error: Failed to load PE binary: " << binPath << "\n";
        return 1;
    }

    std::unordered_set<uint64_t> targetVas;
    struct StrHit { uint64_t va; std::string text; };
    std::vector<StrHit> strHits;

    if (hasVa) {
        targetVas.insert(targetVa);
    }

    if (!strQuery.empty()) {
        std::string qCmp = caseSensitive ? strQuery : Lower(strQuery);
        const uint8_t* raw = pe.data.data();
        const size_t sz = pe.data.size();
        for (const auto& s : pe.sections) {
            if (s.name != ".rdata" && s.name != ".data") continue;
            const size_t start = s.roff;
            const size_t end = std::min(sz, static_cast<size_t>(s.roff) + s.rsize);
            size_t i = start;
            while (i < end) {
                while (i < end && raw[i] == 0) ++i;
                if (i >= end) break;
                size_t sStart = i;
                bool printable = true;
                while (i < end && raw[i] != 0) {
                    const uint8_t ch = raw[i];
                    if ((ch < 0x20 && ch != '\n' && ch != '\r' && ch != '\t') || ch > 0x7E) printable = false;
                    ++i;
                }
                if (printable && i < end && (i - sStart) >= strQuery.size() && (i - sStart) <= 512) {
                    std::string sv(reinterpret_cast<const char*>(raw + sStart), i - sStart);
                    std::string hay = caseSensitive ? sv : Lower(sv);
                    if (hay.find(qCmp) != std::string::npos) {
                        uint64_t va = pe.OffsetToVA(sStart);
                        if (va) {
                            targetVas.insert(va);
                            strHits.push_back({va, std::move(sv)});
                        }
                    }
                }
                ++i;
            }
        }
    }

    struct XrefHit { uint64_t instrVa; uint64_t targetVa; std::string kind; };
    std::vector<XrefHit> xrefs;

    if (!targetVas.empty()) {
        const PESection* textSec = nullptr;
        for (const auto& s : pe.sections) {
            if (s.name == ".text") { textSec = &s; break; }
        }
        if (textSec && textSec->rsize >= 7) {
            const uint8_t* raw = pe.data.data();
            const size_t tStart = textSec->roff;
            const size_t tEnd = std::min(pe.data.size(), static_cast<size_t>(textSec->roff) + textSec->rsize) - 4;
            const uint64_t basePlusRva = pe.imageBase + textSec->rva;
            const unsigned T = std::max(1u, std::min<unsigned>(std::thread::hardware_concurrency(), 32u));
            std::vector<std::vector<XrefHit>> tlHits(T);
            std::vector<std::thread> workers;
            for (unsigned tid = 0; tid < T; ++tid) {
                const size_t cStart = tStart + ((tEnd - tStart) * tid) / T;
                const size_t cEnd   = tStart + ((tEnd - tStart) * (tid + 1)) / T;
                workers.emplace_back([&, tid, cStart, cEnd]() {
                    auto& out = tlHits[tid];
                    for (size_t off = cStart; off < cEnd; ++off) {
                        int32_t disp = 0;
                        std::memcpy(&disp, raw + off, 4);
                        const uint64_t nextIp = basePlusRva + (off - tStart) + 4;
                        const uint64_t dst = static_cast<uint64_t>(static_cast<int64_t>(nextIp) + disp);
                        if (targetVas.count(dst)) {
                            // Check common x86_64 RIP-relative prefixes: LEA/MOV (48 8D / 48 8B / 4C 8D) or E8/E9 rel32
                            std::string kind = "RIP_DISP32";
                            uint64_t instrVa = nextIp - 4;
                            if (off >= 3 && (raw[off - 3] == 0x48 || raw[off - 3] == 0x4C) && raw[off - 2] == 0x8D) {
                                kind = "LEA";
                                instrVa = nextIp - 7;
                            } else if (off >= 3 && (raw[off - 3] == 0x48 || raw[off - 3] == 0x4C) && raw[off - 2] == 0x8B) {
                                kind = "MOV";
                                instrVa = nextIp - 7;
                            } else if (off >= 1 && raw[off - 1] == 0xE8) {
                                kind = "CALL";
                                instrVa = nextIp - 5;
                            } else if (off >= 1 && raw[off - 1] == 0xE9) {
                                kind = "JMP";
                                instrVa = nextIp - 5;
                            }
                            out.push_back({instrVa, dst, std::move(kind)});
                        }
                    }
                });
            }
            for (auto& w : workers) w.join();
            for (auto& v : tlHits) {
                xrefs.insert(xrefs.end(), std::make_move_iterator(v.begin()), std::make_move_iterator(v.end()));
            }
            std::sort(xrefs.begin(), xrefs.end(), [](const XrefHit& a, const XrefHit& b) {
                return a.instrVa < b.instrVa;
            });
        }
    }

    const double dur = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::cout << "[xref_scan] " << binPath.filename().string() << " (" << std::fixed << std::setprecision(3) << dur << "s)\n";
    if (!strHits.empty()) {
        std::cout << "  Strings matched (" << strHits.size() << "):\n";
        for (size_t i = 0; i < std::min<size_t>(strHits.size(), 30); ++i) {
            std::cout << "    0x" << std::hex << strHits[i].va << std::dec << "  \"" << strHits[i].text << "\"\n";
        }
    }
    std::cout << "  .text RIP-relative XREFs (" << xrefs.size() << "):\n";
    for (size_t i = 0; i < std::min<size_t>(xrefs.size(), 60); ++i) {
        std::cout << "    0x" << std::hex << xrefs[i].instrVa << "  [" << xrefs[i].kind << "] -> 0x" << xrefs[i].targetVa << std::dec << "\n";
    }
    return 0;
}
