/** @file
 * @brief Class schema encoding, encounter IDs and native layout reconciliation.
 */
#pragma once
#include <lo6rs/binary/type_description.hpp>
#include <lo6rs/binary/recovery.hpp>
#include <lo6rs/binary/io.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/stream/dictionary.hpp>
#include <sstream>

namespace lo6rs::serialization::binary_detail {
/// Document-local class dictionary. Stored schemas are evidence, not native factories.
class CClassDictionary {
    const CBinaryConfiguration& m_configuration;
    const CStreamIndexCodec& m_index;
    const CStreamFieldCodec& m_framing;
    const CStreamValueSession& m_values;
    memory::Vector<CBinaryClassLayout> m_classes;
    memory::Vector<CBinaryPropertyLayout> m_dynamicTypes;
    CStreamDictionary<std::string> m_classIds;
    memory::UnorderedMap<const CClassInfo*, std::size_t> m_registered;
    memory::UnorderedMap<const CClassInfo*, memory::Vector<std::string>> m_plans;
    std::stringbuf m_classBuffer;
    std::size_t m_classRemaining;
    detail::CLimitedOutput m_classLimit;
    std::ostream m_classOut;
    void put_index(std::ostream& s, std::size_t n) const {
        m_index.write(s, n);
    }
    std::size_t get_index(std::istream& s) const {
        return m_index.read(s);
    }

