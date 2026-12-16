#include <lo6rs/configured_stream.hpp>
#include <lo6rs/color.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool good, std::source_location loc = std::source_location::current()) {
    if (!good) {
        std::fprintf(stderr, "check failed at %s:%u\n", loc.file_name(), loc.line());
        std::abort();
    }
}
class CWideTestIndex final : public CStreamIndexCodec {
public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    CResult<std::monostate> writeImpl(std::ostream& out, std::size_t n,
                                      CCallStackDebugContext& ctx) const override {
        return CBinary::scalarWriteImpl(out, static_cast<std::uint64_t>(n), ctx);
    }
    CResult<std::size_t> readImpl(std::istream& in, CCallStackDebugContext& ctx) const override {
        const auto n = CBinary::scalarReadImpl<std::uint64_t>(in, ctx);
        if (n.encounteredError())
            return CResult<std::size_t>::propagateFailure(n);
        if (!std::in_range<std::size_t>(n.value()))
            LO6RS_FAIL(ctx, CError("test index exceeds native size"));
        return static_cast<std::size_t>(n.value());
    }
};
void dictionarySectionResults() {
    CCallStackDebugContext ctx;
    CContext c;
    auto config = CBinaryConfiguration::packed();
    config.m_schemas = BinarySchemaSource::EMBEDDED;
    config.m_sections = {BinarySection::CLASSES, BinarySection::OBJECTS};
    const auto index = little_endian_index32();
    const auto framing = positional_field();
    CCompiledStreamValues plan(binary_detail::value_configuration(config),
                               StreamDocumentKind::BINARY, StreamPoolAvailability::ABSENT);
    CStreamValueSession values(plan);
    binary_detail::CClassMetadataCodec metadata(*index, values);
    const memory::Vector<CBinaryClassLayout> classes{{"Base", {}, {{"a", {"int", {}, {}}}}},
                                                     {"Child", 0, {{"b", {"int", {}, {}}}}}};
    binary_detail::CRecoveryProvenance recovery;
    recovery.m_classes = classes;
    binary_detail::CClassDictionary seeded(config, *index, *framing, values, c);
    CContext tiny;
    tiny.limits().m_maxCollection = 1;
    check(seeded.seedImpl(recovery, tiny, ctx).encounteredError());
    check(seeded.classes().empty());
    check(seeded.seedImpl(recovery, c, ctx).hasValue());
    check(seeded.classes().size() == 2 && seeded.classes()[1].m_parent == 0);

    CColor object;
    check(seeded.classIndexImpl(object.GetClassInfo(), c, ctx).encounteredError());
    auto integer = integer_type<int>();
    auto type = sequence_type(integer);
    auto description = binary_detail::describeImpl(*type, config, c, 2, ctx);
    check(description.hasValue() && description.value().m_tag == "sequence" &&
          description.value().m_children.size() == 1);
    check(binary_detail::describeImpl(*type, config, c, 1, ctx).encounteredError());
    check(binary_detail::describeImpl(*integer, config, c, 0, ctx).encounteredError());
    binary_detail::CClassDictionary native_writer(config, *index, *framing, values, c);
    CContext no_depth;
    no_depth.limits().m_maxDepth = 0;
    check(native_writer.registerObjectImpl(object.GetClassInfo(), no_depth, nullptr, ctx)
              .encounteredError());
    check(native_writer.classes().empty());
    check(native_writer.registerObjectImpl(object.GetClassInfo(), c, nullptr, ctx).hasValue());
    const auto registered_count = native_writer.classes().size();
    check(native_writer.registerObjectImpl(object.GetClassInfo(), c, nullptr, ctx).hasValue());
    check(native_writer.classes().size() == registered_count);
    auto native_bytes = native_writer.encodeClassesImpl(c, ctx);
    check(native_bytes.hasValue());
    binary_detail::CClassDictionary native_reader(config, *index, *framing, values, c);
    check(native_reader.decodeClassesImpl(native_bytes.value(), c, false, ctx).hasValue());
    auto native_order =
        native_reader.readOrderImpl(object.GetClassInfo(), c, nullptr, StreamDirection::READ, ctx);
    check(native_order.hasValue() && native_order.value());
    check(native_order.value()->size() == object.GetClassInfo().properties().size());
    check(native_reader.validateDynamicTypesImpl(c, ctx).hasValue());
    CContext field_budget;
    field_budget.limits().m_maxCollection = 0;
    check(serialization::detail::validate_field_budget_impl({}, nullptr, true, format<CWire>(),
                                                            field_budget, ctx)
              .encounteredError());
    check(serialization::detail::validate_field_budget_impl({}, nullptr, false, format<CWire>(),
                                                            field_budget, ctx)
              .hasValue());
    check(serialization::detail::validate_object_write_impl(object, format<CWire>(), c, ctx)
              .hasValue());
    CContext shallow;
    shallow.limits().m_maxDepth = 0;
    check(serialization::detail::validate_object_write_impl(object, format<CWire>(), shallow, ctx)
              .encounteredError());
    std::ostringstream checked_body, legacy_body;
    check(
        serialization::write_object_impl(checked_body, object, format<CWire>(), c, ctx).hasValue());
    serialization::write_object(legacy_body, object, format<CWire>(), c);
    check(checked_body.str() == legacy_body.str() && !checked_body.str().empty());
    std::ostringstream rejected_body;
    check(serialization::write_object_impl(rejected_body, object, format<CWire>(), shallow, ctx)
              .encounteredError() &&
          rejected_body.str().empty());
    std::ostringstream bad_body;
    bad_body.setstate(std::ios::badbit);
    check(serialization::write_object_impl(bad_body, object, format<CWire>(), c, ctx)
              .encounteredError());
    CGenericData retained;
    retained.m_properties.emplace_back("extra", CGenericValue{});
    auto validate = [&] {
        return serialization::detail::validate_retained_fields_impl(object, retained, {}, false,
                                                                    format<CWire>(), c, ctx);
    };
    check(validate().hasValue());
    retained.m_properties.emplace_back("extra", CGenericValue{});
    check(validate().encounteredError());
    retained.m_properties.back().m_key.clear();
    check(validate().encounteredError());
    memory::Vector<serialization::detail::CBoundField> fields{{nullptr, nullptr, "native"}};
    const memory::Vector<std::string> complete_order{"extra", "native"};
    retained.m_properties.pop_back();
    auto order_plan = serialization::detail::plan_retained_write_order_impl(complete_order, fields,
                                                                            &retained, true, ctx);
    check(order_plan.hasValue() && order_plan.value().size() == 2);
    check(order_plan.value()[0].m_bOpaque && !order_plan.value()[1].m_bOpaque);
    check(serialization::detail::plan_retained_write_order_impl(complete_order, fields, &retained,
                                                                false, ctx)
              .encounteredError());
    check(serialization::detail::plan_retained_write_order_impl({"native"}, fields, &retained, true,
                                                                ctx)
              .encounteredError());
    check(serialization::detail::plan_retained_write_order_impl({"native", "native"}, fields,
                                                                nullptr, false, ctx)
              .encounteredError());
    check(serialization::detail::plan_retained_write_order_impl({"native"}, fields, nullptr, false,
                                                                ctx)
              .hasValue());
    std::stringstream class_ref;
    check(seeded.writeClassReferenceImpl(class_ref, "Child", c, ctx).hasValue());
    const auto read_ref = seeded.readClassImpl(class_ref, c, ctx);
    check(read_ref.hasValue() && read_ref.value() == "Child");
    std::stringstream unknown;
    check(seeded.writeClassReferenceImpl(unknown, "missing", c, ctx).encounteredError());
    check(unknown.str().empty());
    auto encode = [&](const memory::Vector<CBinaryClassLayout>& entries) {
        std::ostringstream out;
        check(index->writeImpl(out, entries.size(), ctx).hasValue());
        for (const auto& cls : entries)
            check(metadata.writeClassImpl(out, cls, c, ctx).hasValue());
        check(index->writeImpl(out, 0, ctx).hasValue());
        return out.str();
    };
    auto decode = [&](std::string_view bytes, const CContext& limits = CContext{}) {
        binary_detail::CClassDictionary reader(config, *index, *framing, values, limits);
        return reader.decodeClassesImpl(bytes, limits, false, ctx);
    };
    const auto bytes = encode(classes);
    binary_detail::CClassDictionary reader(config, *index, *framing, values, c);
    check(reader.decodeClassesImpl(bytes, c, false, ctx).hasValue());
    check(reader.classes().size() == 2 && reader.classes()[1].m_parent == 0);
    std::stringstream id;
    check(index->writeImpl(id, 2, ctx).hasValue());
    const auto name = reader.readClassImpl(id, c, ctx);
    check(name.hasValue() && name.value() == "Child");
    for (std::size_t i = 0; i < bytes.size(); ++i)
        check(decode(std::string_view(bytes).substr(0, i)).encounteredError());
    check(decode(bytes + "!").encounteredError());
    auto invalid = classes;
    invalid[1].m_properties[0].m_name = "a";
    check(decode(encode(invalid)).encounteredError());
    invalid = classes;
    invalid[1].m_name = "Base";
    check(decode(encode(invalid)).encounteredError());
    invalid = classes;
    invalid[1].m_parent = 1;
    check(decode(encode(invalid)).encounteredError());
    CContext limited;
    limited.limits().m_maxDepth = 1;
    check(decode(bytes, limited).encounteredError());
    limited = {};
    limited.limits().m_maxGraphBytes = bytes.size() - 1;
    check(decode(bytes, limited).encounteredError());
    binary_detail::CClassDictionary writer(config, *index, *framing, values, c);
    writer.seed(recovery, c);
    const auto encoded = writer.encodeClassesImpl(c, ctx);
    check(encoded.hasValue() && encoded.value() == bytes);
    config.m_pClassDictionaryDigest = crc32_digest();
    config.m_pClassDescriptionDigest = crc32_digest();
    config.m_pDynamicVocabularyDigest = crc32_digest();
    binary_detail::CClassDictionary digested(config, *index, *framing, values, c);
    digested.seed(recovery, c);
    const auto evidence = digested.encodeClassesImpl(c, ctx);
    check(evidence.hasValue() && decode(evidence.value()).hasValue());
    auto corrupt = evidence.value();
    corrupt.back() ^= 1;
    check(decode(corrupt).encounteredError());
    config.m_externalClasses = [&](const CContext&) { return std::optional(classes); };
    binary_detail::CClassDictionary external(config, *index, *framing, values, c);
    external.prepareExternalWrite(c);
    const auto external_bytes = external.encodeClassesImpl(c, ctx);
    check(external_bytes.hasValue() && decode(external_bytes.value()).hasValue());
    config.m_externalClasses = [&](const CContext&) { return std::optional(invalid); };
    check(decode(external_bytes.value()).encounteredError());
}

} // namespace
int main() {
    dictionarySectionResults();
    auto config = CBinaryConfiguration::packed();
    const auto index = std::make_shared<CWideTestIndex>();
    const auto framing = positional_field();
    CContext c;
    CCallStackDebugContext ctx;
    for (auto schemas : {BinarySchemaSource::EXTERNAL, BinarySchemaSource::VERSIONED_EXTERNAL,
                         BinarySchemaSource::EMBEDDED}) {
        config.m_schemas = schemas;
        if (schemas == BinarySchemaSource::EMBEDDED)
            config.m_sections = {BinarySection::CLASSES, BinarySection::OBJECTS};
        config.m_classVersions["Node"] = 7;
        CCompiledStreamValues plan(binary_detail::value_configuration(config),
                                   StreamDocumentKind::BINARY, StreamPoolAvailability::ABSENT);
        const auto layout = binary_detail::section_layout(config, plan);
        binary_detail::CSession session(config, plan, layout, *index, *index, *framing,
                                        StreamDirection::READ, c);
        CBinaryDocumentSession& doc = session;
        auto read = [&](std::istream& in) { return doc.readClassImpl(in, c, ctx); };
        std::stringstream empty;
        check(read(empty).encounteredError());
        std::stringstream null_id;
        if (schemas == BinarySchemaSource::EMBEDDED)
            check(index->writeImpl(null_id, 0, ctx).hasValue());
        else
            check(
                doc.writeStringImpl(null_id, "", c, ctx, StreamStringRole::CLASS_NAME).hasValue());
        const auto null_class = read(null_id);
        check(null_class.hasValue() && null_class.value().empty());
        if (schemas == BinarySchemaSource::EMBEDDED) {
            std::stringstream invalid;
            check(index->writeImpl(invalid, 1, ctx).hasValue());
            const auto result = read(invalid);
            check(result.encounteredError() &&
                  result.getError()->code() == ErrorCode::INVALID_GRAPH_ENVELOPE);
            continue;
        }
        int callbacks = 0;
        bool allow = false;
        c.policy().m_authorizeBinaryVersionMismatch = [&](const CBinaryVersionMismatch& evidence) {
            ++callbacks;
            check(evidence.m_className == "Node" && evidence.m_stored == 8 &&
                  evidence.m_expected == 7);
            return allow;
        };
        auto name = [&](std::string_view n, std::optional<std::size_t> version) {
            std::stringstream bytes;
            check(doc.writeStringImpl(bytes, n, c, ctx, StreamStringRole::CLASS_NAME).hasValue());
            if (version)
                check(index->writeImpl(bytes, *version, ctx).hasValue());
            return bytes;
        };
        const bool versioned = schemas == BinarySchemaSource::VERSIONED_EXTERNAL;
        auto valid = name("Node", versioned ? std::optional<std::size_t>(7) : std::nullopt);
        const auto known = read(valid);
        check(known.hasValue() && known.value() == "Node" && callbacks == 0);
        std::istringstream truncated(valid.str().substr(0, 3));
        check(read(truncated).encounteredError());
        if (!versioned) {
            c.policy().m_authorizeBinaryVersionMismatch = {};
            continue;
        }
        auto no_version = name("Node", std::nullopt);
        check(read(no_version).encounteredError());
        auto missing = name("Other", 7);
        check(read(missing).encounteredError() && callbacks == 0);
        auto rejected = name("Node", 8);
        const auto failure = read(rejected);
        check(failure.encounteredError() &&
              failure.getError()->code() == ErrorCode::BINARY_VERSION_MISMATCH && callbacks == 1);
        allow = true;
        auto accepted = name("Node", 8);
        const auto approved = read(accepted);
        check(approved.hasValue() && approved.value() == "Node" && callbacks == 2);
        if constexpr (sizeof(std::size_t) > sizeof(std::uint32_t)) {
            auto overflow = name("Node", static_cast<std::size_t>(UINT64_C(0x100000000)));
            const auto error = read(overflow);
            check(error.encounteredError() &&
                  error.getError()->code() == ErrorCode::BINARY_VERSION_OUT_OF_RANGE &&
                  callbacks == 2);
        }
#if LO6RS_ENABLE_EXCEPTIONS
        allow = false;
        auto denied = name("Node", 8);
        CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
        bool caught = false;
        try {
            (void)doc.readClassImpl(denied, c, throwing);
        } catch (const CException& e) {
            caught = e.error().code() == ErrorCode::BINARY_VERSION_MISMATCH;
        }
        check(caught && callbacks == 3);
#endif
        c.policy().m_authorizeBinaryVersionMismatch = {};
    }
}
