#include "localize.hpp"
#include <cstring>

namespace cs2::localize {

std::string CLocalize::ToLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + ('a' - 'A'));
        }
    }
    return out;
}

bool CLocalize::Connect(void* (*factory)(const char*, int*)) {
    m_pFactory = factory;
    return m_pFactory != nullptr;
}

void CLocalize::Disconnect() {
    m_pFactory = nullptr;
}

int CLocalize::Init() {
    m_bInitialized = true;
    m_bShutdown = false;
    return 1;
}

void CLocalize::Shutdown() {
    m_bShutdown = true;
    m_bInitialized = false;
    RemoveAll();
}

void CLocalize::RemoveAll() {
    m_TokenIndexMap.clear();
    m_ValueEntries.clear();
    m_StringPool.clear();
    m_ICUBuffer.clear();
}

bool CLocalize::AddString(const char* pszTokenName, const char* pszText, const char* pszFileName) {
    (void)pszFileName;
    if (!pszTokenName || !pszText || pszTokenName[0] == '\0') {
        return false;
    }

    const std::string key = ToLowerAscii(pszTokenName);
    const uint32_t poolOffset = static_cast<uint32_t>(m_StringPool.size());
    const size_t textLen = std::strlen(pszText);
    m_StringPool.insert(m_StringPool.end(), pszText, pszText + textLen + 1);

    LocalizedValueEntry_t entry{};
    entry.m_nStringPoolOffset = poolOffset;
    entry.m_nNextVariantIndex = -1;
    entry.m_nBytecodeIndex = -1;

    const auto existing = m_TokenIndexMap.find(key);
    if (existing != m_TokenIndexMap.end()) {
        if ((m_nFlags & LOCALIZE_FLAG_LOG_CONFLICTS) != 0) {
            return false;
        }
        entry.m_nNextVariantIndex = static_cast<int32_t>(existing->second);
    }

    const uint32_t newIdx = static_cast<uint32_t>(m_ValueEntries.size());
    m_ValueEntries.push_back(entry);
    m_TokenIndexMap[key] = newIdx;
    return true;
}

const char* CLocalize::Find(const char* pszTokenName) const {
    if (!pszTokenName || pszTokenName[0] == '\0') {
        return nullptr;
    }
    std::string_view sv(pszTokenName);
    if (sv.front() == '#') {
        sv.remove_prefix(1);
    }
    const TokenModifiers_t mods = ParseTokenModifiers(sv);
    const auto it = m_TokenIndexMap.find(ToLowerAscii(mods.m_BaseToken));
    if (it != m_TokenIndexMap.end() && it->second < m_ValueEntries.size()) {
        const uint32_t off = m_ValueEntries[it->second].m_nStringPoolOffset;
        if (off < m_StringPool.size()) {
            return m_StringPool.data() + off;
        }
    }
    if (m_pFallbackProvider) {
        return m_pFallbackProvider->Find(pszTokenName);
    }
    return nullptr;
}

TokenModifiers_t CLocalize::ParseTokenModifiers(std::string_view token) {
    TokenModifiers_t out;
    const size_t bracePos = token.find('{');
    if (bracePos != std::string_view::npos) {
        out.m_InlineArgs = std::string(token.substr(bracePos));
        token = token.substr(0, bracePos);
    }
    if (token.size() >= 2 && token[token.size() - 2] == ':') {
        const char mod = token.back();
        if (mod == 'f' || mod == 'g' || mod == 'l' || mod == 'n' || mod == 'p') {
            out.m_cFormatModifier = mod;
            token.remove_suffix(2);
        }
    }
    out.m_BaseToken = std::string(token);
    return out;
}

