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
inline const CClassInfo& CNode::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto class_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, CName{"lo6rs::metadata::Node", "Metadata Node"}, &CObject::GetStaticClassInfo,
        &CNode::GetStaticClassInfo);
    class_ptr->setNativeObjectType<CNode>();
    class_ptr->addProperty(CName{"programmatic", "Programmatic Name"}, &CNode::m_programmatic,
                           string_type());
    class_ptr->addProperty(CName{"human", "Human-readable Name"}, &CNode::m_human, string_type());
    class_ptr->addProperty(CName{"kind", "Kind"}, &CNode::m_kind, string_type());
    class_ptr->addProperty(CName{"details", "Details"}, &CNode::m_details,
                           sequence_type<std::string>(string_type()));
    class_ptr->addProperty(CName{"children", "Children"}, &CNode::m_children,
                           sequence_type<const CNode*>(object_pointer_type<const CNode>(false)));
    class_ptr->addProperty(CName{"references", "References"}, &CNode::m_references,
                           sequence_type<const CNode*>(object_pointer_type<const CNode>(false)));
    lo6rs::detail::register_native_class(*class_ptr, true);
    owner_ptr = std::move(class_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
namespace detail {
inline const bool NODE_REGISTRATION = ((void)CNode::GetStaticClassInfo(), true);
}
class CSnapshot {
    memory::Vector<std::unique_ptr<CNode>> m_nodes;
    memory::UnorderedMap<const CClassInfo*, CNode*> m_classes;
    memory::UnorderedMap<const CListBase*, CNode*> m_lists;
    CNode& make(std::string p, std::string h, std::string k, CNode* parent_ptr = nullptr) {
        auto node_ptr = std::make_unique<CNode>();
        node_ptr->m_programmatic = std::move(p);
        node_ptr->m_human = std::move(h);
        node_ptr->m_kind = std::move(k);
        auto& r = *node_ptr;
        m_nodes.push_back(std::move(node_ptr));
        if (parent_ptr)
            parent_ptr->m_children.push_back(&r);
        return r;
    }
    CNode& make(const CName& n, std::string k, CNode& parent) {
        return make(std::string(n.m_programmatic), std::string(n.m_human), std::move(k), &parent);
    }
    static std::string kindName(TypeKind k) {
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
        case TypeKind::VARIANT:
            return "variant";
        }
        return "unknown";
    }
    void type(const CType& t, CNode& parent) {
        auto& n = make("type", kindName(t.kind()), "type", &parent);
        n.m_details = {"native size: " + std::to_string(t.size()),
                       "alignment: " + std::to_string(t.alignment()),
                       "nullable: " + std::string(t.nullable() ? "yes" : "no"),
                       "pointee const: " + std::string(t.pointeeConst() ? "yes" : "no")};
        switch (t.semanticKind()) {
        case SemanticKind::POINT:
            n.m_details.push_back("semantic: point");
            break;
        case SemanticKind::LINE:
            n.m_details.push_back("semantic: line");
            break;
        case SemanticKind::RECTANGLE:
            n.m_details.push_back("semantic: rectangle");
            break;
        case SemanticKind::POLYGON:
            n.m_details.push_back("semantic: polygon");
            break;
        case SemanticKind::COLOR:
            n.m_details.push_back("semantic: color");
            break;
        case SemanticKind::LOCALIZED_STRING:
            n.m_details.push_back("semantic: localized string");
            break;
        case SemanticKind::NONE:
            break;
        }
        if (auto b = t.numericBounds()) {
            n.m_details.push_back("minimum: " + std::to_string(b->m_minimum));
            n.m_details.push_back("maximum: " + std::to_string(b->m_maximum));
        }
        for (auto& choice : t.choices())
            make(choice, "choice", n);
        if (auto class_ptr = t.referencedClass(); class_ptr && m_classes.contains(class_ptr))
            n.m_references.push_back(m_classes.at(class_ptr));
        if (auto list_ptr = t.targetList(); list_ptr && m_lists.contains(list_ptr))
            n.m_references.push_back(m_lists.at(list_ptr));
        if (auto element_ptr = t.elementType())
            type(*element_ptr, n);
        if (auto key_ptr = t.keyType()) {
            auto& child = make("key", "Key", "associative key", &n);
            type(*key_ptr, child);
        }
        if (auto value_ptr = t.mappedType()) {
            auto& child = make("mapped", "Mapped value", "associative value", &n);
            type(*value_ptr, child);
        }
        for (std::size_t i = 0; i < t.alternativeCount(); ++i) {
            auto name = std::to_string(i);
            auto& child = make(name, "Alternative " + name, "variant alternative", &n);
            type(*t.alternativeType(i), child);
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
            const auto* definition_ptr = metadata_schema().find(value.m_key, target);
            auto& n = make(definition_ptr->m_name, "metadata attribute", parent);
            n.m_attribute =
                CMetadataValue{value.m_key, value.m_pType->copyBoxed(value.m_value), value.m_pType};
            type(*value.m_pType, n);
        }
    }

    void recoveredAttributes(const RecoveredMetadata& values, MetadataTarget target,
                             CNode& parent) {
        for (auto& entry : values) {
            auto definition_ptr = metadata_schema().find(entry.m_source.m_key, target);
            auto key = std::string(entry.m_source.m_key);
            auto& node =
                make(key, definition_ptr ? std::string(definition_ptr->m_name.m_human) : key,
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
            node.m_details.push_back("source bytes: " +
                                     std::to_string(entry.m_source.m_bytes.size()));
            if (auto& value = entry.m_validated) {
                node.m_attribute = CMetadataValue{
                    value->m_key, value->m_pType->copyBoxed(value->m_value), value->m_pType};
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
        // Type accessors can publish classes and lists on first use. Walk the
        // growing registries by index, copying each pointer before invoking
        // an accessor; never hold an iterator into their reallocating storage.
        auto prepare = [&](auto&& self, const CType& t) -> void {
            (void)t.referencedClass();
            (void)t.targetList();
            if (auto element_ptr = t.elementType())
                self(self, *element_ptr);
            if (auto key_ptr = t.keyType())
                self(self, *key_ptr);
            if (auto value_ptr = t.mappedType())
                self(self, *value_ptr);
            for (std::size_t i = 0; i < t.alternativeCount(); ++i)
                self(self, *t.alternativeType(i));
            for (auto& field : t.bitfieldMembers())
                self(self, *field.m_pType);
        };
        auto prepare_attributes = [&](const MetadataValues& values) {
            for (const auto& value : values)
                prepare(prepare, *value.m_pType);
        };
        std::size_t class_index = 0, list_index = 0;
        while (class_index < class_registry().size() || list_index < list_registry().size()) {
            while (class_index < class_registry().size()) {
                const auto* class_ptr = class_registry()[class_index++];
                prepare_attributes(class_ptr->metadataValues());
                for (auto& p : class_ptr->ownProperties()) {
                    prepare(prepare, p.type());
                    prepare_attributes(p.metadataValues());
                }
                for (auto& m : class_ptr->ownMethods()) {
                    if (m.semanticReturnType())
                        prepare(prepare, m.returnType());
                    for (auto& a : m.parameters())
                        if (a.m_pType)
                            prepare(prepare, *a.m_pType);
                }
                for (auto& p : class_ptr->profiles())
                    for (auto& f : p.m_fields)
                        if (f.m_pType)
                            prepare(prepare, *f.m_pType);
            }
            while (list_index < list_registry().size()) {
                const auto* list_ptr = list_registry()[list_index++];
                prepare(prepare, list_ptr->elementType());
            }
        }
        // Freeze the discovered inventory before making nodes and references.
        const std::vector<const CClassInfo*> registered_classes(class_registry().begin(),
                                                                class_registry().end());
        const auto registered_lists = list_registry();
        for (auto class_ptr : registered_classes)
            m_classes.emplace(class_ptr, &make(class_ptr->name(), "class", classes));
        for (auto list_ptr : registered_lists)
            m_lists.emplace(list_ptr, &make(list_ptr->name(), "list", lists));
        for (auto class_ptr : registered_classes) {
            auto& n = *m_classes.at(class_ptr);
            n.m_details.push_back(class_ptr->constructible() ? "constructible"
                                                             : "not constructible");
            if (auto parent_ptr = class_ptr->parent())
                n.m_references.push_back(m_classes.at(parent_ptr));
            attributes(class_ptr->metadataValues(), MetadataTarget::CLASS_DEFINITION, n);
            for (auto& prop : class_ptr->ownProperties()) {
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
            for (auto& method : class_ptr->ownMethods()) {
                auto& m = make(method.name(), "method", n);
                m.m_details.push_back(method.isConst() ? "const" : "mutable");
                if (method.isRuntimeExtensible())
                    m.m_details.push_back(method.requiresRuntimeImplementation()
                                              ? "runtime override: required"
                                              : "runtime override: optional");
                auto& r = make("return", "Return", "result", &m);
                if (method.semanticReturnType())
                    type(method.returnType(), r);
                else
                    r.m_details.push_back("native-only result");
                for (auto& arg : method.parameters()) {
                    auto name = std::string(arg.m_internalName);
                    auto& a = make(name, name, "parameter", &m);
                    a.m_details.push_back(arg.m_defaultValue ? "optional" : "required");
                    if (arg.m_pType)
                        type(*arg.m_pType, a);
                    else
                        a.m_details.push_back("native-only parameter");
                }
            }
            for (auto& profile : class_ptr->profiles()) {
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
        for (auto list_ptr : registered_lists) {
            auto& n = *m_lists.at(list_ptr);
            type(list_ptr->elementType(), n);
            for (auto id : list_ptr->ids()) {
                auto& item = make(list_ptr->itemName(id), "list entry", n);
                item.m_details.push_back("index: " + std::to_string(id));
                if (auto retention = list_ptr->retentionInfo(id)) {
                    item.m_details.push_back("retain count: " + std::to_string(retention->m_count));
                    item.m_details.push_back(retention->m_bResident ? "resident" : "not resident");
                }
            }
        }
        for (auto format_ptr : serialization::formats())
            make(std::string(format_ptr->m_id), std::string(format_ptr->m_label), "format",
                 &formats);
    }
    // Add the read-scoped evidence for one recovered population, without
    // publishing it into the authoritative registry snapshot.
    explicit CSnapshot(const CObject& recovered) : CSnapshot() {
        auto data_ptr = recovered.genericData();
        if (!data_ptr || !data_ptr->m_pUnknownDefinitions)
            return;
        auto& set = *data_ptr->m_pUnknownDefinitions;
        auto name = std::string(set.m_className);
        auto& node = make(name, name, "recovered definition", m_nodes.front().get());
        node.m_details = {"format: " + std::string(set.m_format),
                          "instances: " + std::to_string(set.m_instanceCount)};
        if (auto class_ptr = data_ptr->m_pUnknownClass) {
            for (auto& key : class_ptr->m_missingRequiredMetadata)
                node.m_details.push_back("missing required metadata: " + std::string(key));
            recoveredAttributes(class_ptr->m_metadata, MetadataTarget::CLASS_DEFINITION, node);
        }
        for (auto& property : set.m_properties) {
            auto property_name = std::string(property.m_name);
            auto& field = make(property_name, property_name, "recovered property", &node);
            field.m_details.push_back("present instances: " +
                                      std::to_string(property.m_observedInstances));
            for (auto& key : property.m_missingRequiredMetadata)
                field.m_details.push_back("missing required metadata: " + std::string(key));
            recoveredAttributes(property.m_metadata, MetadataTarget::PROPERTY, field);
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
