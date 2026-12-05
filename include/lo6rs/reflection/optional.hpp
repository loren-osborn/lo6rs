/** @file
 * @brief Optional native values and compositional reconstruction.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class T> class COptionalType final : public CNativeType<std::optional<T>> {
    TypedType<T> element_;
    using Value = std::optional<T>;

public:
    explicit COptionalType(TypedType<T> e) : element_(std::move(e)) {
        if (!element_)
            throw std::invalid_argument("null optional element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::optional;
    }
    void visit_resource_references(const void* p,
                                   const ResourceReferenceVisitor& visit) const override {
        for (std::size_t i = 0; i < element_count(p); ++i)
            element_->visit_resource_references(element_address(p, i), visit);
    }
    const CType* element_type() const noexcept override {
        return element_.get();
    }
    bool nullable() const noexcept override {
        return true;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = dynamic_cast<const COptionalType*>(&rhs);
        return p && element_->equals(*p->element_);
    }
    std::vector<memory::any> elements(const memory::any& a) const override {
        using Storage = std::optional<T>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = element_count(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(element_->copy_value(element_address(&v, i)));
        return result;
    }
    memory::any compose(const std::vector<memory::any>& values) const override {
        using Storage = std::optional<T>;
        if (values.size() > 1)
            throw std::invalid_argument("optional size mismatch");
        if (values.empty())
            return Storage{};
        auto& v = memory::any_cast<const T&>(values.front());
        element_->validate(&v);
        return Storage{v};
    }
    std::size_t element_count(const void* p) const override {
        return static_cast<const Value*>(p)->has_value() ? 1 : 0;
    }
    const void* element_address(const void* p, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<const Value*>(p)->value();
    }
    void* element_address(void* p, std::size_t i) const override {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<Value*>(p)->value();
    }
    void validate(const void* p) const override {
        auto& v = *static_cast<const Value*>(p);
        if (v)
            element_->validate(&*v);
    }
    void write(std::ostream& s, const void* p, const serialization::Format& f,
               const serialization::Context& c) const override {
        auto child = c.sequence_element();
        auto& v = *static_cast<const Value*>(p);
        validate(p);
        if (v && !c.max_collection)
            throw serialization::Error("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v ? 1 : 0, c);
        if (v) {
            serialization::detail::sequence_item_begin(s, f, c, 0);
            element_->write(s, &*v, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    memory::any read_default(std::istream& s, const serialization::Format& f,
                             const serialization::Context& c) const override {
        auto child = c.sequence_element();
        auto sequence = serialization::detail::sequence_reader(s, f, c.max_collection ? 1 : 0, c);
        Value next;
        if (sequence.next()) {
            sequence.begin_item();
            next.emplace(memory::any_cast<T>(element_->read_default(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        return next;
    }
    memory::any read_value(std::istream& s, const void*, const serialization::Format& f,
                           const serialization::Context& c) const override {
        return read_default(s, f, c);
    }
    void restore_value(void* p, const memory::any& a) const override {
        auto& next = memory::any_cast<const Value&>(a);
        auto& target = *static_cast<Value*>(p);
        if constexpr (detail::CSafeCopyAssignment<Value>::value)
            target = next;
        else if constexpr (std::is_nothrow_move_constructible_v<T>) {
            Value staged(next);
            target.reset();
            if (staged)
                target.emplace(std::move(*staged));
        } else
            throw std::logic_error("optional element requires safe replacement");
    }
    void assign_value(void* p, const memory::any& a) const override {
        validate(&memory::any_cast<const Value&>(a));
        restore_value(p, a);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto next = read_default(s, f, c);
        assign_value(p, next);
    }
};
template <class T> TypedType<std::optional<T>> optional_type(TypedType<T> e) {
    return make_type<COptionalType<T>>(std::move(e));
}
} // namespace lo6rs
