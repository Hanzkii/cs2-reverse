#pragma once

#include "../../sdk/include/localize/ilocalize.hpp"
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cs2::localize {

struct TokenModifiers_t {
    std::string m_BaseToken;
    char        m_cFormatModifier{0}; // :f, :g, :l, :n, :p
    std::string m_InlineArgs;         // {...}
};

class CLocalize final : public ILocalize {
public:
    CLocalize() = default;
    ~CLocalize() override = default;

    // IAppSystem lifecycle
    bool Connect(void* (*factory)(const char*, int*)) override;
    void Disconnect() override;
    int  Init() override;
    void Shutdown() override;

    // Token storage & lookup (0x180001da0, 0x1800016c0)
    bool AddString(const char* pszTokenName, const char* pszText, const char* pszFileName = nullptr) override;
    const char* Find(const char* pszTokenName) const override;
    void RemoveAll() override;

    // 0x180001330: Parses trailing :f/:g/:l/:n/:p and {...} modifiers on token keys
    static TokenModifiers_t ParseTokenModifiers(std::string_view token);

    // 0x18000efb0 / 0x1800102d0: BOM detection and UTF-16LE -> UTF-8 transcoding
    static TextEncoding_t DetectBOM(const uint8_t* pData, size_t nBytes, size_t& outHeaderBytes);
    static std::string DecodeBufferToUTF8(const uint8_t* pData, size_t nBytes);

    // 0x18000e9d0: Korean UTF-8 Hangul jongseong (final consonant) particle selector
    static std::string ResolveKoreanParticles(std::string_view text);

    void SetLanguageId(int32_t nLangId) { m_nLanguageId = nLangId; }
    int32_t GetLanguageId() const { return m_nLanguageId; }
    void SetFlags(uint32_t nFlags) { m_nFlags = nFlags; }
    uint32_t GetFlags() const { return m_nFlags; }
    void SetKoreanParticleProcessing(bool bEnabled) { m_bKoreanParticles = bEnabled; }
    size_t GetTokenCount() const { return m_TokenIndexMap.size(); }

private:
    static std::string ToLowerAscii(std::string_view s);

    void* (*m_pFactory)(const char*, int*){nullptr};
    int32_t  m_nLanguageId{0};                    // +0x44 (e.g. 0x15 = Korean)
    uint32_t m_nFlags{LOCALIZE_FLAG_NONE};        // +0x68
    bool     m_bInitialized{false};               // +0x220
    bool     m_bKoreanParticles{false};           // +0x221
    bool     m_bTrackAccess{false};               // +0x224
    bool     m_bShutdown{false};                  // +0x225
    ILocalize* m_pFallbackProvider{nullptr};      // +0x230

    std::unordered_map<std::string, uint32_t> m_TokenIndexMap; // +0x238 (case-insensitive)
    std::vector<LocalizedValueEntry_t> m_ValueEntries;         // +0x288
    std::vector<char> m_StringPool;                            // +0x2a0 (CUtlStringPool)
    std::vector<uint32_t> m_ICUBuffer;                         // +0x2c0
};

} // namespace cs2::localize
