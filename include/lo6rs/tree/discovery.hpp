/** @file
 * @brief Capture and narrow class-wide constraints before tree construction.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/tree/capture.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>
#include <lo6rs/detail/recovery_scan.hpp>

namespace lo6rs::serialization::detail {
inline bool tree_discovery_supported(const Format& f, const Context& c) {
    // This capability describes generic field/item delimitation. Contextual
    // headers/prefixes require their own discovery contract and are not guessed.
    return c.unknown_classes == UnknownClassPolicy::preserve && f.generic_reference_scan &&
           recoverable_tree_class(f) && f.tree_class_read && !f.tree_class_context_read &&
           !f.sequence_begin_context_read && !f.sequence_item_prefix_read;
}
/// Captures a population without native factories, then resolves class-wide base constraints.
/// The Format and options must outlive this discovery pass.
class CTreeDiscovery {
    struct Field {
        std::string key;
        CGenericValue value;
        bool scanned = false;
    };
    struct Record : memory::Allocated {
        std::string name;
        std::size_t depth;
        const CClassInfo* known;
        const CClassInfo* scanned = nullptr;
        memory::Vector<Field> fields;
        Record(std::string n, std::size_t d, const CClassInfo* k)
            : name(std::move(n)), depth(d), known(k) {}
    };
    struct Population {
        const CClassInfo* base = nullptr;
        bool hinted = false;
        memory::Vector<std::size_t> members;
    };
    const Format& f_;
    const Context& c_;
    memory::Vector<std::unique_ptr<Record>> records_;
    memory::Vector<std::size_t> work_;
    memory::UnorderedMap<std::string, Population> groups_;

    void narrow(Population& group, const CClassInfo& expected, std::string_view name) {
        if (!narrow_unknown_base(group.base, group.hinted, expected,
                                 "incompatible unknown tree class base constraints: ", name))
            return;
        for (auto index : group.members)
            work_.push_back(index);
    }
    void capture_record(std::istream& in, std::string name, const CClassInfo& expected,
                        const Context& c, bool root, bool embedded) {
        if (name.empty() || !c.max_depth || records_.size() >= c.max_collection)
            throw Error("invalid tree class or object limit exceeded during discovery");
        auto cls = graph_class(name, f_, c);
        if (!cls && c.load_graph_class && !groups_.contains(name)) {
            c.load_graph_class(name, f_);
            cls = graph_class(name, f_, c);
        }
        if (cls) {
            if (groups_.contains(name) || !cls->is_a(expected) || (embedded && cls != &expected))
                throw Error("incompatible tree class during discovery: " + name);
        } else if (embedded) {
            throw Error("incompatible embedded tree class");
        }
        auto record = std::make_unique<Record>(std::move(name), c.max_depth, cls);
        auto index = records_.size();
        if (!cls) {
            auto [it, fresh] = groups_.try_emplace(record->name);
            auto& group = it->second;
            if (fresh && c.unknown_base_for) {
                group.base = c.unknown_base_for(record->name);
                group.hinted = bool(group.base);
            }
            narrow(group, expected, record->name);
            if (root && c.unknown_root_base)
                narrow(group, *c.unknown_root_base, record->name);
            group.members.push_back(index);
        }
        auto opaque = c;
        opaque.max_string = c.max_graph_bytes;
        f_.begin_read(in);
        memory::UnorderedSet<std::string> keys;
        while (auto key = f_.next_field(in, c)) {
            if (record->fields.size() >= c.max_collection || !keys.insert(*key).second)
                throw Error("duplicate tree field or field limit exceeded during discovery");
            record->fields.push_back({std::move(*key), f_.read_generic(in, opaque)});
            f_.field_end_read(in);
        }
        f_.end_read(in);
        if (in.bad() || in.fail())
            throw Error("invalid tree body during discovery");
        records_.push_back(std::move(record));
        work_.push_back(index);
    }
    void scan_value(std::istream& in, const CType& type, const Context& c) {
        if (type.class_accessor() &&
            (type.kind() == TypeKind::object || type.kind() == TypeKind::pointer)) {
            auto name = f_.tree_class_read(in, c);
            if (name.empty() && type.kind() == TypeKind::pointer)
                return;
            capture_record(in, std::move(name), *type.referenced_class(), c.nested(), false,
                           type.kind() == TypeKind::object);
        } else {
            scan_collection_children(in, type, f_, c,
                                     [&](std::istream& body, const CType& child,
                                         const Context& scope) { scan_value(body, child, scope); });
        }
    }

public:
    CTreeDiscovery(const Format& f, const Context& c) : f_(f), c_(c) {}
    std::string capture_root(std::istream& in, const CClassInfo& expected) {
        TreeCaptureInput capture(in.rdbuf());
        std::istream stream(&capture);
        auto name = f_.tree_class_read(stream, c_);
        capture_record(stream, std::move(name), expected, c_, true, false);
        return capture.take();
    }
    void finish(TreeUnknownBases& bases) {
        // Narrowing only moves down a finite native inheritance hierarchy.
        // A newly exposed field is scanned once per occurrence; previous
        // constraints remain valid and no opaque field is guessed to be an object.
        for (std::size_t next = 0; next < work_.size(); ++next) {
            auto& record = *records_[work_[next]];
            auto base = record.known ? record.known : groups_.at(record.name).base;
            if (record.scanned == base)
                continue;
            record.scanned = base;
            auto c = c_;
            c.max_depth = record.depth;
            auto schema = fields(*base, c);
            for (auto& field : record.fields) {
                if (field.scanned)
                    continue;
                auto found = std::find_if(schema.begin(), schema.end(),
                                          [&](const auto& item) { return item.name == field.key; });
                if (found == schema.end()) {
                    if (field.key == dynamic_section_name && dynamic_property_schema()) {
                        field.scanned = true;
                        scan_dynamic_references(
                            field.value, f_, c,
                            [&](std::istream& body, const CType& type, const Context& item) {
                                scan_value(body, type, item);
                            });
                        field.value = {};
                    }
                    continue;
                }
                field.scanned = true;
                auto& type = found->type();
                std::istringstream body(field.value.render());
                scan_value(body, type, c);
                field.value = {};
            }
        }
        for (auto& [name, group] : groups_)
            bases.emplace(name, group.base);
    }
};
} // namespace lo6rs::serialization::detail
