/** @file
 * @brief Read-only reflected snapshots of published LO6RS metadata.
 *
 * A snapshot is a point-in-time inspection projection, not a mutable registry
 * and not an object-serialization payload.
 */
#pragma once
#include <lo6rs/editor.hpp>
#include <lo6rs/lists.hpp>
namespace lo6rs::metadata {
// Ordinary reflected, inspectable snapshot nodes, not writable registry entries.
struct Node final : CObject {
    std::string programmatic, human, kind;
    std::vector<std::string> details;
    std::vector<const Node*> children, references;
    // Snapshot-only typed payload; not an instance serialization field.
    std::optional<CMetadataValue> attribute;
    std::optional<CSerializedMetadata> raw_metadata;
    LO6RS_DECLARE_CLASS(Node, CObject);
};
inline const CClassInfo& Node::static_class_info() {
    static const auto info = []() {
        auto p = std::make_unique<CClassInfo>(Name{"lo6rs::metadata::Node", "Metadata Node"},
                                              &CObject::static_class_info());
        p->add_property(Name{"programmatic", "Programmatic Name"}, &Node::programmatic,
                        string_type());
        p->add_property(Name{"human", "Human-readable Name"}, &Node::human, string_type());
        p->add_property(Name{"kind", "Kind"}, &Node::kind, string_type());
        p->add_property(Name{"details", "Details"}, &Node::details,
                        sequence_type<std::string>(string_type()));
        p->add_property(Name{"children", "Children"}, &Node::children,
                        sequence_type<const Node*>(object_pointer_type<const Node>(false)));
        p->add_property(Name{"references", "References"}, &Node::references,
                        sequence_type<const Node*>(object_pointer_type<const Node>(false)));
        lo6rs::detail::register_native_class(*p, true);
        return p;
    }();
    return *info;
}
namespace detail {
inline const auto* const node_registration = &Node::static_class_info();
}
class Snapshot {
    memory::Vector<std::unique_ptr<Node>> m_nodes;
    memory::UnorderedMap<const CClassInfo*, Node*> m_classes;
    memory::UnorderedMap<const CListBase*, Node*> lists_;
    Node& make(std::string p, std::string h, std::string k, Node* parent = nullptr) {
        auto n = std::make_unique<Node>();
        n->programmatic = std::move(p);
        n->human = std::move(h);
        n->kind = std::move(k);
        auto& r = *n;
        m_nodes.push_back(std::move(n));
        if (parent)
            parent->children.push_back(&r);
        return r;
    }
    Node& make(const Name& n, std::string k, Node& parent) {
        return make(std::string(n.programmatic), std::string(n.human), std::move(k), &parent);
    }
    static std::string kind_name(TypeKind k) {
        switch (k) {
        case TypeKind::VALUE:
            return "value";
        case TypeKind::INTEGER:
            return "integer";
        case TypeKind::FLOATING:
            return "floating";
        case TypeKind::POINTER:
            return "pointer";
        case TypeKind::REFERENCE:
            return "reference";
        case TypeKind::ARRAY:
            return "array";
        case TypeKind::SEQUENCE:
            return "sequence";
        case TypeKind::LIST_ITEM:
            return "list item";
        case TypeKind::OBJECT:
            return "object";
        case TypeKind::OPTIONAL:
            return "optional";
        case TypeKind::ENUMERATION:
            return "enumeration";
        case TypeKind::VOID_TYPE:
            return "void";
        case TypeKind::BITFIELD:
            return "bitfield";
        case TypeKind::ASSOCIATIVE:
            return "associative";
        case TypeKind::BLOB:
            return "blob";
        case TypeKind::IMAGE:
            return "image";
        }
        return "unknown";
    }
    void type(const CType& t, Node& parent) {
        auto& n = make("type", kind_name(t.kind()), "type", &parent);
        n.details = {"native size: " + std::to_string(t.size()),
                     "alignment: " + std::to_string(t.alignment()),
                     "nullable: " + std::string(t.nullable() ? "yes" : "no"),
                     "pointee const: " + std::string(t.pointeeConst() ? "yes" : "no")};
        if (auto b = t.numericBounds()) {
            n.details.push_back("minimum: " + std::to_string(b->minimum));
            n.details.push_back("maximum: " + std::to_string(b->maximum));
        }
        for (auto& choice : t.choices())
            make(choice, "choice", n);
        if (auto cls = t.referencedClass(); cls && m_classes.contains(cls))
            n.references.push_back(m_classes.at(cls));
        if (auto list = t.targetList(); list && lists_.contains(list))
            n.references.push_back(lists_.at(list));
        if (auto e = t.element_type())
            type(*e, n);
        if (auto key = t.key_type()) {
            auto& child = make("key", "Key", "associative key", &n);
            type(*key, child);
        }
        if (auto value = t.mapped_type()) {
            auto& child = make("mapped", "Mapped value", "associative value", &n);
            type(*value, child);
        }
        for (auto& field : t.bitfieldMembers()) {
            auto& child = make(field.name, "bitfield member", n);
            child.details = {"bit offset: " + std::to_string(field.offset),
                             "bit width: " + std::to_string(field.width)};
            type(*field.type, child);
        }
    }

