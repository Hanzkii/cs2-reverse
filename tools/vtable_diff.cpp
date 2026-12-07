// vtable_diff.cpp - Native C++20 MSVC x64 RTTI & VTable Extractor / Differ
// Zero external dependencies; compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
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

    bool IsCodeVA(uint64_t va) const noexcept {
        if (va < imageBase) return false;
        const uint64_t rva = va - imageBase;
        for (const auto& s : sections) {
            if (s.name == ".text" && rva >= s.rva && rva < static_cast<uint64_t>(s.rva) + s.vsize) return true;
        }
        return false;
    }
};

struct VTableInfo {
    std::string className;
    uint64_t vtableVa = 0;
    uint32_t methodCount = 0;
};

std::map<std::string, VTableInfo> ExtractVTables(const PEImage& pe) {
    std::map<std::string, VTableInfo> out;
    const uint8_t* raw = pe.data.data();
    const size_t sz = pe.data.size();

    // 1. Find all ".?AV" TypeDescriptor names in .data / .rdata
    std::unordered_map<uint32_t, std::string> tdRvaToName;
    for (const auto& s : pe.sections) {
        if (s.name != ".data" && s.name != ".rdata") continue;
        const size_t start = s.roff;
        const size_t end = std::min(sz, static_cast<size_t>(s.roff) + s.rsize);
        for (size_t off = start; off + 24 < end; ++off) {
            if (raw[off] == '.' && raw[off + 1] == '?' && raw[off + 2] == 'A' && raw[off + 3] == 'V') {
                size_t e = off + 4;
                while (e < end && raw[e] != 0 && (e - off) < 160) ++e;
                if (e < end && raw[e] == 0 && off >= 16) {
                    const uint64_t tdVa = pe.OffsetToVA(off - 16);
                    if (tdVa >= pe.imageBase) {
                        std::string mangled(reinterpret_cast<const char*>(raw + off + 4), e - (off + 4));
                        auto at = mangled.find("@@");
                        if (at != std::string::npos) mangled.resize(at);
                        tdRvaToName[static_cast<uint32_t>(tdVa - pe.imageBase)] = std::move(mangled);
                    }
                }
            }
        }
    }

    // 2. Find _s__RTTICompleteObjectLocator in .rdata (signature==1, offset==0, cdOffset==0, pTypeDescriptor==tdRva)
    std::unordered_map<uint64_t, std::string> colVaToClass;
    for (const auto& s : pe.sections) {
        if (s.name != ".rdata") continue;
        const size_t start = s.roff;
        const size_t end = std::min(sz, static_cast<size_t>(s.roff) + s.rsize);
        for (size_t off = start; off + 24 <= end; off += 4) {
            uint32_t sig = 0, voff = 0, cdoff = 0, tdRva = 0, chdRva = 0, selfRva = 0;
            std::memcpy(&sig, raw + off, 4);
            if (sig != 1) continue;
            std::memcpy(&voff, raw + off + 4, 4);
            std::memcpy(&cdoff, raw + off + 8, 4);
            std::memcpy(&tdRva, raw + off + 12, 4);
            std::memcpy(&chdRva, raw + off + 16, 4);
            if (off + 24 <= end) std::memcpy(&selfRva, raw + off + 20, 4);
            if (voff != 0 || cdoff != 0) continue;
            const uint64_t colVa = pe.OffsetToVA(off);
            if (colVa >= pe.imageBase && selfRva == static_cast<uint32_t>(colVa - pe.imageBase)) {
                auto it = tdRvaToName.find(tdRva);
                if (it != tdRvaToName.end()) {
                    colVaToClass[colVa] = it->second;
                }
            }
        }
    }

    // 3. Scan .rdata for pointers to COL (vtable[-1] == colVa) followed by .text method pointers
    for (const auto& s : pe.sections) {
        if (s.name != ".rdata") continue;
        const size_t start = s.roff;
        const size_t end = std::min(sz, static_cast<size_t>(s.roff) + s.rsize);
        for (size_t off = start; off + 16 <= end; off += 8) {
            uint64_t ptr = 0;
            std::memcpy(&ptr, raw + off, 8);
            auto it = colVaToClass.find(ptr);
            if (it == colVaToClass.end()) continue;
            uint32_t count = 0;
            size_t mOff = off + 8;
            while (mOff + 8 <= end && count < 512) {
                uint64_t fn = 0;
                std::memcpy(&fn, raw + mOff, 8);
                if (!pe.IsCodeVA(fn)) break;
                ++count;
                mOff += 8;
            }
            if (count > 0) {
                const uint64_t vtVa = pe.OffsetToVA(off + 8);
                auto existing = out.find(it->second);
                if (existing == out.end() || count > existing->second.methodCount) {
                    out[it->second] = {it->second, vtVa, count};
                }
            }
        }
    }
    return out;
}