TextEncoding_t CLocalize::DetectBOM(const uint8_t* pData, size_t nBytes, size_t& outHeaderBytes) {
    outHeaderBytes = 0;
    if (!pData) {
        return TextEncoding_t::UTF8_NoBOM;
    }
    if (nBytes >= 3 && pData[0] == 0xEF && pData[1] == 0xBB && pData[2] == 0xBF) {
        outHeaderBytes = 3;
        return TextEncoding_t::UTF8_BOM;
    }
    if (nBytes >= 2 && pData[0] == 0xFF && pData[1] == 0xFE) {
        outHeaderBytes = 2;
        return TextEncoding_t::UTF16_LE;
    }
    return TextEncoding_t::UTF8_NoBOM;
}

std::string CLocalize::DecodeBufferToUTF8(const uint8_t* pData, size_t nBytes) {
    if (!pData || nBytes == 0) {
        return {};
    }
    size_t hdr = 0;
    const TextEncoding_t enc = DetectBOM(pData, nBytes, hdr);
    if (enc != TextEncoding_t::UTF16_LE) {
        return std::string(reinterpret_cast<const char*>(pData + hdr), nBytes - hdr);
    }

    std::string out;
    out.reserve((nBytes - hdr) / 2);
    for (size_t i = hdr; i + 1 < nBytes; i += 2) {
        uint32_t cp = static_cast<uint32_t>(pData[i]) | (static_cast<uint32_t>(pData[i + 1]) << 8);
        if (cp >= 0xD800u && cp <= 0xDBFFu && i + 3 < nBytes) {
            const uint32_t lo = static_cast<uint32_t>(pData[i + 2]) | (static_cast<uint32_t>(pData[i + 3]) << 8);
            if (lo >= 0xDC00u && lo <= 0xDFFFu) {
                cp = 0x10000u + (((cp - 0xD800u) << 10) | (lo - 0xDC00u));
                i += 2;
            }
        }
        if (cp < 0x80u) {
            out.push_back(static_cast<char>(cp));
        } else if (cp < 0x800u) {
            out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else if (cp < 0x10000u) {
            out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        } else {
            out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
            out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
        }
    }
    return out;
}

std::string CLocalize::ResolveKoreanParticles(std::string_view text) {
    // 0x18000e9d0: Inspects preceding Hangul syllable (U+AC00..U+D7A3) for jongseong:
    // (codepoint - 0xAC00) % 28 != 0 selects the first '|'-delimited particle; else second.
    std::string out;
    out.reserve(text.size());
    uint32_t lastCodepoint = 0;

    for (size_t i = 0; i < text.size();) {
        const uint8_t b0 = static_cast<uint8_t>(text[i]);
        if (b0 == '|' && lastCodepoint >= 0xAC00u && lastCodepoint <= 0xD7A3u) {
            const bool hasJongseong = ((lastCodepoint - 0xAC00u) % 28u) != 0u;
            const size_t sep = i;
            size_t end = sep + 1;
            while (end < text.size() && text[end] != ' ' && text[end] != '\t' && text[end] != '\n') {
                ++end;
            }
            if (!hasJongseong) {
                // Replace previously appended first option with second option after '|'
                while (!out.empty() && out.back() != ' ' && out.back() != '\t' && (static_cast<uint8_t>(out.back()) & 0x80u) == 0) {
                    out.pop_back();
                }
                out.append(text.substr(sep + 1, end - (sep + 1)));
            }
            i = end;
            lastCodepoint = 0;
            continue;
        }

        if ((b0 & 0x80u) == 0) {
            lastCodepoint = b0;
            out.push_back(text[i++]);
        } else if ((b0 & 0xE0u) == 0xC0u && i + 1 < text.size()) {
            const uint8_t b1 = static_cast<uint8_t>(text[i + 1]);
            lastCodepoint = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            out.append(text.substr(i, 2));
            i += 2;
        } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < text.size()) {
            const uint8_t b1 = static_cast<uint8_t>(text[i + 1]);
            const uint8_t b2 = static_cast<uint8_t>(text[i + 2]);
            lastCodepoint = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            out.append(text.substr(i, 3));
            i += 3;
        } else {
            lastCodepoint = 0;
            out.push_back(text[i++]);
        }
    }
    return out;
}

} // namespace cs2::localize
