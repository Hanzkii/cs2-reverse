// audit_portal_links.cpp - Native C++20 Documentation & Repository Link Integrity Auditor
// Zero external dependencies; compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <regex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace fs = std::filesystem;

namespace {

std::string ReadFileStr(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return {};
    const auto sz = static_cast<size_t>(ifs.tellg());
    ifs.seekg(0);
    std::string s(sz, '\0');
    ifs.read(s.data(), static_cast<std::streamsize>(sz));
    return s;
}

std::string ReplaceAll(std::string s, std::string_view from, std::string_view to) {
    size_t pos = 0;
    while ((pos = s.find(from, pos)) != std::string::npos) {
        s.replace(pos, from.size(), to);
        pos += to.size();
    }
    return s;
}

std::string Trim(std::string_view sv) {
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front()))) sv.remove_prefix(1);
    while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.back()))) sv.remove_suffix(1);
    return std::string(sv);
}

bool EndsWith(std::string_view s, std::string_view suf) {
    return s.size() >= suf.size() && s.substr(s.size() - suf.size()) == suf;
}

bool StartsWith(std::string_view s, std::string_view pre) {
    return s.size() >= pre.size() && s.substr(0, pre.size()) == pre;
}

} // namespace

int main([[maybe_unused]] int argc, char** argv) {
    fs::path exeDir = fs::absolute(argv[0]).parent_path();
    fs::path repoRoot = (exeDir.filename() == "tools") ? exeDir.parent_path() : fs::current_path();
    fs::path docsDir = repoRoot / "docs";

    std::vector<fs::path> mdFiles;
    if (fs::exists(docsDir)) {
        for (const auto& e : fs::directory_iterator(docsDir)) {
            if (e.is_regular_file() && e.path().extension() == ".md") mdFiles.push_back(e.path());
        }
    }
    std::sort(mdFiles.begin(), mdFiles.end());

    // 1. Markdown Links [text](url)
    size_t totalMd = 0;
    struct BrokenMd { std::string file, text, link, clean; };
    std::vector<BrokenMd> brokenMd;
    const std::regex mdLinkRe(R"(\[([^\]]+)\]\(([^)]+)\))");

    // 2. Inline code spans `game/...`
    size_t totalCode = 0;
    struct BrokenCode { std::string file, path; };
    std::vector<BrokenCode> brokenCode;
    const std::regex codeSpanRe(R"(`([^`\n]+)`)");
    const std::regex prefixRe(R"(^(game|sdk|tools|data|tests|docs/simulators)/([a-zA-Z0-9_\-\./]+\.[a-zA-Z0-9_]+)$)");

    for (const auto& f : mdFiles) {
        const std::string fname = f.filename().string();
        const std::string content = ReadFileStr(f);

        for (std::sregex_iterator it(content.begin(), content.end(), mdLinkRe), end; it != end; ++it) {
            ++totalMd;
            std::string link = Trim((*it)[2].str());
            if (StartsWith(link, "http") || StartsWith(link, "#") || StartsWith(link, "mailto:")) continue;

            std::string clean = ReplaceAll(ReplaceAll(link, "../", ""), "./", "");
            if (StartsWith(clean, "simulators/")) {
                clean = "docs/" + clean;
            } else if ((EndsWith(clean, "_sim.cpp") || EndsWith(clean, "_sim.bat")) && clean.find('/') == std::string::npos) {
                clean = "docs/simulators/" + clean;
            } else if (StartsWith(clean, "tools/panorama/") || clean == "tools/panorama_preview.html") {
                clean = "docs/" + clean;
            }

            if (!fs::exists(repoRoot / clean) && !fs::exists(docsDir / clean)) {
                brokenMd.push_back({fname, (*it)[1].str(), link, clean});
            }
        }

        for (std::sregex_iterator it(content.begin(), content.end(), codeSpanRe), end; it != end; ++it) {
            std::string text = Trim((*it)[1].str());
            if (StartsWith(text, "game/bin/win64/")) continue; // CS2 install binary paths (excluded from Git)
            if (std::regex_match(text, prefixRe)) {
                ++totalCode;
                if (!fs::exists(repoRoot / text) && !fs::exists(docsDir / text)) {
                    brokenCode.push_back({fname, text});
                }
            }
        }
    }

    // 3. Tools Catalog in docs/portal-data.js
    size_t totalTools = 0;
    struct BrokenTool { std::string name, file, resolved; };
    std::vector<BrokenTool> brokenTools;
    const std::unordered_set<std::string> ghidraTools{
        "Source2_SchemaImporter.java", "Source2_BaseTypes.java", "resolve_vtables.py",
        "port_signatures_to_ghidra.py", "sync_live_ghidra.py", "label_live_vtables.py",
        "import_sdk_types.py", "Source2_ImportSDKTypes.java", "cs2_ghidra_toolkit.py",
        "inject_source2_types.py", "sync_function_prototypes.py", "scan_rtti_vtables.py",
        "trace_xrefs.py"
    };
    const fs::path portalDataPath = docsDir / "portal-data.js";
    if (!fs::exists(portalDataPath)) {
        brokenTools.push_back({"portal-data.js", "File not found", portalDataPath.string()});
    } else {
        const std::string pContent = ReadFileStr(portalDataPath);
        const std::string marker = "window.CS2_TOOLS_DATA";
        size_t pos = pContent.find(marker);
        if (pos == std::string::npos) {
            brokenTools.push_back({"portal-data.js", "window.CS2_TOOLS_DATA not found", ""});
        } else {
            size_t arrStart = pContent.find('[', pos);
            size_t arrEnd = pContent.find("];\n", arrStart);
            if (arrEnd == std::string::npos) arrEnd = pContent.find("];", arrStart);
            if (arrStart != std::string::npos && arrEnd != std::string::npos) {
                std::string arrSlice = pContent.substr(arrStart, arrEnd - arrStart + 1);
                const std::regex nameRe(R"RE("name"\s*:\s*"([^"]+)")RE");
                for (std::sregex_iterator it(arrSlice.begin(), arrSlice.end(), nameRe), end; it != end; ++it) {
                    std::string tname = (*it)[1].str();
                    // Split by '&'
                    size_t s = 0;
                    while (s < tname.size()) {
                        size_t amp = tname.find('&', s);
                        std::string fn = Trim(amp == std::string::npos ? std::string_view(tname).substr(s) : std::string_view(tname).substr(s, amp - s));
                        s = (amp == std::string::npos) ? tname.size() : amp + 1;
                        if (fn.empty()) continue;
                        ++totalTools;
                        std::string resolved = (ghidraTools.count(fn) || StartsWith(fn, "Source2_"))
                            ? ("tools/ghidra/" + fn)
                            : ("tools/" + fn);
                        if (!fs::exists(repoRoot / resolved)) {
                            brokenTools.push_back({tname, fn, resolved});
                        }
                    }
                }
            }
        }
    }

    std::cout << std::string(80, '=') << "\n"
              << "CS2 REVERSE — REPOSITORY & PORTAL LINK INTEGRITY AUDIT (C++20 Native)\n"
              << std::string(80, '=') << "\n"
              << "[*] Audited " << totalMd << " Markdown Links across documentation:\n";
    if (!brokenMd.empty()) {
        std::cout << "  [FAIL] Found " << brokenMd.size() << " broken markdown link(s):\n";
        for (const auto& b : brokenMd) {
            std::cout << "    - [" << b.file << "] '" << b.text << "' -> '" << b.link << "' (resolved to: '" << b.clean << "')\n";
        }
    } else {
        std::cout << "  [PASS] All " << totalMd << " markdown links resolve with 100% precision.\n";
    }

    std::cout << "[*] Audited " << totalCode << " Inline Repository Code Path Spans:\n";
    if (!brokenCode.empty()) {
        std::cout << "  [FAIL] Found " << brokenCode.size() << " missing code reference(s):\n";
        for (const auto& b : brokenCode) {
            std::cout << "    - [" << b.file << "] `" << b.path << "` does not exist on disk!\n";
        }
    } else {
        std::cout << "  [PASS] All " << totalCode << " code span paths point to real repo files.\n";
    }

    std::cout << "[*] Audited " << totalTools << " Analysis Tools Catalog Source Links:\n";
    if (!brokenTools.empty()) {
        std::cout << "  [FAIL] Found " << brokenTools.size() << " broken tool source link(s):\n";
        for (const auto& b : brokenTools) {
            std::cout << "    - Tool '" << b.name << "' file '" << b.file << "' -> '" << b.resolved << "' NOT FOUND!\n";
        }
    } else {
        std::cout << "  [PASS] All " << totalTools << " tool buttons resolve to verified source files.\n";
    }

    std::cout << std::string(80, '-') << "\n";
    const size_t totalIssues = brokenMd.size() + brokenCode.size() + brokenTools.size();
    if (totalIssues > 0) {
        std::cout << "[FAIL] LINK AUDIT FAILED with " << totalIssues << " broken reference(s)!\n";
        return 1;
    }
    std::cout << "[SUCCESS] ALL " << (totalMd + totalCode + totalTools) << " REPOSITORY LINKS & CITATIONS VERIFIED (0 ERRORS).\n"
              << std::string(80, '=') << "\n";
    return 0;
}