std::string Lower(std::string_view sv) {
    std::string out(sv);
    for (char& c : out) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return out;
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage:\n"
                  << "  vtable_diff.exe <binary.dll> [--filter <substr>]\n"
                  << "  vtable_diff.exe <old.dll> <new.dll> [--filter <substr>]\n";
        return 1;
    }

    fs::path p1 = argv[1];
    fs::path p2;
    std::string filter;
    for (int i = 2; i < argc; ++i) {
        std::string_view a = argv[i];
        if (a == "--filter" && i + 1 < argc) filter = Lower(argv[++i]);
        else if (p2.empty() && a.rfind("--", 0) != 0) p2 = a;
    }

    const auto t0 = std::chrono::steady_clock::now();
    PEImage pe1;
    if (!pe1.Load(p1)) {
        std::cerr << "Error: Cannot load " << p1 << "\n";
        return 1;
    }
    auto vt1 = ExtractVTables(pe1);

    if (p2.empty()) {
        const double dur = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        size_t shown = 0;
        std::cout << "[vtable_diff] " << p1.filename().string() << ": " << vt1.size()
                  << " RTTI vtables extracted in " << std::fixed << std::setprecision(3) << dur << "s\n";
        for (const auto& [name, info] : vt1) {
            if (!filter.empty() && Lower(name).find(filter) == std::string::npos) continue;
            if (shown++ < 80) {
                std::cout << "  " << std::left << std::setw(42) << name
                          << " | VTable: 0x" << std::hex << info.vtableVa << std::dec
                          << " | Slots: " << info.methodCount << "\n";
            }
        }
        return 0;
    }

    PEImage pe2;
    if (!pe2.Load(p2)) {
        std::cerr << "Error: Cannot load " << p2 << "\n";
        return 1;
    }
    auto vt2 = ExtractVTables(pe2);
    const double dur = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();

    size_t added = 0, removed = 0, changed = 0;
    std::vector<std::string> lines;
    for (const auto& [name, i2] : vt2) {
        if (!filter.empty() && Lower(name).find(filter) == std::string::npos) continue;
        auto it1 = vt1.find(name);
        if (it1 == vt1.end()) {
            ++added;
            lines.push_back("  [ADDED]   " + name + " (slots=" + std::to_string(i2.methodCount) + ")");
        } else if (it1->second.methodCount != i2.methodCount) {
            ++changed;
            lines.push_back("  [CHANGED] " + name + " (" + std::to_string(it1->second.methodCount) +
                            " -> " + std::to_string(i2.methodCount) + " slots)");
        }
    }
    for (const auto& [name, i1] : vt1) {
        if (!filter.empty() && Lower(name).find(filter) == std::string::npos) continue;
        if (vt2.find(name) == vt2.end()) {
            ++removed;
            lines.push_back("  [REMOVED] " + name + " (was " + std::to_string(i1.methodCount) + " slots)");
        }
    }

    std::cout << "[vtable_diff] " << p1.filename().string() << " -> " << p2.filename().string()
              << " (" << std::fixed << std::setprecision(3) << dur << "s)\n"
              << "  Old: " << vt1.size() << " | New: " << vt2.size()
              << " | Added: " << added << " | Removed: " << removed << " | SlotChanged: " << changed << "\n";
    for (size_t i = 0; i < std::min<size_t>(lines.size(), 80); ++i) {
        std::cout << lines[i] << "\n";
    }
    return 0;
}
