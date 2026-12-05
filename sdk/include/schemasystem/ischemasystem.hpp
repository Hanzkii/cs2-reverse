#pragma once

#include <cstdint>
#include <cstddef>

namespace cs2::schemasystem {

inline constexpr const char* SCHEMASYSTEM_INTERFACE_VERSION = "SchemaSystem_001";
inline constexpr const char* GLOBAL_TYPE_SCOPE_NAME       = "!GlobalTypes";

inline constexpr uint32_t SCHEMA_MURMUR_SEED_TYPE  = 0xbaadfeedu;
inline constexpr uint32_t SCHEMA_MURMUR_SEED_KV3   = 0x31415926u;
inline constexpr uint32_t SCHEMA_HASH_BUCKETS      = 256u;
inline constexpr uint32_t SCHEMA_BUILTIN_COUNT     = 14u;
inline constexpr uint32_t SCHEMA_ATOMIC_INFO_COUNT = 47u;

// CSchemaType::m_nTypeCategory (+0x18)
enum class SchemaTypeCategory_t : uint8_t {
    Unknown       = 0,
    Builtin       = 1,
    Ptr           = 2,
    Bitfield      = 3,
    FixedArray    = 4,
    Atomic        = 4,
    DeclaredClass = 5,
    DeclaredEnum  = 6,
};

// CSchemaType::m_nAtomicCategory (+0x19)
enum class SchemaAtomicCategory_t : uint8_t {
    None          = 0,
    Atomic_T      = 1,
    CollectionOfT = 2,
    Atomic_TT     = 3,
    ClassOrEnum   = 5,
};

// 14 built-in CSchemaType_Builtin slots initialized lazily in CSchemaSystemTypeScope (+0x120..+0x344)
enum class SchemaBuiltinType_t : uint8_t {
    Void = 0, Char, Int8, UInt8, Int16, UInt16, Int32, UInt32,
    Int64, UInt64, Float32, Float64, Bool, Unsized
};

// Verified binary offsets for CSchemaSystemTypeScope in schemasystem.dll (build 27045800)
struct SchemaScopeOffsets_t {
    static constexpr size_t kParentScope        = 0x108;
    static constexpr size_t kBuiltinTypesStart  = 0x120;
    static constexpr size_t kPtrTypeMap         = 0x352;
    static constexpr size_t kAtomicTypeMap      = 0x378;
    static constexpr size_t kAtomicTTypeMap     = 0x3a8;
    static constexpr size_t kCollectionTypeMap  = 0x3d8;
    static constexpr size_t kAtomicTTTypeMap    = 0x408;
    static constexpr size_t kAtomicITypeMap     = 0x438;
    static constexpr size_t kDeclaredClassMap   = 0x472;
    static constexpr size_t kDeclaredEnumMap    = 0x4a2;
    static constexpr size_t kFixedArrayMap      = 0x502;
    static constexpr size_t kBitfieldMap        = 0x528;
    static constexpr size_t kClassHashTable     = 0x560; // 256-bucket hash table (count at +0x56c)
    static constexpr size_t kEnumHashTable      = 0x1dd0; // 256-bucket hash table (count at +0x1ddc)
};

} // namespace cs2::schemasystem
