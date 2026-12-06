#include "propertyeditor.hpp"

namespace game::propertyeditor {

bool CPropertyEditor::BindSchemaObject(void* object_ptr, std::uint32_t schema_hash) noexcept {
    bound_object_ = object_ptr;
    bound_hash_ = schema_hash;
    bindings_.clear();
    return object_ptr != nullptr;
}

std::uint32_t CPropertyEditor::GetVisibleFieldCount() const noexcept {
    return static_cast<std::uint32_t>(bindings_.size());
}

void CPropertyEditor::RefreshValues() noexcept {
    // Re-evaluate bound SchemaSystem offsets for active inspector row.
}

} // namespace game::propertyeditor
