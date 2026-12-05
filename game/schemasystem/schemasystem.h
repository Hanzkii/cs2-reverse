#ifndef CS2_SCHEMASYSTEM_H
#define CS2_SCHEMASYSTEM_H

#include "../../sdk/include/schemasystem/ischemasystem.hpp"
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace cs2::schemasystem {

struct SchemaField {
    std::string name;
    std::string type;
    int32_t offset;
};

struct SchemaClass {
    std::string name;
    std::string moduleName;
    int32_t size;
    std::unordered_map<std::string, SchemaField> fields;
};

struct SchemaEnum {
    std::string name;
    std::string moduleName;
    uint8_t sizeBytes{4};
    std::unordered_map<std::string, int64_t> enumerators;
};

// Reconstructed 256-bucket type scope (CSchemaSystemTypeScope in schemasystem.dll)
class CSchemaSystemTypeScope {
public:
    explicit CSchemaSystemTypeScope(std::string scopeName, CSchemaSystemTypeScope* pParent = nullptr);

    void RegisterDeclaredClass(SchemaClass cls);
    void RegisterDeclaredEnum(SchemaEnum enm);
    [[nodiscard]] const SchemaClass* FindDeclaredClass(std::string_view name) const;
    [[nodiscard]] const SchemaEnum*  FindDeclaredEnum(std::string_view name) const;

    // 0x180014d90: Promotes unresolved local types to !GlobalTypes
    size_t PromoteUnresolvedAndGlobalTypes();

    const std::string& GetScopeName() const { return m_ScopeName; }
    size_t GetClassCount() const { return m_ClassCount; }
    size_t GetEnumCount() const { return m_EnumCount; }

private:
    std::string m_ScopeName;
    CSchemaSystemTypeScope* m_pParentScope{nullptr}; // +0x108
    std::array<std::vector<SchemaClass>, SCHEMA_HASH_BUCKETS> m_ClassBuckets; // +0x560
    std::array<std::vector<SchemaEnum>, SCHEMA_HASH_BUCKETS>  m_EnumBuckets;  // +0x1dd0
    size_t m_ClassCount{0};
    size_t m_EnumCount{0};
};

/**
 * @brief Reconstructed CSchemaSystem from schemasystem.dll
 * Verified MurmurHash2 implementation matching schemasystem.dll @ 0x180010380.
 */
class CSchemaSystem {
public:
    static CSchemaSystem& Get();

    static constexpr uint32_t MurmurHash2(std::string_view str, uint32_t seed = SCHEMA_MURMUR_SEED_TYPE) noexcept {
        const uint32_t len = static_cast<uint32_t>(str.length());
        if (len == 0) return 0;

        constexpr uint32_t m = 0x5bd1e995;
        constexpr int r = 24;

        uint32_t h = len ^ seed;
        const char* data = str.data();
        uint32_t remaining = len;

        while (remaining >= 4) {
            uint32_t k = static_cast<uint8_t>(data[0]) |
                        (static_cast<uint8_t>(data[1]) << 8) |
                        (static_cast<uint8_t>(data[2]) << 16) |
                        (static_cast<uint8_t>(data[3]) << 24);

            k *= m;
            k ^= k >> r;
            k *= m;

            h *= m;
            h ^= k;

            data += 4;
            remaining -= 4;
        }

        if (remaining == 3) h ^= static_cast<uint8_t>(data[2]) << 16;
        if (remaining >= 2) h ^= static_cast<uint8_t>(data[1]) << 8;
        if (remaining >= 1) {
            h ^= static_cast<uint8_t>(data[0]);
            h *= m;
        }

        h ^= h >> 13;
        h *= m;
        h ^= h >> 15;

        return h;
    }

    // 0x180008bb0: Case-insensitive MurmurHash2
    static constexpr uint32_t MurmurHash2LowerCase(std::string_view str, uint32_t seed = SCHEMA_MURMUR_SEED_TYPE) noexcept {
        const uint32_t len = static_cast<uint32_t>(str.length());
        if (len == 0) return 0;

        constexpr uint32_t m = 0x5bd1e995;
        constexpr int r = 24;
        auto toLower = [](char c) constexpr -> uint8_t {
            return (c >= 'A' && c <= 'Z') ? static_cast<uint8_t>(c + ('a' - 'A')) : static_cast<uint8_t>(c);
        };

        uint32_t h = len ^ seed;
        const char* data = str.data();
        uint32_t remaining = len;

        while (remaining >= 4) {
            uint32_t k = toLower(data[0]) |
                        (static_cast<uint32_t>(toLower(data[1])) << 8) |
                        (static_cast<uint32_t>(toLower(data[2])) << 16) |
                        (static_cast<uint32_t>(toLower(data[3])) << 24);
            k *= m;
            k ^= k >> r;
            k *= m;
            h *= m;
            h ^= k;
            data += 4;
            remaining -= 4;
        }

        if (remaining == 3) h ^= static_cast<uint32_t>(toLower(data[2])) << 16;
        if (remaining >= 2) h ^= static_cast<uint32_t>(toLower(data[1])) << 8;
        if (remaining >= 1) {
            h ^= toLower(data[0]);
            h *= m;
        }
        h ^= h >> 13;
        h *= m;
        h ^= h >> 15;
        return h;
    }

    void RegisterClass(const std::string& moduleName, const std::string& className, int32_t classSize);
    void RegisterField(const std::string& className, const std::string& fieldName, const std::string& type, int32_t offset);

    [[nodiscard]] const SchemaClass* FindDeclaredClass(const std::string& className) const;
    [[nodiscard]] int32_t GetFieldOffset(const std::string& className, const std::string& fieldName) const;

    // 0x180011350: Finds or creates a module CSchemaSystemTypeScope
    CSchemaSystemTypeScope* FindOrCreateTypeScopeForModule(std::string_view moduleName);
    CSchemaSystemTypeScope& GetGlobalTypeScope() { return m_GlobalScope; }

    // 0x1800058f0: Validates compiled class size/field alignment against registered scope
    bool VerifySchemaBindingConsistency(std::string_view className, int32_t expectedSize) const;

private:
    CSchemaSystem();
    CSchemaSystemTypeScope m_GlobalScope{GLOBAL_TYPE_SCOPE_NAME, nullptr};
    std::unordered_map<std::string, CSchemaSystemTypeScope> m_TypeScopes; // +0x198
    std::unordered_map<std::string, SchemaClass> m_Classes;
};

} // namespace cs2::schemasystem

#endif // CS2_SCHEMASYSTEM_H