    void attributes(const MetadataValues& values, MetadataTarget target, Node& parent) {
        for (const auto& value : values) {
            const auto* definition = metadata_schema().find(value.key, target);
            auto& n = make(definition->name, "metadata attribute", parent);
            n.attribute = CMetadataValue{value.key, value.type->copyBoxed(value.value), value.type};
            type(*value.type, n);
        }
    }

    void recovered_attributes(const RecoveredMetadata& values, MetadataTarget target,
                              Node& parent) {
        for (auto& entry : values) {
            auto definition = metadata_schema().find(entry.source.key, target);
            auto key = std::string(entry.source.key);
            auto& node = make(key, definition ? std::string(definition->name.human) : key,
                              "recovered metadata", &parent);
            node.raw_metadata = entry.source;
            switch (entry.status) {
            case RecoveredMetadataStatus::VALID:
                node.details.push_back("valid provisional evidence");
                break;
            case RecoveredMetadataStatus::UNKNOWN_KEY:
                node.details.push_back("unknown key");
                break;
            case RecoveredMetadataStatus::DUPLICATE_KEY:
                node.details.push_back("duplicate key");
                break;
            case RecoveredMetadataStatus::INVALID_VALUE:
                node.details.push_back("invalid value");
                break;
            case RecoveredMetadataStatus::UNSUPPORTED_ENCODING:
                node.details.push_back("unsupported encoding");
                break;
            }
            node.details.push_back("source bytes: " + std::to_string(entry.source.bytes.size()));
            if (auto& value = entry.validated) {
                node.attribute =
                    CMetadataValue{value->key, value->type->copyBoxed(value->value), value->type};
                type(*value->type, node);
            }
        }
    }

public:
    Snapshot() {
        auto& root = make("lo6rs", "LO6RS Metadata", "registry");
        auto& classes = make("classes", "Classes", "registry", &root);
        auto& lists = make("lists", "Lists", "registry", &root);
        auto& formats = make("formats", "Serialization Formats", "registry", &root);
        for (auto cls : class_registry())
            m_classes.emplace(cls, &make(cls->name(), "class", classes));
        // Resolve lazily constructed list accessors before taking the registry snapshot.
        auto prepare = [&](auto&& self, const CType& t) -> void {
            (void)t.targetList();
            if (auto e = t.element_type())
                self(self, *e);
        };
        for (auto cls : class_registry()) {
            for (auto& p : cls->own_properties())
                prepare(prepare, p.type());
            for (auto& m : cls->own_methods()) {
                prepare(prepare, m.return_type());
                for (auto& a : m.parameters())
                    prepare(prepare, *a.type);
            }
            for (auto& p : cls->profiles())
                for (auto& f : p.fields)
                    if (f.type)
                        prepare(prepare, *f.type);
        }
        // Snapshot current registry entries.
        auto registered_lists = list_registry();
        for (auto list : registered_lists)
            lists_.emplace(list, &make(list->name(), "list", lists));
        for (auto cls : class_registry()) {
            auto& n = *m_classes.at(cls);
            n.details.push_back(cls->constructible() ? "constructible" : "not constructible");
            if (auto p = cls->parent())
                n.references.push_back(m_classes.at(p));
            attributes(cls->metadata_values(), MetadataTarget::CLASS_DEFINITION, n);
            for (auto& prop : cls->own_properties()) {
                auto& p = make(prop.name(), "property", n);
                p.details.push_back(prop.presentation() == PropertyPresentation::HIDDEN ? "hidden"
                                    : prop.presentation() == PropertyPresentation::NON_EDITABLE
                                        ? "non-editable"
                                        : "normal");
                if (prop.is_runtime())
                    p.details.push_back("storage: runtime");
                type(prop.type(), p);
                attributes(prop.metadata_values(), MetadataTarget::PROPERTY, p);
            }
            for (auto& method : cls->own_methods()) {
                auto& m = make(method.name(), "method", n);
                m.details.push_back(method.is_const() ? "const" : "mutable");
                if (method.is_runtime_extensible())
                    m.details.push_back(method.requires_runtime_implementation()
                                            ? "runtime override: required"
                                            : "runtime override: optional");
                auto& r = make("return", "Return", "result", &m);
                type(method.return_type(), r);
                for (auto& arg : method.parameters()) {
                    auto name = std::string(arg.internal_name);
                    auto& a = make(name, name, "parameter", &m);
                    a.details.push_back(arg.defaultValue ? "optional" : "required");
                    type(*arg.type, a);
                }
            }
            for (auto& profile : cls->profiles()) {
                auto& p = make(profile.name, "compatibility profile", n);
                if (profile.serialized_class_name)
                    p.details.push_back(
                        "serialized class: " + std::string(profile.serialized_class_name->human) +
                        " / " + std::string(profile.serialized_class_name->programmatic));
                for (auto& field : profile.fields) {
                    auto& f = make(field.property.empty() ? field.human : field.property,
                                   field.human, "serialized field", &p);
                    if (field.type)
                        type(*field.type, f);
                }
            }
        }
        for (auto list : registered_lists) {
            auto& n = *lists_.at(list);
            type(list->element_type(), n);
            for (auto id : list->ids()) {
                auto& item = make(list->item_name(id), "list entry", n);
                item.details.push_back("index: " + std::to_string(id));
                if (auto catalog = dynamic_cast<const resources::CResourceList*>(list)) {
                    item.details.push_back("retain count: " + std::to_string(catalog->count(id)));
                    item.details.push_back(catalog->resident(id) ? "resident" : "not resident");
                }
            }
        }
        for (auto f : serialization::formats())
            make(std::string(f->id), std::string(f->label), "format", &formats);
    }
    // Add the read-scoped evidence for one recovered population, without
    // publishing it into the authoritative registry snapshot.
    explicit Snapshot(const CObject& recovered) : Snapshot() {
        auto data = recovered.genericData();
        if (!data || !data->unknown_definitions)
            return;
        auto& set = *data->unknown_definitions;
        auto name = std::string(set.class_name);
        auto& node = make(name, name, "recovered definition", m_nodes.front().get());
        node.details = {"format: " + std::string(set.format),
                        "instances: " + std::to_string(set.instance_count)};
        if (auto cls = data->unknown_class) {
            for (auto& key : cls->missing_required_metadata)
                node.details.push_back("missing required metadata: " + std::string(key));
            recovered_attributes(cls->metadata, MetadataTarget::CLASS_DEFINITION, node);
        }
        for (auto& property : set.properties) {
            auto property_name = std::string(property.name);
            auto& field = make(property_name, property_name, "recovered property", &node);
            field.details.push_back("present instances: " +
                                    std::to_string(property.observed_instances));
            for (auto& key : property.missing_required_metadata)
                field.details.push_back("missing required metadata: " + std::string(key));
            recovered_attributes(property.metadata, MetadataTarget::PROPERTY, field);
            if (property.suggested_type)
                type(*property.suggested_type, field);
        }
    }
    const Node& root() const {
        return *m_nodes.front();
    }
    void attach(editor::Session& session, std::string prefix = "metadata") const {
        for (std::size_t i = 0; i < m_nodes.size(); ++i)
            session.bind(prefix + "/" + std::to_string(i), std::as_const(*m_nodes[i]));
        session.select(root());
    }
};
} // namespace lo6rs::metadata
