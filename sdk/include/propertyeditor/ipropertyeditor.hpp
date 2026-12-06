#pragma once

// ============================================================================
// Source 2 Reconstructed SDK - Property Editor Framework (propertyeditor.dll)
// Target Build: 2026-12-03_27045800 | x86-64 MSVC ABI | C++20 (/W4)
// ============================================================================

#include <cstdint>

namespace cs2::propertyeditor {

struct PropertyBinding {
    std::uint32_t schema_hash{0};
    std::uint32_t field_offset{0};
    bool read_only{false};
};

class IPropertyEditor {
public:
    virtual ~IPropertyEditor() = default;
    virtual bool BindSchemaObject(void* object_ptr, std::uint32_t schema_hash) noexcept = 0;
    virtual std::uint32_t GetVisibleFieldCount() const noexcept = 0;
    virtual void RefreshValues() noexcept = 0;
};

} // namespace cs2::propertyeditor
