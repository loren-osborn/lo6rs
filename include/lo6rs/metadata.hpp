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
struct CNode final : CObject {
    std::string m_programmatic, m_human, m_kind;
    std::vector<std::string> m_details;
    std::vector<const CNode*> m_children, m_references;
    // Snapshot-only typed payload; not an instance serialization field.
    std::optional<CMetadataValue> m_attribute;
    std::optional<CSerializedMetadata> m_rawMetadata;
    LO6RS_DECLARE_CLASS(CNode, CObject);
};
inline const CClassInfo& CNode::staticClassInfo() {
    static const auto info = []() {
        auto p = std::make_unique<CClassInfo>(CName{"lo6rs::metadata::Node", "Metadata Node"},
                                              &CObject::staticClassInfo());
        p->addProperty(CName{"programmatic", "Programmatic Name"}, &CNode::m_programmatic,
                        string_type());
        p->addProperty(CName{"human", "Human-readable Name"}, &CNode::m_human, string_type());
        p->addProperty(CName{"kind", "Kind"}, &CNode::m_kind, string_type());
        p->addProperty(CName{"details", "Details"}, &CNode::m_details,
                        sequence_type<std::string>(string_type()));
        p->addProperty(CName{"children", "Children"}, &CNode::m_children,
                        sequence_type<const CNode*>(object_pointer_type<const CNode>(false)));
        p->addProperty(CName{"references", "References"}, &CNode::m_references,
                        sequence_type<const CNode*>(object_pointer_type<const CNode>(false)));
        lo6rs::detail::register_native_class(*p, true);
        return p;
    }();
    return *info;
}
namespace detail {
inline const auto* const node_registration = &CNode::staticClassInfo();
}
class CSnapshot {
    memory::Vector<std::unique_ptr<CNode>> m_nodes;
    memory::UnorderedMap<const CClassInfo*, CNode*> m_classes;
    memory::UnorderedMap<const CListBase*, CNode*> m_lists;
    CNode& make(std::string p, std::string h, std::string k, CNode* parent = nullptr) {
        auto n = std::make_unique<CNode>();
        n->m_programmatic = std::move(p);
        n->m_human = std::move(h);
        n->m_kind = std::move(k);
        auto& r = *n;
        m_nodes.push_back(std::move(n));
        if (parent)
            parent->m_children.push_back(&r);
        return r;
    }
    CNode& make(const CName& n, std::string k, CNode& parent) {
        return make(std::string(n.m_programmatic), std::string(n.m_human), std::move(k), &parent);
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
    void type(const CType& t, CNode& parent) {
        auto& n = make("type", kind_name(t.kind()), "type", &parent);
        n.m_details = {"native size: " + std::to_string(t.size()),
                     "alignment: " + std::to_string(t.alignment()),
                     "nullable: " + std::string(t.nullable() ? "yes" : "no"),
                     "pointee const: " + std::string(t.pointeeConst() ? "yes" : "no")};
        if (auto b = t.numericBounds()) {
            n.m_details.push_back("minimum: " + std::to_string(b->m_minimum));
            n.m_details.push_back("maximum: " + std::to_string(b->m_maximum));
        }
        for (auto& choice : t.choices())
            make(choice, "choice", n);
        if (auto cls = t.referencedClass(); cls && m_classes.contains(cls))
            n.m_references.push_back(m_classes.at(cls));
        if (auto list = t.targetList(); list && m_lists.contains(list))
            n.m_references.push_back(m_lists.at(list));
        if (auto e = t.elementType())
            type(*e, n);
        if (auto key = t.keyType()) {
            auto& child = make("key", "Key", "associative key", &n);
            type(*key, child);
        }
        if (auto value = t.mappedType()) {
            auto& child = make("mapped", "Mapped value", "associative value", &n);
            type(*value, child);
        }
        for (auto& field : t.bitfieldMembers()) {
            auto& child = make(field.m_name, "bitfield member", n);
            child.m_details = {"bit offset: " + std::to_string(field.m_offset),
                             "bit width: " + std::to_string(field.m_width)};
            type(*field.m_pType, child);
        }
    }

    void attributes(const MetadataValues& values, MetadataTarget target, CNode& parent) {
        for (const auto& value : values) {
            const auto* definition = metadata_schema().find(value.m_key, target);
            auto& n = make(definition->m_name, "metadata attribute", parent);
            n.m_attribute = CMetadataValue{value.m_key, value.m_pType->copyBoxed(value.m_value), value.m_pType};
            type(*value.m_pType, n);
        }
    }

    void recovered_attributes(const RecoveredMetadata& values, MetadataTarget target,
                              CNode& parent) {
        for (auto& entry : values) {
            auto definition = metadata_schema().find(entry.m_source.m_key, target);
            auto key = std::string(entry.m_source.m_key);
            auto& node = make(key, definition ? std::string(definition->m_name.m_human) : key,
                              "recovered metadata", &parent);
            node.m_rawMetadata = entry.m_source;
            switch (entry.m_status) {
            case RecoveredMetadataStatus::VALID:
                node.m_details.push_back("valid provisional evidence");
                break;
            case RecoveredMetadataStatus::UNKNOWN_KEY:
                node.m_details.push_back("unknown key");
                break;
            case RecoveredMetadataStatus::DUPLICATE_KEY:
                node.m_details.push_back("duplicate key");
                break;
            case RecoveredMetadataStatus::INVALID_VALUE:
                node.m_details.push_back("invalid value");
                break;
            case RecoveredMetadataStatus::UNSUPPORTED_ENCODING:
                node.m_details.push_back("unsupported encoding");
                break;
            }
            node.m_details.push_back("source bytes: " + std::to_string(entry.m_source.m_bytes.size()));
            if (auto& value = entry.m_validated) {
                node.m_attribute =
                    CMetadataValue{value->m_key, value->m_pType->copyBoxed(value->m_value), value->m_pType};
                type(*value->m_pType, node);
            }
        }
    }

public:
    CSnapshot() {
        auto& root = make("lo6rs", "LO6RS Metadata", "registry");
        auto& classes = make("classes", "Classes", "registry", &root);
        auto& lists = make("lists", "Lists", "registry", &root);
        auto& formats = make("formats", "Serialization Formats", "registry", &root);
        for (auto cls : class_registry())
            m_classes.emplace(cls, &make(cls->name(), "class", classes));
        // Resolve lazily constructed list accessors before taking the registry snapshot.
        auto prepare = [&](auto&& self, const CType& t) -> void {
            (void)t.targetList();
            if (auto e = t.elementType())
                self(self, *e);
        };
        for (auto cls : class_registry()) {
            for (auto& p : cls->ownProperties())
                prepare(prepare, p.type());
            for (auto& m : cls->ownMethods()) {
                prepare(prepare, m.returnType());
                for (auto& a : m.parameters())
                    prepare(prepare, *a.m_pType);
            }
            for (auto& p : cls->profiles())
                for (auto& f : p.m_fields)
                    if (f.m_pType)
                        prepare(prepare, *f.m_pType);
        }
        // Snapshot current registry entries.
        auto registered_lists = list_registry();
        for (auto list : registered_lists)
            m_lists.emplace(list, &make(list->name(), "list", lists));
        for (auto cls : class_registry()) {
            auto& n = *m_classes.at(cls);
            n.m_details.push_back(cls->constructible() ? "constructible" : "not constructible");
            if (auto p = cls->parent())
                n.m_references.push_back(m_classes.at(p));
            attributes(cls->metadataValues(), MetadataTarget::CLASS_DEFINITION, n);
            for (auto& prop : cls->ownProperties()) {
                auto& p = make(prop.name(), "property", n);
                p.m_details.push_back(prop.presentation() == PropertyPresentation::HIDDEN ? "hidden"
                                    : prop.presentation() == PropertyPresentation::NON_EDITABLE
                                        ? "non-editable"
                                        : "normal");
                if (prop.isRuntime())
                    p.m_details.push_back("storage: runtime");
                type(prop.type(), p);
                attributes(prop.metadataValues(), MetadataTarget::PROPERTY, p);
            }
            for (auto& method : cls->ownMethods()) {
                auto& m = make(method.name(), "method", n);
                m.m_details.push_back(method.isConst() ? "const" : "mutable");
                if (method.isRuntimeExtensible())
                    m.m_details.push_back(method.requiresRuntimeImplementation()
                                            ? "runtime override: required"
                                            : "runtime override: optional");
                auto& r = make("return", "Return", "result", &m);
                type(method.returnType(), r);
                for (auto& arg : method.parameters()) {
                    auto name = std::string(arg.m_internalName);
                    auto& a = make(name, name, "parameter", &m);
                    a.m_details.push_back(arg.m_defaultValue ? "optional" : "required");
                    type(*arg.m_pType, a);
                }
            }
            for (auto& profile : cls->profiles()) {
                auto& p = make(profile.m_name, "compatibility profile", n);
                if (profile.m_serializedClassName)
                    p.m_details.push_back(
                        "serialized class: " + std::string(profile.m_serializedClassName->m_human) +
                        " / " + std::string(profile.m_serializedClassName->m_programmatic));
                for (auto& field : profile.m_fields) {
                    auto& f = make(field.m_property.empty() ? field.m_human : field.m_property,
                                   field.m_human, "serialized field", &p);
                    if (field.m_pType)
                        type(*field.m_pType, f);
                }
            }
        }
        for (auto list : registered_lists) {
            auto& n = *m_lists.at(list);
            type(list->elementType(), n);
            for (auto id : list->ids()) {
                auto& item = make(list->itemName(id), "list entry", n);
                item.m_details.push_back("index: " + std::to_string(id));
                if (auto catalog = dynamic_cast<const resources::CResourceList*>(list)) {
                    item.m_details.push_back("retain count: " + std::to_string(catalog->count(id)));
                    item.m_details.push_back(catalog->resident(id) ? "resident" : "not resident");
                }
            }
        }
        for (auto f : serialization::formats())
            make(std::string(f->m_id), std::string(f->m_label), "format", &formats);
    }
    // Add the read-scoped evidence for one recovered population, without
    // publishing it into the authoritative registry snapshot.
    explicit CSnapshot(const CObject& recovered) : CSnapshot() {
        auto data = recovered.genericData();
        if (!data || !data->m_pUnknownDefinitions)
            return;
        auto& set = *data->m_pUnknownDefinitions;
        auto name = std::string(set.m_className);
        auto& node = make(name, name, "recovered definition", m_nodes.front().get());
        node.m_details = {"format: " + std::string(set.m_format),
                        "instances: " + std::to_string(set.m_instanceCount)};
        if (auto cls = data->m_pUnknownClass) {
            for (auto& key : cls->m_missingRequiredMetadata)
                node.m_details.push_back("missing required metadata: " + std::string(key));
            recovered_attributes(cls->m_metadata, MetadataTarget::CLASS_DEFINITION, node);
        }
        for (auto& property : set.m_properties) {
            auto property_name = std::string(property.m_name);
            auto& field = make(property_name, property_name, "recovered property", &node);
            field.m_details.push_back("present instances: " +
                                    std::to_string(property.m_observedInstances));
            for (auto& key : property.m_missingRequiredMetadata)
                field.m_details.push_back("missing required metadata: " + std::string(key));
            recovered_attributes(property.m_metadata, MetadataTarget::PROPERTY, field);
            if (property.m_pSuggestedType)
                type(*property.m_pSuggestedType, field);
        }
    }
    const CNode& root() const {
        return *m_nodes.front();
    }
    void attach(editor::CSession& session, std::string prefix = "metadata") const {
        for (std::size_t i = 0; i < m_nodes.size(); ++i)
            session.bind(prefix + "/" + std::to_string(i), std::as_const(*m_nodes[i]));
        session.select(root());
    }
};
} // namespace lo6rs::metadata
