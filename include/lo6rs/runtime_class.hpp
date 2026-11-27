#pragma once
#include <lo6rs/runtime_value.hpp>

namespace lo6rs {
// Authoritative class layout, distinct from graph-scoped inferred definitions.
class CRuntimeDefinedClass final : public CClassInfo {
    void validate_runtime_instance(CObject& object) const override {
        if (!dynamic_cast<detail::RuntimePropertyAccess*>(&object))
            throw std::logic_error("runtime class factory requires a runtime-defined bridge");
        for (auto property : properties())
            if (property->is_runtime())
                (void)property->address(object);
    }

public:
    using CClassInfo::CClassInfo;
    using CClassInfo::add_runtime_property;
    CRuntimeDefinedClass(const CRuntimeDefinedClass&) = delete;
    CRuntimeDefinedClass& operator=(const CRuntimeDefinedClass&) = delete;
};

// One compiled bridge can represent multiple authoritative class definitions.
// The application implements any pure virtual methods of Base in its bridge.
// Every instance has the same native layout, with independent runtime slots.
template <class Base> class CRuntimeDefined : public Base, public detail::RuntimePropertyAccess {
    static_assert(std::derived_from<Base, CObject>);
    static_assert(!std::derived_from<Base, detail::RuntimePropertyAccess>);
    struct Slot {
        const CProperty* property;
        RuntimeValue value;
    };
    const CRuntimeDefinedClass* descriptor_;
    memory::Vector<Slot> slots_;

    static const CRuntimeDefinedClass& check_definition(const CClassInfo& info) {
        auto* runtime = dynamic_cast<const CRuntimeDefinedClass*>(&info);
        if (!runtime || !info.is_published())
            throw std::invalid_argument("runtime bridge requires a published runtime class");
        const CClassInfo* native = runtime;
        while (dynamic_cast<const CRuntimeDefinedClass*>(native))
            native = native->parent();
        if (native != &Base::static_class_info())
            throw std::invalid_argument("runtime bridge has an incompatible native base");
        return *runtime;
    }
    const Slot& slot(const CProperty& property) const {
        for (const auto& value : slots_)
            if (value.property == &property)
                return value;
        throw std::invalid_argument("runtime property does not belong to object layout");
    }
    void* runtime_address(const CProperty& property) override {
        // The native value is owned by this non-const instance. Ordinary
        // CProperty assignment/restore uses the descriptor's native contract.
        return const_cast<void*>(slot(property).value.address());
    }
    const void* runtime_address(const CProperty& property) const override {
        return slot(property).value.address();
    }

public:
    explicit CRuntimeDefined(const CClassInfo& info) : descriptor_(&check_definition(info)) {
        auto layout = descriptor_->properties();
        slots_.reserve(static_cast<std::size_t>(std::count_if(
            layout.begin(), layout.end(), [](auto p) { return p->is_runtime(); })));
        for (auto p : layout)
            if (p->is_runtime())
                slots_.push_back({p, RuntimeValue(p->type_descriptor())});
    }
    CRuntimeDefined(const CRuntimeDefined& other)
        : Base(other), descriptor_(other.descriptor_), slots_(other.slots_) {}
    CRuntimeDefined& operator=(const CRuntimeDefined& other) {
        if (this != &other) {
            if (descriptor_ != other.descriptor_)
                throw std::invalid_argument("cannot assign different runtime class layouts");
            auto next = other.slots_;
            Base::operator=(other);
            slots_.swap(next);
        }
        return *this;
    }
    const CClassInfo& class_info() const final {
        return *descriptor_;
    }
};
using CRuntimeDefinedObject = CRuntimeDefined<CObject>;
} // namespace lo6rs
