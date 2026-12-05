#include "schemasystem.h"

namespace cs2::schemasystem {

CSchemaSystemTypeScope::CSchemaSystemTypeScope(std::string scopeName, CSchemaSystemTypeScope* pParent)
    : m_ScopeName(std::move(scopeName)), m_pParentScope(pParent) {}

void CSchemaSystemTypeScope::RegisterDeclaredClass(SchemaClass cls) {
    const uint32_t bucket = CSchemaSystem::MurmurHash2(cls.name) & (SCHEMA_HASH_BUCKETS - 1u);
    auto& vec = m_ClassBuckets[bucket];
    for (auto& existing : vec) {
        if (existing.name == cls.name) {
            existing = std::move(cls);
            return;
        }
    }
    vec.push_back(std::move(cls));
    ++m_ClassCount;
}

void CSchemaSystemTypeScope::RegisterDeclaredEnum(SchemaEnum enm) {
    const uint32_t bucket = CSchemaSystem::MurmurHash2(enm.name) & (SCHEMA_HASH_BUCKETS - 1u);
    auto& vec = m_EnumBuckets[bucket];
    for (auto& existing : vec) {
        if (existing.name == enm.name) {
            existing = std::move(enm);
            return;
        }
    }
    vec.push_back(std::move(enm));
    ++m_EnumCount;
}

const SchemaClass* CSchemaSystemTypeScope::FindDeclaredClass(std::string_view name) const {
    const uint32_t bucket = CSchemaSystem::MurmurHash2(name) & (SCHEMA_HASH_BUCKETS - 1u);
    for (const auto& cls : m_ClassBuckets[bucket]) {
        if (cls.name == name) {
            return &cls;
        }
    }
    if (m_pParentScope) {
        return m_pParentScope->FindDeclaredClass(name);
    }
    return nullptr;
}

const SchemaEnum* CSchemaSystemTypeScope::FindDeclaredEnum(std::string_view name) const {
    const uint32_t bucket = CSchemaSystem::MurmurHash2(name) & (SCHEMA_HASH_BUCKETS - 1u);
    for (const auto& enm : m_EnumBuckets[bucket]) {
        if (enm.name == name) {
            return &enm;
        }
    }
    if (m_pParentScope) {
        return m_pParentScope->FindDeclaredEnum(name);
    }
    return nullptr;
}

size_t CSchemaSystemTypeScope::PromoteUnresolvedAndGlobalTypes() {
    if (!m_pParentScope) {
        return 0;
    }
    size_t promoted = 0;
    for (const auto& bucket : m_ClassBuckets) {
        for (const auto& cls : bucket) {
            if (!m_pParentScope->FindDeclaredClass(cls.name)) {
                m_pParentScope->RegisterDeclaredClass(cls);
                ++promoted;
            }
        }
    }
    return promoted;
}

CSchemaSystem& CSchemaSystem::Get() {
    static CSchemaSystem instance;
    return instance;
}

CSchemaSystem::CSchemaSystem() = default;

void CSchemaSystem::RegisterClass(const std::string& moduleName, const std::string& className, int32_t classSize) {
    SchemaClass cls;
    cls.name = className;
    cls.moduleName = moduleName;
    cls.size = classSize;
    m_Classes[className] = cls;

    if (auto* scope = FindOrCreateTypeScopeForModule(moduleName)) {
        scope->RegisterDeclaredClass(std::move(cls));
    }
}

void CSchemaSystem::RegisterField(const std::string& className, const std::string& fieldName, const std::string& type, int32_t offset) {
    auto it = m_Classes.find(className);
    if (it != m_Classes.end()) {
        it->second.fields[fieldName] = SchemaField{fieldName, type, offset};
    }
}

const SchemaClass* CSchemaSystem::FindDeclaredClass(const std::string& className) const {
    auto it = m_Classes.find(className);
    if (it != m_Classes.end()) {
        return &it->second;
    }
    return m_GlobalScope.FindDeclaredClass(className);
}

int32_t CSchemaSystem::GetFieldOffset(const std::string& className, const std::string& fieldName) const {
    const SchemaClass* cls = FindDeclaredClass(className);
    if (!cls) return -1;

    auto it = cls->fields.find(fieldName);
    if (it != cls->fields.end()) {
        return it->second.offset;
    }
    return -1;
}

CSchemaSystemTypeScope* CSchemaSystem::FindOrCreateTypeScopeForModule(std::string_view moduleName) {
    if (moduleName == GLOBAL_TYPE_SCOPE_NAME) {
        return &m_GlobalScope;
    }
    std::string key(moduleName);
    auto it = m_TypeScopes.find(key);
    if (it != m_TypeScopes.end()) {
        return &it->second;
    }
    auto [inserted, _] = m_TypeScopes.emplace(key, CSchemaSystemTypeScope(key, &m_GlobalScope));
    return &inserted->second;
}

bool CSchemaSystem::VerifySchemaBindingConsistency(std::string_view className, int32_t expectedSize) const {
    const SchemaClass* cls = FindDeclaredClass(std::string(className));
    return cls && cls->size == expectedSize;
}

} // namespace cs2::schemasystem
