#include "fixture.hpp"

void sections() {
    CStreamSectionPlan plan(
        {{"objects", {"classes", "strings"}}, {"strings", {}}, {"classes", {"strings"}}});
    LO6RS_TEST_CHECK(plan.readOrder() == (memory::Vector<std::size_t>{1, 2, 0}));
    LO6RS_TEST_CHECK(plan.finalizationOrder() == (memory::Vector<std::size_t>{0, 2, 1}));
    LO6RS_TEST_THROWS(CStreamSectionPlan({{"a", {"missing"}}}));
    LO6RS_TEST_THROWS(CStreamSectionPlan({{"a", {"b"}}, {"b", {"a"}}}));
    LO6RS_TEST_THROWS(CStreamSectionPlan({{"a", {}}, {"a", {}}}));
    CStreamDictionary<int> entries;
    LO6RS_TEST_CHECK(entries.append(7, 2) == 0 && entries.append(3, 2) == 1);
    LO6RS_TEST_CHECK(entries.find(7) == 0 && !entries.find(4));
    LO6RS_TEST_THROWS(entries.append(9, 2));
}
void primitive_validation() {
    for (std::size_t length : {0u, 1u, 4096u, 4097u, 8193u}) {
        std::istringstream payload(std::string(length, 'x') + "tail");
        stream_detail::skip_payload(payload, length);
        LO6RS_TEST_CHECK(payload.peek() == 't');
    }
    std::istringstream short_payload(std::string(4096, 'x'));
    LO6RS_TEST_THROWS(stream_detail::skip_payload(short_payload, 4097));
    for (unsigned value = 0; value <= 255; ++value) {
        std::stringstream bytes;
        lo6rs::serialization::detail::fixed_write(bytes, static_cast<std::uint8_t>(value));
        LO6RS_TEST_CHECK(bytes.str() == std::string(1, static_cast<char>(value)));
        LO6RS_TEST_CHECK(lo6rs::serialization::detail::fixed_read<std::uint8_t>(bytes) == value);
    }
    // Native results preserve framing and reject invalid payloads without a carrier.
    CContext native_context;
    // Exercise the physical identity dispatcher both with and without a
    // configured document; null, malformed address and truncated input.
    for (auto encoding :
         {BinaryReferenceEncoding::NUMERIC, BinaryReferenceEncoding::LEGACY_STRING}) {
        auto configuration = CBinaryConfiguration::packed();
        configuration.m_references = encoding;
        CCompiledStreamValues identity_plan(binary_detail::value_configuration(configuration),
                                            StreamDocumentKind::BINARY,
                                            StreamPoolAvailability::ABSENT);
        const auto layout = binary_detail::section_layout(configuration, identity_plan);
        const auto index = little_endian_index32();
        const auto framing = positional_field();
        CContext identity_context;
        binary_detail::CSession document(configuration, identity_plan, layout, *index, *index,
                                         *framing, StreamDirection::WRITE, identity_context);
        for (bool configured : {false, true}) {
            lo6rs::serialization::detail::context_execution(identity_context).m_pBinaryDocument =
                configured ? &document : nullptr;
            for (auto mode :
                 {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
                identity_context.identityEncoding() = mode;
                CCallStackDebugContext identity_ctx;
                using lo6rs::serialization::detail::read_object_identity_impl;
                using lo6rs::serialization::detail::write_object_identity_impl;
                const bool numeric = mode == ObjectIdentityEncoding::ADDRESS32 ||
                                     (configured && encoding == BinaryReferenceEncoding::NUMERIC);
                std::stringstream bytes;
                LO6RS_TEST_CHECK(
                    write_object_identity_impl<CBinary>(bytes, "42", identity_context, identity_ctx)
                        .hasValue());
                LO6RS_TEST_CHECK(
                    write_object_identity_impl<CBinary>(bytes, "", identity_context, identity_ctx)
                        .hasValue());
                LO6RS_TEST_CHECK(bytes.str() == (numeric ? std::string("\x2a\0\0\0\0\0\0\0", 8)
                                                         : std::string("\x02\0\0\0"
                                                                       "42\0\0\0\0",
                                                                       10)));
                const auto id =
                    read_object_identity_impl<CBinary>(bytes, identity_context, identity_ctx);
                LO6RS_TEST_CHECK(id.hasValue() && id.value() == "42");
                const auto null_id =
                    read_object_identity_impl<CBinary>(bytes, identity_context, identity_ctx);
                LO6RS_TEST_CHECK(null_id.hasValue() && null_id.value().empty());
                LO6RS_TEST_CHECK(
                    read_object_identity_impl<CBinary>(bytes, identity_context, identity_ctx)
                        .encounteredError());
                if (numeric) {
                    std::stringstream malformed;
                    const auto invalid = write_object_identity_impl<CBinary>(
                        malformed, "042", identity_context, identity_ctx);
                    LO6RS_TEST_CHECK(invalid.encounteredError() && malformed.str().empty());
                }
            }
        }
    }

    for (const auto& codec :
         {quoted_string(), terminated_string(), length_prefixed_string(network_index32()),
          length_prefixed_terminated_string(varuint_index()),
          hex_text_string(length_prefixed_string(network_index32()))}) {
        std::stringstream bytes;
        LO6RS_TEST_CHECK(codec->tryWrite(bytes, "abc", native_context).hasValue());
        const auto decoded = codec->tryRead(bytes, native_context);
        LO6RS_TEST_CHECK(decoded.hasValue() && decoded.value() == "abc");
        auto limited = native_context;
        limited.limits().m_maxString = 2;
        std::stringstream rejected;
        LO6RS_TEST_CHECK(codec->tryWrite(rejected, "abc", limited).encounteredError());
        LO6RS_TEST_CHECK(rejected.str().empty());
        std::istringstream empty;
        LO6RS_TEST_CHECK(codec->tryRead(empty, native_context).encounteredError());
    }
    std::stringstream terminated;
    LO6RS_TEST_CHECK(terminated_string()
                         ->tryWrite(terminated, std::string_view("a\0b", 3), native_context)
                         .encounteredError());
    LO6RS_TEST_CHECK(terminated.str().empty());
    auto length_terminal = length_prefixed_terminated_string(varuint_index());
    std::istringstream missing_nul(std::string("\x01"
                                               "ax",
                                               3));
    LO6RS_TEST_CHECK(length_terminal->tryRead(missing_nul, native_context).encounteredError());
    auto hex_codec = hex_text_string(terminated_string());
    std::istringstream malformed_hex("\"0g\"");
    LO6RS_TEST_CHECK(hex_codec->tryRead(malformed_hex, native_context).encounteredError());
    std::istringstream trailing_hex("\"610062\"");
    LO6RS_TEST_CHECK(hex_codec->tryRead(trailing_hex, native_context).encounteredError());
    LO6RS_TEST_CHECK(
        dictionary_string()->tryWrite(terminated, "abc", native_context).encounteredError());
    LO6RS_TEST_CHECK(dictionary_string()->tryRead(terminated, native_context).encounteredError());
    auto text = CStreamValueConfiguration::text();
    text.m_pStrings = length_prefixed_string(network_index32());
    LO6RS_TEST_THROWS(
        CCompiledStreamValues(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    text.m_pStrings = dictionary_string();
    LO6RS_TEST_THROWS(
        CCompiledStreamValues(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT));
    text.m_pStrings = hex_text_string(length_prefixed_string(network_index32()));
    CCompiledStreamValues compiled(text, StreamDocumentKind::TEXT, StreamPoolAvailability::ABSENT);
    CStreamValueSession session(compiled);
    CContext c;
    std::stringstream out;
    session.writeString(out, "a", c);
    LO6RS_TEST_CHECK(out.str() == "\"0000000161\"");
    LO6RS_TEST_CHECK(session.readString(out, c) == "a");
    std::istringstream bad("\"000000016161\"");
    LO6RS_TEST_THROWS(session.readString(bad, c));
    std::istringstream invalid("\"0g\"");
    LO6RS_TEST_THROWS(session.readString(invalid, c));
    // Erased/native descriptor dispatch must use the configured representation,
    // including its role bindings, and must not retry native framing on error.
    auto role_config = CStreamValueConfiguration::packed();
    role_config.bindString(StreamStringRole::VALUE, terminated_string());
    role_config.bindString(StreamStringRole::ENUM_NAME, length_prefixed_string(network_index32()));
    const CCompiledStreamValues role_plan(role_config, StreamDocumentKind::BINARY,
                                          StreamPoolAvailability::ABSENT);
    const CStreamValueSession role_session(role_plan);
    CContext configured;
    lo6rs::serialization::detail::context_execution(configured).m_pStreamValues = &role_session;
    CCallStackDebugContext ctx;
    CCallStackDebugContext::CFrame frame(ctx, {"outer configured string"});
    std::stringstream role_bytes;
    LO6RS_TEST_CHECK(
        role_session
            .writeStringImpl(role_bytes, "abc", configured, ctx, StreamStringRole::ENUM_NAME)
            .hasValue());
    LO6RS_TEST_CHECK(role_bytes.str() == std::string("\0\0\0\3abc", 7));
    const auto role_read =
        role_session.readStringImpl(role_bytes, configured, ctx, StreamStringRole::ENUM_NAME);
    LO6RS_TEST_CHECK(role_read.hasValue() && role_read.value() == "abc");
    const auto bad_role = static_cast<StreamStringRole>(99);
    const auto invalid_role = role_session.readStringImpl(role_bytes, configured, ctx, bad_role);
    LO6RS_TEST_CHECK(invalid_role.encounteredError() &&
                     invalid_role.describeError().find("outer configured string") !=
                         std::string::npos);
    auto type_ptr = value_type<std::string>();
    const auto& binary = format<CBinary>();
    LO6RS_TEST_CHECK(type_ptr->supportsResultIO(binary, configured));
    std::stringstream native_bytes;
    const std::string source = "abc";
    LO6RS_TEST_CHECK(
        type_ptr->writeImpl(native_bytes, &source, binary, configured, ctx).hasValue());
    LO6RS_TEST_CHECK(native_bytes.str() == std::string("abc\0", 4));
    std::string destination = "old";
    LO6RS_TEST_CHECK(
        type_ptr->readImpl(native_bytes, &destination, binary, configured, ctx).hasValue() &&
        destination == source);
    std::istringstream broken("no terminator");
    const auto failed_read = type_ptr->readImpl(broken, &destination, binary, configured, ctx);
    LO6RS_TEST_CHECK(failed_read.encounteredError() && destination == source &&
                     failed_read.describeError().find("configured string") != std::string::npos);
    std::pmr::monotonic_buffer_resource allocator;
    std::pmr::string managed("old", &allocator);
    auto managed_ptr = value_type<std::pmr::string>();
    std::istringstream managed_bytes(std::string("abc\0", 4));
    LO6RS_TEST_CHECK(
        managed_ptr->readImpl(managed_bytes, &managed, binary, configured, ctx).hasValue());
    LO6RS_TEST_CHECK(managed == "abc" && managed.get_allocator().resource() == &allocator);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing_ctx(ErrorPropagation::THROW_EXCEPTION);
    std::istringstream throwing_bytes("bad");
    bool caught_bool = false;
    try {
        (void)type_ptr->readImpl(throwing_bytes, &destination, binary, configured, throwing_ctx);
    } catch (const CSpecificException<CError>& exception) {
        caught_bool = exception.error().code() == ErrorCode::UNEXPECTED_END_OF_INPUT;
    }
    LO6RS_TEST_CHECK(caught_bool && destination == source);
#endif
    auto n_ptr = network_index32();
    std::stringstream index;
    n_ptr->write(index, 0x01020304);
    LO6RS_TEST_CHECK(index.str() == std::string("\x01\x02\x03\x04", 4));
    LO6RS_TEST_CHECK(n_ptr->read(index) == 0x01020304);
    std::istringstream truncated("\x01\x02");
    LO6RS_TEST_THROWS(n_ptr->read(truncated));
    std::stringstream indices;
    decimal_index()->write(indices, 12);
    decimal_index()->write(indices, 34);
    LO6RS_TEST_CHECK(indices.str() == "12;34;");
    LO6RS_TEST_CHECK(decimal_index()->read(indices) == 12 && decimal_index()->read(indices) == 34);
    auto limits = c;
    limits.limits().m_maxString = 1;
    std::ostringstream too_long;
    LO6RS_TEST_THROWS(session.writeString(too_long, "ab", limits));
    std::istringstream too_long_input("\"000000026162\"");
    LO6RS_TEST_THROWS(session.readString(too_long_input, limits));
    LO6RS_TEST_THROWS(session.writeInteger(too_long, 256, {1, StreamSignedness::UNSIGNED_VALUE}));
    LO6RS_TEST_THROWS(session.writeInteger(too_long, 0, {3, StreamSignedness::UNSIGNED_VALUE}));
}