    void write_string(std::ostream& out, std::string_view value, const CContext& c,
                      BinaryStringRole role) {
        m_values.write_string(out, value, c, role);
    }
    std::string read_string(std::istream& in, const CContext& c, BinaryStringRole role) {
        return m_values.read_string(in, c, role);
    }
    void shape_write(std::ostream& out, const CBinaryTypeLayout& t, const CContext& c,
                     std::size_t depth) {
        if (!depth || t.tag.empty() || t.settings.size() > c.max_collection ||
            t.children.size() > c.max_collection)
            throw CError("invalid binary type description");
        write_string(out, t.tag, c, BinaryStringRole::SCHEMA);
        put_index(out, t.settings.size());
        for (auto& setting : t.settings)
            write_string(out, setting, c, BinaryStringRole::SCHEMA);
        put_index(out, t.children.size());
        for (auto& child : t.children)
            shape_write(out, child, c, depth - 1);
    }
    CBinaryTypeLayout shape_read(std::istream& in, const CContext& c, std::size_t depth) {
        if (!depth)
            throw CError("binary type description depth exceeded");
        CBinaryTypeLayout t{read_string(in, c, BinaryStringRole::SCHEMA), {}, {}};
        if (t.tag.empty())
            throw CError("empty binary type tag");
        auto n = read_dictionary_count(in, m_index, c);
        for (std::size_t i = 0; i < n; ++i)
            t.settings.push_back(read_string(in, c, BinaryStringRole::SCHEMA));
        n = read_dictionary_count(in, m_index, c);
        for (std::size_t i = 0; i < n; ++i)
            t.children.push_back(shape_read(in, c, depth - 1));
        return t;
    }
    memory::Vector<CBinaryPropertyLayout> own_fields(const CClassInfo& cls, const CContext& c) {
        auto selected = detail::fields(cls, c);
        auto inherited = cls.parent() ? detail::fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.max_collection)
            throw CError("binary property count exceeded");
        memory::Vector<CBinaryPropertyLayout> result;
        for (std::size_t i = inherited; i < selected.size(); ++i) {
            auto& field = selected[i];
            auto& type = field.type();
            result.push_back({std::string(field.name), describe(type, m_configuration, c, c.max_depth)});
        }
        return result;
    }
    void emit_class(const CBinaryClassLayout& entry, const CContext& c) {
        write_string(m_classOut, entry.name, c, BinaryStringRole::CLASS_NAME);
        put_index(m_classOut, entry.parent ? *entry.parent + 1 : 0);
        put_index(m_classOut, entry.properties.size());
        for (auto& p : entry.properties) {
            write_string(m_classOut, p.name, c, BinaryStringRole::SCHEMA);
            shape_write(m_classOut, p.type, c, c.max_depth);
        }
        if (!m_classOut)
            throw CError("binary class dictionary byte limit exceeded");
    }
    std::size_t register_class(const CClassInfo& cls, const CContext& c, std::size_t depth,
                               const CRecoveryProvenance* pRecovery) {
        if (!depth)
            throw CError("binary class inheritance depth exceeded");
        if (auto i = m_registered.find(&cls); i != m_registered.end())
            return i->second;
        std::optional<std::size_t> parent;
        if (cls.parent())
            parent = register_class(*cls.parent(), c, depth - 1, pRecovery);
        auto name = class_name(cls, c);
        if (auto existing = m_classIds.find(name);
            existing && pRecovery && *existing < pRecovery->classes.size()) {
            if (m_classes[*existing].parent != parent)
                throw CError("retained binary class parent mismatch");
            (void)read_order(cls, c, pRecovery, StreamDirection::WRITE);
            m_registered.emplace(&cls, *existing);
            return *existing;
        }
        if (name.empty() || m_classIds.find(name) || m_classes.size() >= c.max_collection)
            throw CError("invalid or duplicate binary class name");
        auto id = m_classes.size();
        m_classes.push_back({name, parent, own_fields(cls, c)});
        (void)m_classIds.append(name, c.max_collection);
        m_registered.emplace(&cls, id);
        emit_class(m_classes.back(), c);
        return id;
    }
    std::uint32_t version(std::string_view name, const CContext& c) const {
        if (m_configuration.class_version)
            return m_configuration.class_version(known_class(name, c));
        auto i = m_configuration.class_versions.find(std::string(name));
        if (i == m_configuration.class_versions.end())
            throw CError("missing external binary class version: " + std::string(name));
        return i->second;
    }
    const CClassInfo& known_class(std::string_view name, const CContext& c) const {
        auto pP = detail::graph_class(name, format<CBinary>(), c);
        if (!pP)
            throw CError("unknown binary class: " + std::string(name));
        return *pP;
    }
    void flatten_impl(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                      memory::UnorderedSet<std::string_view>& names, const CContext& c,
                      std::size_t depth) const {
        if (!depth)
            throw CError("binary class inheritance depth exceeded");
        auto& cls = m_classes.at(id);
        if (cls.parent)
            flatten_impl(*cls.parent, fields, names, c, depth - 1);
        for (auto& p : cls.properties) {
            if (fields.size() >= c.max_collection)
                throw CError("binary class field count exceeded");
            if (!names.insert(p.name).second)
                throw CError("duplicate inherited binary property name");
            fields.push_back(&p);
        }
    }
    void flatten(std::size_t id, memory::Vector<const CBinaryPropertyLayout*>& fields,
                 const CContext& c, std::size_t depth) const {
        memory::UnorderedSet<std::string_view> names;
        flatten_impl(id, fields, names, c, depth);
    }

public:
    CClassDictionary(const CBinaryConfiguration& f, const CStreamIndexCodec& index,
                    const CStreamFieldCodec& framing, const CStreamValueSession& values,
                    const CContext& limits)
        : m_configuration(f), m_index(index), m_framing(framing), m_values(values),
          m_classRemaining(limits.max_graph_bytes), m_classLimit(&m_classBuffer, m_classRemaining),
          m_classOut(&m_classLimit) {}
    void write_class(std::ostream& out, std::string_view name, const CContext& c,
                     const CRecoveryProvenance* pRecovery) {
        if (m_configuration.schemas == BinarySchemaSource::EMBEDDED) {
            put_index(out,
                      name.empty()
                          ? 0
                          : register_class(known_class(name, c), c, c.max_depth, pRecovery) + 1);
        } else {
            write_string(out, name, c, BinaryStringRole::CLASS_NAME);
            if (!name.empty() && m_configuration.schemas == BinarySchemaSource::VERSIONED_EXTERNAL)
                put_index(out, version(name, c));
        }
    }
    std::string read_class(std::istream& in, const CContext& c) {
        if (m_configuration.schemas == BinarySchemaSource::EMBEDDED) {
            auto id = get_index(in);
            if (!id)
                return {};
            if (id > m_classes.size())
                throw CError("invalid binary class index");
            return m_classes[id - 1].name;
        }
        auto name = read_string(in, c, BinaryStringRole::CLASS_NAME);
        if (!name.empty() && m_configuration.schemas == BinarySchemaSource::VERSIONED_EXTERNAL &&
            get_index(in) != version(name, c))
            throw CError("external binary class version mismatch: " + name);
        return name;
    }
    void register_object(const CClassInfo& cls, const CContext& c,
                         const CRecoveryProvenance* pRecovery) {
        if (m_configuration.schemas == BinarySchemaSource::EMBEDDED)
            (void)register_class(cls, c, c.max_depth, pRecovery);
    }
    /// Cache a profile-specific native field plan only after full reconciliation.
    const memory::Vector<std::string>* read_order(const CClassInfo& cls, const CContext& c,
                                                  const CRecoveryProvenance* pRecovery,
                                                  StreamDirection direction) {
        const bool writing_recovery = pRecovery && direction == StreamDirection::WRITE;
        if (m_configuration.schemas != BinarySchemaSource::EMBEDDED)
            return nullptr;
        if (auto i = m_plans.find(&cls); i != m_plans.end())
            return &i->second;
        auto name = class_name(cls, c);
        auto found = m_classIds.find(name);
        if (!found)
            throw CError("missing binary class definition: " + name);
        auto id = *found;
        // Compare inheritance before accepting an otherwise matching flat layout.
        auto parent = m_classes[id].parent;
        auto pCurrent = cls.parent();
        while (parent && pCurrent) {
            if (m_classes[*parent].name != class_name(*pCurrent, c))
                throw CError("binary class parent mismatch");
            parent = m_classes[*parent].parent;
            pCurrent = pCurrent->parent();
        }
        if (parent || pCurrent)
            throw CError("binary class inheritance mismatch");
        memory::Vector<const CBinaryPropertyLayout*> stored;
        flatten(id, stored, c, c.max_depth);
        auto native = detail::fields(cls, c);
        memory::Vector<std::string> order;
        for (auto pP : stored) {
            auto i = std::find_if(native.begin(), native.end(),
                                  [&](auto& field) { return field.name == pP->name; });
            if (i == native.end()) {
                if (m_configuration.evolution != BinarySchemaEvolution::COMPATIBLE ||
                    m_framing.skipping() != StreamFieldSkipping::SUPPORTED ||
                    (c.unknown_fields != UnknownFieldPolicy::IGNORE && !writing_recovery &&
                     !(pRecovery && c.unknown_fields == UnknownFieldPolicy::PRESERVE)))
                    throw CError("unrecognized binary property: " + pP->name);
                if (pRecovery && pRecovery->kind == RecoveryDocumentKind::DIRECT_OBJECT &&
                    !direct_opaque_shape(pP->type, c.max_depth))
                    throw CError("opaque direct-object field may depend on external identities: " +
                                pP->name);
            } else {
                auto& type = i->adapter ? *i->adapter->type : i->property->type();
                if (pP->type != describe(type, m_configuration, c, c.max_depth))
                    throw CError("incompatible binary property type: " + pP->name);
            }
            order.push_back(pP->name);
        }
        if (m_configuration.evolution == BinarySchemaEvolution::EXACT &&
            (native.size() != order.size() ||
             !std::equal(native.begin(), native.end(), order.begin(),
                         [](auto& field, auto& n) { return field.name == n; })))
            throw CError("exact binary property layout mismatch");
        auto [i, inserted] = m_plans.emplace(&cls, std::move(order));
        (void)inserted;
        return &i->second;
    }
    std::string encode_classes(const CContext& c) {
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        put_index(out, m_classes.size());
        detail::literal(out, std::move(m_classBuffer).str());
        auto pSchema = dynamic_property_schema();
        auto types = pSchema ? pSchema->types() : std::span<const CDynamicPropertyType>{};
        if (types.size() > c.max_collection)
            throw CError("binary dynamic type count exceeded");
        put_index(out, types.size());
        for (auto& t : types) {
            write_string(out, t.tag, c, BinaryStringRole::SCHEMA);
            shape_write(out, describe(*t.type, m_configuration, c, c.max_depth), c, c.max_depth);
        }
        if (!out)
            throw CError("binary class dictionary byte limit exceeded");
        return std::move(buffer).str();
    }
    void decode_classes(std::string_view bytes, const CContext& c, bool dynamic_enabled) {
        std::istringstream in{std::string(bytes)};
        auto n = read_dictionary_count(in, m_index, c);
        for (std::size_t i = 0; i < n; ++i) {
            auto name = read_string(in, c, BinaryStringRole::CLASS_NAME);
            auto parent = get_index(in);
            if (name.empty() || parent > i)
                throw CError("invalid binary class definition");
            (void)m_classIds.append(name, c.max_collection);
            CBinaryClassLayout cls{std::move(name),
                                  parent ? std::optional<std::size_t>(parent - 1) : std::nullopt,
                                  {}};
            auto size = read_dictionary_count(in, m_index, c);
            for (std::size_t j = 0; j < size; ++j) {
                auto field = read_string(in, c, BinaryStringRole::SCHEMA);
                if (field.empty() || (dynamic_enabled && field == dynamic_section_name))
                    throw CError("invalid binary field name");
                cls.properties.push_back({std::move(field), shape_read(in, c, c.max_depth)});
            }
            m_classes.push_back(std::move(cls));
            memory::Vector<const CBinaryPropertyLayout*> flattened;
            flatten(i, flattened, c, c.max_depth);
        }
        auto types = read_dictionary_count(in, m_index, c);
        memory::UnorderedSet<std::string> tags;
        for (std::size_t i = 0; i < types; ++i) {
            auto tag = read_string(in, c, BinaryStringRole::SCHEMA);
            if (tag.empty() || !tags.insert(tag).second)
                throw CError("invalid binary dynamic type tag");
            m_dynamicTypes.push_back({std::move(tag), shape_read(in, c, c.max_depth)});
        }
        if (!dynamic_enabled && !m_dynamicTypes.empty())
            throw CError("unexpected binary dynamic vocabulary");
        require_end(in);
    }
    void validate_dynamic_types(const CContext& c) const {
        auto pSchema = dynamic_property_schema();
        for (auto& t : m_dynamicTypes) {
            auto pNative = pSchema ? pSchema->find(t.name) : nullptr;
            if (!pNative || t.type != describe(*pNative->type, m_configuration, c, c.max_depth))
                throw CError("incompatible binary dynamic property type: " + t.name);
        }
        if (m_configuration.evolution == BinarySchemaEvolution::EXACT && pSchema &&
            pSchema->types().size() != m_dynamicTypes.size())
            throw CError("exact binary dynamic type vocabulary mismatch");
    }
    const auto& classes() const noexcept {
        return m_classes;
    }
    const auto& dynamic_types() const noexcept {
        return m_dynamicTypes;
    }
    bool retained(const std::string& name, const CRecoveryProvenance& recovery) const {
        auto id = m_classIds.find(name);
        return id && *id < recovery.classes.size();
    }
    /// Replay original class IDs in order before discovering any new classes.
    void seed(const CRecoveryProvenance& recovery, const CContext& c) {
        if (recovery.classes.size() > c.max_collection)
            throw CError("retained binary class count exceeded");
        for (const auto& cls : recovery.classes) {
            (void)m_classIds.append(cls.name, c.max_collection);
            m_classes.push_back(cls);
            if (cls.properties.size() > c.max_collection)
                throw CError("retained binary field count exceeded");
            memory::Vector<const CBinaryPropertyLayout*> fields;
            flatten(m_classes.size() - 1, fields, c, c.max_depth);
            emit_class(m_classes.back(), c);
        }
    }
};
} // namespace lo6rs::serialization::binary_detail
