#pragma once
#include <lo6rs/memory.hpp>
#include <stdexcept>

namespace lo6rs {
class CClassInfo;
class CType;
// Read-scoped evidence, not authoritative reflected definitions.
struct CUnknownProperty {
    memory::String name;
    std::size_t observed_instances = 0;
    memory::Vector<memory::String> missing_required_metadata;
    // A provisional representation candidate, not promoted instance storage.
    std::shared_ptr<const CType> suggested_type;
};
struct CUnknownPropertySet {
    memory::String class_name, format;
    const CClassInfo* native_class = nullptr;
    bool unresolved_class = false;
    std::size_t instance_count = 0;
    memory::Vector<CUnknownProperty> properties;
    const CUnknownProperty* find(std::string_view key) const noexcept {
        for (auto& p : properties)
            if (p.name == key)
                return &p;
        return nullptr;
    }
};
struct CUnknownClass {
    const std::shared_ptr<const CUnknownPropertySet> definitions;
    const memory::Vector<memory::String> missing_required_metadata;
    CUnknownClass(std::shared_ptr<const CUnknownPropertySet> properties,
                  memory::Vector<memory::String> missing)
        : definitions(std::move(properties)), missing_required_metadata(std::move(missing)) {
        if (!definitions || !definitions->native_class || !definitions->unresolved_class ||
            definitions->class_name.empty())
            throw std::invalid_argument("invalid unknown class definition");
    }
    std::string_view name() const noexcept {
        return definitions->class_name;
    }
    const CClassInfo& native_base() const noexcept {
        return *definitions->native_class;
    }
};
} // namespace lo6rs
