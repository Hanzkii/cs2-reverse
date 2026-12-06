#pragma once

#include "../../sdk/include/propertyeditor/ipropertyeditor.hpp"
#include <vector>

namespace game::propertyeditor {

class CPropertyEditor final : public cs2::propertyeditor::IPropertyEditor {
public:
    bool BindSchemaObject(void* object_ptr, std::uint32_t schema_hash) noexcept override;
    std::uint32_t GetVisibleFieldCount() const noexcept override;
    void RefreshValues() noexcept override;

private:
    void* bound_object_{nullptr};
    std::uint32_t bound_hash_{0};
    std::vector<cs2::propertyeditor::PropertyBinding> bindings_;
};

} // namespace game::propertyeditor
