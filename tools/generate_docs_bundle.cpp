// generate_docs_bundle.cpp - Native C++20 Documentation Bundler (docs/*.md -> docs/docs-data.js)
// Zero external dependencies; compiles with MSVC x64 (/O2 /std:c++20 /EHsc /W4 /WX).

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace fs = std::filesystem;

namespace {

struct DocMeta {
    std::string id;
    std::string title;
    std::string category;
    std::string badge;
    int order = 50;
};

std::string ReadFile(const fs::path& p) {
    std::ifstream ifs(p, std::ios::binary | std::ios::ate);
    if (!ifs) return {};
    const auto sz = static_cast<size_t>(ifs.tellg());
    ifs.seekg(0);
    std::string s(sz, '\0');
    ifs.read(s.data(), static_cast<std::streamsize>(sz));
    return s;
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

// Parses metadata_map = { "file.md": { "id": ..., "title": ..., "category": ..., "badge": ..., "order": N }, ... }
std::unordered_map<std::string, DocMeta> ParseMetadataMap(const fs::path& pyPath) {
    std::unordered_map<std::string, DocMeta> out;
    std::string src = ReadFile(pyPath);
    size_t pos = src.find("metadata_map = {");
    if (pos == std::string::npos) return out;
    size_t braceStart = src.find('{', pos);
    size_t endMarker = src.find("\n}\n", braceStart);
    if (endMarker == std::string::npos) endMarker = src.find("\r\n}\r\n", braceStart);
    if (endMarker == std::string::npos) return out;
    std::string_view block(src.data() + braceStart, endMarker - braceStart + 2);

    auto extractField = [](std::string_view obj, std::string_view key) -> std::string {
        std::string needle = "\"" + std::string(key) + "\"";
        size_t kp = obj.find(needle);
        if (kp == std::string_view::npos) return {};
        size_t col = obj.find(':', kp + needle.size());
        if (col == std::string_view::npos) return {};
        size_t q1 = obj.find('"', col);
        if (q1 == std::string_view::npos) return {};
        size_t q2 = obj.find('"', q1 + 1);
        if (q2 == std::string_view::npos) return {};
        return std::string(obj.substr(q1 + 1, q2 - q1 - 1));
    };

    size_t p = 0;
    while (p < block.size()) {
        size_t mdPos = block.find(".md\"", p);
        if (mdPos == std::string_view::npos) break;
        size_t qStart = block.rfind('"', mdPos);
        if (qStart == std::string_view::npos) { p = mdPos + 4; continue; }
        std::string fname(block.substr(qStart + 1, mdPos + 3 - (qStart + 1)));
        size_t objStart = block.find('{', mdPos);
        size_t objEnd = block.find('}', objStart);
        if (objStart == std::string_view::npos || objEnd == std::string_view::npos) break;
        std::string_view obj = block.substr(objStart, objEnd - objStart + 1);
        DocMeta m;
        m.id = extractField(obj, "id");
        m.title = extractField(obj, "title");
        m.category = extractField(obj, "category");
        m.badge = extractField(obj, "badge");
        size_t ordPos = obj.find("\"order\"");
        if (ordPos != std::string_view::npos) {
            size_t col = obj.find(':', ordPos);
            if (col != std::string_view::npos) {
                m.order = std::atoi(std::string(obj.substr(col + 1)).c_str());
            }
        }
        out.emplace(std::move(fname), std::move(m));
        p = objEnd + 1;
    }
    return out;
}

} // namespace

int main([[maybe_unused]] int argc, char** argv) {
    fs::path exeDir = fs::absolute(argv[0]).parent_path();
    fs::path repoRoot = (exeDir.filename() == "tools") ? exeDir.parent_path() : fs::current_path();
    fs::path docsDir = repoRoot / "docs";
    fs::path pyMetaPath = repoRoot / "tools" / "generate_docs_bundle.py";

    auto metaMap = ParseMetadataMap(pyMetaPath);

    std::vector<fs::path> mdFiles;
    if (fs::exists(docsDir)) {
        for (const auto& e : fs::directory_iterator(docsDir)) {
            if (e.is_regular_file() && e.path().extension() == ".md") mdFiles.push_back(e.path());
        }
    }
    std::sort(mdFiles.begin(), mdFiles.end());

    struct Entry {
        std::string filename;
        DocMeta meta;
        std::string markdown;
    };
    std::vector<Entry> catalog;
    catalog.reserve(mdFiles.size());

    for (const auto& f : mdFiles) {
        std::string fname = f.filename().string();
        std::string content = ReadFile(f);
        // Normalize CRLF -> LF to match Python text read
        std::string norm;
        norm.reserve(content.size());
        for (char c : content) {
            if (c != '\r') norm.push_back(c);
        }

        DocMeta m;
        auto it = metaMap.find(fname);
        if (it != metaMap.end()) {
            m = it->second;
        } else {
            std::string stem = f.stem().string();
            size_t digEnd = 0;
            while (digEnd < stem.size() && std::isdigit(static_cast<unsigned char>(stem[digEnd]))) ++digEnd;
            m.order = (digEnd > 0) ? std::atoi(stem.substr(0, digEnd).c_str()) : 50;
            std::string rest = (digEnd > 0 && digEnd < stem.size() && stem[digEnd] == '_')
                ? stem.substr(digEnd + 1) : stem;
            m.id = rest;
            for (char& c : m.id) if (c == '_') c = '-';
            // First H1
            std::istringstream iss(norm);
            std::string line;
            while (std::getline(iss, line)) {
                if (line.rfind("# ", 0) == 0) {
                    m.title = line.substr(2);
                    break;
                }
            }
            if (m.title.empty()) m.title = rest;
            m.category = "Architecture & Tools";
            m.badge = "Architecture Spec";
        }
        catalog.push_back({std::move(fname), std::move(m), std::move(norm)});
    }

    std::stable_sort(catalog.begin(), catalog.end(), [](const Entry& a, const Entry& b) {
        return a.meta.order < b.meta.order;
    });

    fs::path outPath = docsDir / "docs-data.js";
    std::ofstream os(outPath, std::ios::binary | std::ios::trunc);
    os << "// Auto-generated by tools/generate_docs_bundle.cpp\n"
       << "window.CS2_DOCS_BUNDLE = [\n";
    for (size_t i = 0; i < catalog.size(); ++i) {
        const auto& e = catalog[i];
        os << "  {\n"
           << "    \"filename\": "; WriteEscapedJson(os, e.filename); os << ",\n"
           << "    \"id\": "; WriteEscapedJson(os, e.meta.id); os << ",\n"
           << "    \"title\": "; WriteEscapedJson(os, e.meta.title); os << ",\n"
           << "    \"category\": "; WriteEscapedJson(os, e.meta.category); os << ",\n"
           << "    \"badge\": "; WriteEscapedJson(os, e.meta.badge); os << ",\n"
           << "    \"order\": " << e.meta.order << ",\n"
           << "    \"markdown\": "; WriteEscapedJson(os, e.markdown); os << "\n"
           << "  }" << (i + 1 < catalog.size() ? "," : "") << "\n";
    }
    os << "];\n";
    std::cout << "Bundled " << catalog.size() << " documentation files into " << outPath.string() << "\n";
    return 0;
}
