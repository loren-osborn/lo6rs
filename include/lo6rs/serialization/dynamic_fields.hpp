/** @file
 * @brief Title-wide dynamic property entry encoding and schema checks.
 */
#pragma once
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/metadata_coverage.hpp>

namespace lo6rs::serialization::detail {
// Result-native section framing. Read returns a private bag; the outer object
// transaction, not the section parser, decides when to publish it.
inline CType::OperationResult write_dynamic_section_impl(std::ostream& out, const CObject& object,
                                                         const CFormat& f, const CContext& c,
                                                         CCallStackDebugContext& ctx) {
    using Status = CType::OperationResult;
    CCallStackDebugContext::CFrame frame(ctx, {"write dynamic properties"});
    const auto entries = object.dynamicProperties();
    if (entries.size() > c.limits().m_maxCollection ||
        (!entries.empty() && c.limits().m_maxCollection < 3))
        LO6RS_FAIL(ctx, CError("dynamic property collection limit exceeded"));
    const auto entry = c.sequenceElementImpl(ctx);
    if (entry.encounteredError())
        return Status::propagateFailure(entry);
    const auto item = entry.value().sequenceElementImpl(ctx);
    if (item.encounteredError())
        return Status::propagateFailure(item);
    memory::Vector<const CDynamicProperty*> sorted;
    sorted.reserve(entries.size());
    for (const auto& property : entries) {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"validate dynamic property", {}, std::string(property.m_key)});
        const auto address = property.m_value.addressImpl(ctx);
        if (address.encounteredError())
            return Status::propagateFailure(address);
        const auto& type = *property.m_value.descriptor();
        if (!type.supportsResultIO(f, item.value()))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "dynamic property codec not migrated"));
        const auto valid = type.validateImpl(address.value(), ctx);
        if (valid.encounteredError())
            return valid;
        sorted.push_back(&property);
    }
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->m_key < b->m_key; });
    const auto opening = sequence_begin_impl(out, f, sorted.size(), c, ctx);
    if (opening.encounteredError())
        return opening;
    std::size_t index = 0;
    for (auto property_ptr : sorted) {
        CCallStackDebugContext::CFrame field_frame(
            ctx, {"write dynamic property", {}, std::string(property_ptr->m_key)});
        const auto outer_begin = sequence_item_begin_impl(out, f, c, index++, ctx);
        if (outer_begin.encounteredError())
            return outer_begin;
        const auto triple_begin = sequence_begin_impl(out, f, 3, entry.value(), ctx);
        if (triple_begin.encounteredError())
            return triple_begin;
        auto write_item = [&](std::size_t ordinal, auto action) -> Status {
            const auto begin = sequence_item_begin_impl(out, f, entry.value(), ordinal, ctx);
            if (begin.encounteredError())
                return begin;
            const auto payload = action();
            if (payload.encounteredError())
                return payload;
            return sequence_item_end_impl(out, f, entry.value(), ctx);
        };
        auto write_string = [&](const memory::String& value) {
            return write_result_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out,
                                         std::string(value), item.value(), ctx);
        };
        const auto key = write_item(0, [&] { return write_string(property_ptr->m_key); });
        if (key.encounteredError())
            return key;
        const auto tag = write_item(1, [&] { return write_string(property_ptr->m_tag); });
        if (tag.encounteredError())
            return tag;
        const auto payload = write_item(2, [&] {
            const auto address = property_ptr->m_value.addressImpl(ctx);
            if (address.encounteredError())
                return Status::propagateFailure(address);
            return property_ptr->m_value.descriptor()->writeImpl(out, address.value(), f,
                                                                 item.value(), ctx);
        });
        if (payload.encounteredError())
            return payload;
        const auto triple_end = sequence_end_impl(out, f, entry.value(), ctx);
        if (triple_end.encounteredError())
            return triple_end;
        const auto outer_end = sequence_item_end_impl(out, f, c, ctx);
        if (outer_end.encounteredError())
            return outer_end;
    }
    return sequence_end_impl(out, f, c, ctx);
}
template <class Visit>
CType::OperationResult read_dynamic_entries_impl(std::istream& in, const CFormat& f,
                                                 const CContext& c, Visit visit,
                                                 CCallStackDebugContext& ctx) {
    using Status = CType::OperationResult;
    CCallStackDebugContext::CFrame frame(ctx, {"read dynamic properties"});
    const auto* schema_ptr = dynamic_property_schema();
    if (!schema_ptr)
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "dynamic property mode disabled"));
    const auto entry = c.sequenceElementImpl(ctx);
    if (entry.encounteredError())
        return Status::propagateFailure(entry);
    const auto item = entry.value().sequenceElementImpl(ctx);
    if (item.encounteredError())
        return Status::propagateFailure(item);
    auto opened = sequence_reader_impl(in, f, c.limits().m_maxCollection, c, ctx);
    if (opened.encounteredError())
        return Status::propagateFailure(opened);
    auto outer = ::lo6rs::detail::take_fresh_success(std::move(opened));
    memory::UnorderedSet<memory::String> keys;
    for (;;) {
        const auto more = outer.nextImpl(ctx);
        if (more.encounteredError())
            return Status::propagateFailure(more);
        if (!more.value())
            break;
        const auto outer_begin = outer.beginItemImpl(ctx);
        if (outer_begin.encounteredError())
            return outer_begin;
        if (c.limits().m_maxCollection < 3)
            LO6RS_FAIL(ctx, CError("dynamic property entry limit exceeded"));
        auto triple_opened = sequence_reader_impl(in, f, 3, entry.value(), ctx);
        if (triple_opened.encounteredError())
            return Status::propagateFailure(triple_opened);
        auto triple = ::lo6rs::detail::take_fresh_success(std::move(triple_opened));
        auto read_string = [&](const CContext& child) {
            return read_result_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f,
                                                     in, child, ctx);
        };
        const auto key =
            read_framed_item_impl(triple, read_string, item.value(), "read dynamic property key",
                                  "missing dynamic property key", ctx);
        if (key.encounteredError())
            return Status::propagateFailure(key);
        CCallStackDebugContext::CFrame field_frame(ctx, {"read dynamic property", {}, key.value()});
        const auto tag =
            read_framed_item_impl(triple, read_string, item.value(), "read dynamic property tag",
                                  "missing dynamic property tag", ctx);
        if (tag.encounteredError())
            return Status::propagateFailure(tag);
        if (key.value().empty() || key.value() == DYNAMIC_SECTION_NAME ||
            !keys.insert(memory::String(key.value())).second)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_KEY,
                                   "invalid or duplicate dynamic property name"));
        const auto* type_ptr = schema_ptr->find(tag.value());
        if (!type_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_METADATA_DEFINITION,
                                   "unregistered dynamic property type: " + tag.value()));
        const auto value = read_framed_item_impl(
            triple,
            [&](const CContext& child) {
                return visit(key.value(), tag.value(), *type_ptr->m_pType, child);
            },
            item.value(), "read dynamic property value", "missing dynamic property value", ctx);
        if (value.encounteredError())
            return value;
        const auto triple_end = triple.finishImpl(ctx);
        if (triple_end.encounteredError())
            return triple_end;
        const auto outer_end = outer.itemImpl(ctx);
        if (outer_end.encounteredError())
            return outer_end;
    }
    return outer.finishImpl(ctx);
}
inline CResult<CDynamicPropertyBag> read_dynamic_section_impl(std::istream& in, const CFormat& f,
                                                              const CContext& c,
                                                              CCallStackDebugContext& ctx) {
    CDynamicPropertyBag bag;
    const auto read = read_dynamic_entries_impl(
        in, f, c,
        [&](const std::string& key, const std::string& tag, const CType& type,
            const CContext& item) -> CType::OperationResult {
            auto value = type.readDefaultImpl(in, f, item, ctx);
            if (value.encounteredError())
                return CType::OperationResult::propagateFailure(value);
            return bag.addImpl(key, tag, value.value(), ctx);
        },
        ctx);
    if (read.encounteredError())
        return CResult<CDynamicPropertyBag>::propagateFailure(read);
    return bag;
}
// Transitional legacy entry points prefer the result-native chain when the
// participating descriptors and format support it. A legacy custom descriptor
// is not silently replaced by a different codec, nor is a failed read retried.
inline bool supports_dynamic_section_result(const CFormat& f, const CContext& c,
                                            const CContext& entry) {
    return has_result_sequence(f, c) && has_result_sequence(f, entry) &&
           supports_result_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f);
}
inline void write_dynamic_section(std::ostream& out, const CObject& object, const CFormat& f,
                                  const CContext& c) {
    if (has_result_sequence(f, c)) {
        const auto entry = c.sequenceElement();
        const auto item = entry.sequenceElement();
        const auto properties = object.dynamicProperties();
        if (supports_dynamic_section_result(f, c, entry) &&
            std::all_of(properties.begin(), properties.end(), [&](const auto& property) {
                return property.m_value.descriptor()->supportsResultIO(f, item);
            })) {
            CCallStackDebugContext ctx;
            (void)legacy_result_value(write_dynamic_section_impl(out, object, f, c, ctx));
            return;
        }
    }
    auto entries = object.dynamicProperties();
    if (entries.size() > c.limits().m_maxCollection ||
        (!entries.empty() && c.limits().m_maxCollection < 3))
        throw CLegacyException("dynamic property collection limit exceeded");
    memory::Vector<const CDynamicProperty*> sorted;
    for (auto& p : entries)
        sorted.push_back(&p);
    std::sort(sorted.begin(), sorted.end(), [](auto a, auto b) { return a->m_key < b->m_key; });
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    sequence_begin(out, f, sorted.size(), c);
    std::size_t i = 0;
    for (auto property_ptr : sorted) {
        sequence_item_begin(out, f, c, i++);
        sequence_begin(out, f, 3, entry);
        sequence_item_begin(out, f, entry, 0);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out,
                       std::string(property_ptr->m_key), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 1);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out,
                       std::string(property_ptr->m_tag), item);
        sequence_item_end(out, f, entry);
        sequence_item_begin(out, f, entry, 2);
        property_ptr->m_value.type().write(out, property_ptr->m_value.address(), f, item);
        sequence_item_end(out, f, entry);
        sequence_end(out, f, entry);
        sequence_item_end(out, f, c);
    }
    sequence_end(out, f, c);
}
template <class Visit>
void read_dynamic_entries(std::istream& in, const CFormat& f, const CContext& c, Visit visit) {
    auto schema_ptr = dynamic_property_schema();
    if (!schema_ptr)
        throw CLegacyException("dynamic property mode disabled");
    auto entry = c.sequenceElement();
    auto item = entry.sequenceElement();
    auto outer = sequence_reader(in, f, c.limits().m_maxCollection, c);
    memory::UnorderedSet<memory::String> keys;
    while (outer.next()) {
        outer.beginItem();
        if (c.limits().m_maxCollection < 3)
            throw CLegacyException("dynamic property entry limit exceeded");
        auto triple = sequence_reader(in, f, 3, entry);
        auto string_item = [&] {
            if (!triple.next())
                throw CLegacyException("missing dynamic property entry item");
            triple.beginItem();
            auto value =
                read_dispatch<std::string>(static_cast<ConfiguredFormats*>(nullptr), f, in, item);
            triple.item();
            return value;
        };
        auto key = string_item();
        auto tag = string_item();
        if (key.empty() || key == DYNAMIC_SECTION_NAME || !keys.insert(memory::String(key)).second)
            throw CLegacyException("invalid or duplicate dynamic property name");
        auto type = schema_ptr->find(tag);
        if (!type)
            throw CLegacyException("unregistered dynamic property type: " + tag);
        if (!triple.next())
            throw CLegacyException("missing dynamic property value");
        triple.beginItem();
        visit(key, tag, *type->m_pType, item);
        triple.item();
        triple.finish();
        outer.item();
    }
    outer.finish();
}
inline CDynamicPropertyBag read_dynamic_section(std::istream& in, const CFormat& f,
                                                const CContext& c) {
    if (const auto* schema_ptr = dynamic_property_schema();
        schema_ptr && has_result_sequence(f, c)) {
        const auto entry = c.sequenceElement();
        const auto item = entry.sequenceElement();
        const auto types = schema_ptr->types();
        if (supports_dynamic_section_result(f, c, entry) &&
            std::all_of(types.begin(), types.end(), [&](const auto& type) {
                return type.m_pType->supportsResultIO(f, item);
            })) {
            CCallStackDebugContext ctx;
            return legacy_result_value(read_dynamic_section_impl(in, f, c, ctx));
        }
    }
    CDynamicPropertyBag bag;
    read_dynamic_entries(in, f, c,
                         [&](auto& key, auto& tag, const CType& type, const CContext& item) {
                             bag.add(key, tag, type.readDefault(in, f, item));
                         });
    return bag;
}
inline CResult<std::monostate> check_dynamic_schema_impl(const CClassInfo& cls,
                                                         const memory::Vector<CBoundField>& fields,
                                                         CCallStackDebugContext& ctx) {
    if (dynamic_property_schema()) {
        for (const auto& field : fields)
            if (field.m_name == DYNAMIC_SECTION_NAME)
                LO6RS_FAIL(ctx, CError("declared field uses reserved dynamic section name"));
        if (declared_property_name(cls, DYNAMIC_SECTION_NAME))
            LO6RS_FAIL(ctx, CError("declared property uses reserved dynamic section name"));
    }
    return std::monostate{};
}
inline void check_dynamic_schema(const CClassInfo& cls, const memory::Vector<CBoundField>& fields) {
    CCallStackDebugContext ctx;
    (void)legacy_result_value(check_dynamic_schema_impl(cls, fields, ctx));
}

} // namespace lo6rs::serialization::detail
