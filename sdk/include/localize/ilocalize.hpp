#pragma once

#include <cstdint>
#include <cstddef>
#include <string_view>

namespace cs2::localize {

// Exported AppSystem interface identifier in localize.dll
inline constexpr const char* LOCALIZE_INTERFACE_VERSION = "Localize_001";

// CLocalize::m_nFlags (+0x68) bitmask
enum LocalizeFlags_t : uint32_t {
    LOCALIZE_FLAG_NONE                  = 0x000u,
    LOCALIZE_FLAG_SKIP_ENGLISH_FALLBACK = 0x002u,
    LOCALIZE_FLAG_LOG_CONFLICTS         = 0x01Cu,
    LOCALIZE_FLAG_ALLOW_ABS_PATHS       = 0x040u,
    LOCALIZE_FLAG_STRICT_LANGUAGE       = 0x080u,
    LOCALIZE_FLAG_WARN_DUPLICATE_FILE   = 0x100u,
};

// 32-byte localized value entry stored in CLocalize::m_ValueEntries (+0x288)
struct LocalizedValueEntry_t {
    uint32_t m_nStringPoolOffset{0};   // +0x00
    int32_t  m_nNextVariantIndex{-1};  // +0x04
    int32_t  m_nBytecodeIndex{-1};     // +0x08: compiled ICU MessageFormat bytecode index
    uint32_t m_nReserved[4]{};         // +0x0C..+0x1B
    uint8_t  m_nFlags{0};              // +0x1C
    uint8_t  m_nGender{0};             // +0x1D
    uint8_t  m_nPlurality{0};          // +0x1E
    uint8_t  m_nPad{0};                // +0x1F
};
static_assert(sizeof(LocalizedValueEntry_t) == 0x20);

enum class TextEncoding_t : uint8_t {
    UTF8_NoBOM = 0,
    UTF8_BOM   = 1,
    UTF16_LE   = 2,
};

// Case-insensitive FNV-1a 32-bit hash used by CLocalize::m_TokenMap (+0x238)
constexpr uint32_t HashTokenFNV1a(std::string_view key) noexcept {
    uint32_t h = 0x811C9DC5u;
    for (unsigned char c : key) {
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<unsigned char>(c + ('a' - 'A'));
        }
        h ^= c;
        h *= 0x01000193u;
    }
    return h;
}

class ILocalize {
public:
    virtual ~ILocalize() = default;
    virtual bool Connect(void* (*factory)(const char*, int*)) = 0;
    virtual void Disconnect() = 0;
    virtual int  Init() = 0;
    virtual void Shutdown() = 0;

    virtual bool AddString(const char* pszTokenName, const char* pszText, const char* pszFileName = nullptr) = 0;
    virtual const char* Find(const char* pszTokenName) const = 0;
    virtual void RemoveAll() = 0;
};

} // namespace cs2::localize
