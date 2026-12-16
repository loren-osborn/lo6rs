#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/native_scalar_codec.hpp>
#include <lo6rs/formats/text_evidence.hpp>
#include <lo6rs/formats/text_fields.hpp>
#include <lo6rs/formats/field_dispatch.hpp>
#include <lo6rs/formats/string_result_dispatch.hpp>
#include <lo6rs/stream/collections.hpp>
#include <lo6rs/formats/native_collection_codec.hpp>
#include <sstream>
#include <lo6rs/binary/string_dictionary.hpp>
#include <lo6rs/binary/digest_io.hpp>
#include <lo6rs/reflection/object_base.hpp>
#include <cstdlib>
#include <cstdio>
#include <source_location>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition, std::source_location location = std::source_location::current()) {
    if (!condition) {
        std::fprintf(stderr, "Check failed at %s:%u\n", location.file_name(), location.line());
        std::abort();
    }
}
} // namespace
struct CContextObject : CObject {
    const CClassInfo& GetClassInfo() const override {
        std::abort();
    }
};
void nesting() {
    CContext context;
    context.limits().m_maxDepth = 2;
    context.limits().m_maxBlobBytes = 10;
    context.formatState() = 42;
    auto field = context.atField({nullptr, nullptr, nullptr, "value", 0});
    auto child = field.trySequenceElement();
    check(child.hasValue() && child.value().field().m_sequenceDepth == 1);
    check(child.value().field().m_name == "value" && child.value().limits().m_maxDepth == 1);
    check(child.value().tryNested().encounteredError());
    check(child.value().trySequenceElement().encounteredError());
    check(child.value().tryNestedDocumentInheritingKnowledge().encounteredError());
    auto inherited = field.tryNestedDocumentInheritingKnowledge();
    check(inherited.hasValue() && !inherited.value().formatState().has_value());
    check(inherited.value().field().m_name.empty() && inherited.value().limits().m_maxDepth == 1);
    CSerializationOptions options;
    options.limits().m_maxBlobBytes = 99;
    auto isolated = context.tryNestedDocumentIsolated(options);
    check(isolated.hasValue() && isolated.value().limits().m_maxBlobBytes == 10);
    options.limits().m_maxDepth = 0;
    check(context.tryNestedDocumentIsolated(options).encounteredError());
    CContextObject object;
    check(context.tryClaimRecordObject(object).hasValue());
    check(context.tryClaimRecordObject(object, true).encounteredError());
    check(context.tryTransitionCompatibility(CompatibilityMode::TRANSLATED).encounteredError());
    CTextSyntax syntax;
    check(syntax.tryValidate().hasValue());
    syntax.m_assignment = 'x';
    check(syntax.tryValidate().encounteredError());
    syntax.m_assignment = ':';
    syntax.m_indentation = "x";
    check(syntax.tryValidate().encounteredError());
    syntax.m_indentation = "  ";
    check(syntax.tryValidate().hasValue());
}
void transactions() {
    using Mode = CompatibilityMode;
    using Scope = serialization::detail::CAssetReadScope;
    CContext context;
    auto created = CAssetContext::tryCreate(Mode::STRICT, Mode::PERMISSIVE);
    check(created.hasValue());
    auto asset_ptr = created.value();
    context.knowledge().m_pAssetContext = asset_ptr;
    int calls = 0;
    context.policy().m_tryPrepareAssetRead =
        [&](const CContext& active, CCallStackDebugContext& debug) -> CResult<std::monostate> {
        ++calls;
        check(active.hasActiveAssetRead());
        check(active.tryTransitionCompatibility(Mode::TRANSLATED).hasValue());
        LO6RS_FAIL(debug, CError("reject preparation"));
    };
    auto failed = Scope::tryBegin(context);
    check(failed.encounteredError() &&
          failed.describeError().find("begin asset read transaction") != std::string::npos);
    check(calls == 1 && asset_ptr->mode() == Mode::STRICT);
    check(asset_ptr->tryFreeze().hasValue()); // active-read lock was released
    context.policy().m_tryPrepareAssetRead =
        [&](const CContext& active, CCallStackDebugContext&) -> CResult<std::monostate> {
        ++calls;
        return active.tryTransitionCompatibility(Mode::TRANSLATED);
    };
    std::optional<CContext> expired;
    {
        auto scope = Scope::tryBegin(context);
        check(scope.hasValue() && scope.value()->ownsTransaction());
        const auto& active = scope.value()->options();
        check(active.compatibilityMode() == Mode::TRANSLATED && asset_ptr->mode() == Mode::STRICT);
        check(asset_ptr->tryTransitionTo(Mode::PERMISSIVE).encounteredError());
        check(asset_ptr->tryFreeze().encounteredError());
        check(Scope::tryBegin(context).encounteredError());
        {
            auto nested = Scope::tryBegin(active);
            check(nested.hasValue() && !nested.value()->ownsTransaction());
            check(
                nested.value()->options().tryTransitionCompatibility(Mode::PERMISSIVE).hasValue());
            nested.value()->commit(); // nested commit cannot publish parent state
        }
        check(calls == 2 && asset_ptr->mode() == Mode::STRICT);
        expired = active;
        scope.value()->commit();
        check(asset_ptr->mode() == Mode::PERMISSIVE);
    }
    check(expired && !expired->hasActiveAssetRead());
    check(Scope::tryBegin(*expired).encounteredError());
    check(expired->tryNestedDocumentInheritingKnowledge().encounteredError());
    context.policy().m_tryPrepareAssetRead = {};
    context.policy().m_prepareAssetRead = [](const CContext&) {};
    check(Scope::tryBegin(context).encounteredError());
    context.policy().m_prepareAssetRead = {};
    context.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    check(Scope::tryBegin(context).encounteredError());
    context.policy().m_unknownFields = UnknownFieldPolicy::REJECT;
#if LO6RS_HAS_EXCEPTIONS
    context.policy().m_prepareAssetRead = [](const CContext&) {
        throw std::runtime_error("foreign failure");
    };
    bool caught = false;
    try {
        Scope scope(context);
    } catch (const std::runtime_error&) {
        caught = true;
    }
    check(caught && asset_ptr->tryFreeze().hasValue());
#endif
    context.policy().m_prepareAssetRead = {};
    check(Scope::tryBegin(context).hasValue());
}
void binary_dictionary_results() {
    using binary_detail::CStringDictionary;
    const auto value = []<class T>(CResult<T> result) -> T {
        check(result.hasValue());
        return result.value();
    };
    using Offset = BinaryOffsetEncoding;
    CContext context;
    const std::string embedded("a\0b", 3);
    for (auto offset : {Offset::FIXED32, Offset::FIXED64}) {
        const unsigned width = offset == Offset::FIXED32 ? 4 : 8;
        for (const auto& codec_ptr :
             {little_endian_index32(), varuint_index(), network_index32(), decimal_index()}) {
            CStringDictionary writer(offset, *codec_ptr);
            check(value(writer.tryInternString("", context)) == 0);
            check(value(writer.tryInternString("ab", context)) == 1);
            check(value(writer.tryInternString(embedded, context)) == 2);
            check(value(writer.tryInternString("ab", context)) == 1);
            std::ostringstream prefix;
            check(codec_ptr->tryWrite(prefix, 3).hasValue());
            std::string expected = prefix.str();
            for (unsigned start : {0u, 0u, 2u, 5u})
                for (unsigned i = 0; i < width; ++i)
                    expected.push_back(static_cast<char>(i < 4 ? (start >> (i * 8)) & 255 : 0));
            expected += "ab" + embedded;
            check(value(writer.tryEncodeStrings(context)) == expected);
            CStringDictionary reader(offset, *codec_ptr);
            // Every truncation must leave the same reader reusable.
            for (std::size_t i = 0; i < expected.size(); ++i) {
                check(reader.tryDecodeStrings(std::string_view(expected).substr(0, i), context)
                          .encounteredError());
                check(reader.snapshot().empty());
            }
            check(reader.tryDecodeStrings(expected + "!", context).encounteredError());
            auto duplicate = expected;
            duplicate[prefix.str().size() + 2 * width] = 0;
            check(reader.tryDecodeStrings(duplicate, context).encounteredError());
            check(reader.snapshot().empty());
            check(reader.tryDecodeStrings(expected, context).hasValue());
            check(reader.snapshot() == writer.snapshot());
            check(value(reader.tryLookupString(0)).empty());
            check(value(reader.tryLookupString(1)) == "ab");
            check(value(reader.tryLookupString(2)) == embedded);
            check(reader.tryLookupString(3).encounteredError());
            check(value(reader.tryInternString(embedded, context)) == 2);
            check(reader.tryInternString("new", context).encounteredError());
            check(reader.tryDecodeStrings(expected, context).encounteredError());
            check(value(reader.tryEncodeStrings(context)) == expected);
            auto tight = context;
            tight.limits().m_maxGraphBytes = expected.size();
            check(writer.tryEncodeStrings(tight).hasValue());
            --tight.limits().m_maxGraphBytes;
            check(writer.tryEncodeStrings(tight).encounteredError());
            CStringDictionary fresh(offset, *codec_ptr);
            check(fresh.tryDecodeStrings(expected, tight).encounteredError());
            tight = context;
            tight.limits().m_maxCollection = 2;
            check(fresh.tryDecodeStrings(expected, tight).encounteredError());
            check(writer.tryEncodeStrings(tight).encounteredError());
            tight = context;
            tight.limits().m_maxString = 2;
            check(fresh.tryDecodeStrings(expected, tight).encounteredError());
            check(fresh.snapshot().empty());
            check(fresh.tryInstallFixed({"x", "x"}, context).encounteredError());
            check(fresh.snapshot().empty());
            check(fresh.tryInstallFixed({"x", embedded}, context).hasValue());
            check(value(fresh.tryInternString(embedded, context)) == 1);
            check(fresh.tryInternString("z", context).encounteredError());
        }
    }
    CStringDictionary empty(Offset::FIXED32, *varuint_index());
    auto encoded = empty.tryEncodeStrings(context);
    check(encoded.hasValue());
    CStringDictionary decoded(Offset::FIXED32, *varuint_index());
    check(decoded.tryDecodeStrings(encoded.value(), context).hasValue());
    check(decoded.tryDecodeStrings(encoded.value(), context).encounteredError());
    check(decoded.tryInternString("", context).encounteredError());
    CStringDictionary invalid(static_cast<Offset>(99), *varuint_index());
    check(invalid.tryEncodeStrings(context).encounteredError());
    check(invalid.tryDecodeStrings(encoded.value(), context).encounteredError());
    CCallStackDebugContext debug;
    CCallStackDebugContext::CFrame outer(debug, {"outer document"});
    CStringDictionary damaged(Offset::FIXED32, *little_endian_index32());
    auto failure = damaged.decodeStringsImpl("x", context, debug);
    check(failure.encounteredError() &&
          failure.describeError().find(
              "outer document: decode Binary string dictionary: stream index") == 0);
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame throwing_outer(throwing, {"outer document"});
    try {
        (void)damaged.decodeStringsImpl("x", context, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.describe() == failure.describeError();
    }
    check(caught && damaged.snapshot().empty());
#endif
}
void binary_digest_results() {
    using namespace lo6rs::serialization::binary_detail;
    CContext c;
    CCallStackDebugContext context;
    CCallStackDebugContext::CFrame outer(context, {"outer section"});
    auto algorithm = crc32_digest();
    std::ostringstream out;
    check(write_digest_evidence_impl(out, *algorithm, "123456789", c, context).hasValue());
    const auto bytes = out.str();
    const std::string name(algorithm->identity());
    check(bytes == std::string(1, static_cast<char>(name.size())) + std::string(3, '\0') + name +
                       std::string("\x04\0\0\0\xcb\xf4\x39\x26", 8));
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream in(bytes.substr(0, n));
        check(
            read_verified_digest_impl(in, *algorithm, "123456789", c, context).encounteredError());
    }
    std::istringstream valid(bytes);
    check(read_verified_digest_impl(valid, *algorithm, "123456789", c, context).hasValue());
    check(require_end_impl(valid, context).hasValue());
    std::istringstream trailing(bytes + "x");
    check(read_digest_record_impl(trailing, *algorithm, c, context).hasValue());
    check(require_end_impl(trailing, context).encounteredError());
    std::istringstream wrong(bytes);
    check(read_digest_record_impl(wrong, *adler32_digest(), c, context).encounteredError());
    std::istringstream mismatch(bytes);
    const auto failure = read_verified_digest_impl(mismatch, *algorithm, "wrong", c, context);
    check(failure.encounteredError() &&
          failure.describeError().find("outer section: verify Binary schema digest") == 0);
    std::ostringstream invalid;
    check(write_digest_record_impl(invalid, {name, {}}, c, context).encounteredError());
    check(invalid.str().empty());
    c.limits().m_maxString = name.size() - 1;
    check(write_digest_evidence_impl(invalid, *algorithm, "123456789", c, context)
              .encounteredError());
    check(invalid.str().empty());
    std::istringstream limited(bytes);
    check(read_digest_record_impl(limited, *algorithm, c, context).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    c.limits().m_maxString = name.size();
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame throwing_outer(throwing, {"outer section"});
    std::istringstream wrong_value(bytes);
    bool caught = false;
    try {
        (void)read_verified_digest_impl(wrong_value, *algorithm, "wrong", c, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.describe() == failure.describeError();
    }
    check(caught);
#endif
}
template <class F> void nativeScalarResults() {
    CContext c;
    const auto field = c.atField({nullptr, nullptr, nullptr, "test scalar", 0});
    std::ostringstream out;
    check(CCodec<std::int32_t, F>::tryWrite(out, -12345, field).hasValue());
    if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
        out.put(' ');
    check(CCodec<bool, F>::tryWrite(out, false, field).hasValue());
    std::istringstream in(out.str());
    const auto integer = CCodec<std::int32_t, F>::tryRead(in, field);
    check(integer.hasValue() && integer.value() == -12345);
    const auto boolean = CCodec<bool, F>::tryRead(in, field);
    check(boolean.hasValue() && !boolean.value());
    std::istringstream empty;
    const auto failed = CCodec<std::int32_t, F>::tryRead(empty, field);
    check(failed.encounteredError() &&
          failed.describeError().find("test scalar") != std::string::npos);
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext debug(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        std::istringstream truncated;
        (void)CCodec<std::int32_t, F>::readImpl(truncated, field, debug);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == failed.describeError();
    }
    check(caught);
#endif
}
template <class F> void nativeBinaryContainers() {
    CCallStackDebugContext debug;
    std::ostringstream out;
    check(F::sequenceBeginWriteImpl(out, 128, debug).hasValue());
    check(F::stringWriteImpl(out, "hello", debug).hasValue());
    std::istringstream in(out.str());
    const auto count = F::sequenceBeginReadImpl(in, debug);
    check(count.hasValue() && count.value() == 128);
    const auto text = F::stringReadIntoImpl(in, 5, std::string{}, debug);
    check(text.hasValue() && text.value() == "hello");
    std::istringstream truncated(out.str().substr(0, out.str().size() - 1));
    check(F::sequenceBeginReadImpl(truncated, debug).hasValue());
    check(F::stringReadIntoImpl(truncated, 5, std::string{}, debug).encounteredError());
}
void textEvidenceResults() {
    CContext c;
    CCallStackDebugContext debug;
    CCallStackDebugContext::CFrame outer(debug, {"outer evidence"});
    const std::string value = R"({[1, "a\"b", (2)]})";
    std::istringstream in(value + ";tail");
    auto parsed = serialization::detail::CGenericParser(in, c).parseImpl(debug);
    check(parsed.hasValue() && parsed.value().render() == value && in.peek() == ';');
    for (std::size_t i = 0; i <= value.size(); ++i) {
        std::istringstream truncated(value.substr(0, i));
        auto result = serialization::detail::CGenericParser(truncated, c).parseImpl(debug);
        check(result.encounteredError() &&
              result.describeError().find("outer evidence") != std::string::npos);
    }
    for (const auto* invalid : {";", "[1};", "\"abc\\"}) {
        std::istringstream bad(invalid);
        check(serialization::detail::CGenericParser(bad, c).tryParse().encounteredError());
    }
    for (int i = 0; i < 3; ++i) {
        CContext limited;
        if (i == 0)
            limited.limits().m_maxString = value.size() - 1;
        if (i == 1)
            limited.limits().m_maxCollection = 1;
        if (i == 2)
            limited.limits().m_maxDepth = 1;
        std::istringstream bounded(value + ";");
        check(
            serialization::detail::CGenericParser(bounded, limited).tryParse().encounteredError());
    }
    auto compare = [&](std::string_view a, std::string_view b) {
        return serialization::detail::text_candidate_equivalent_impl(a, b, c, debug);
    };
    auto equal = compare(R"([1.0, "a"])", R"([1e0,"\x61"])");
    check(equal.hasValue() && equal.value());
    auto mismatch = compare("-0", "0");
    check(mismatch.hasValue() && !mismatch.value());
    check(compare("\"unterminated", "\"a\"").encounteredError());
    check(compare("\"\\q\"", "\"a\"").encounteredError());
#if LO6RS_HAS_EXCEPTIONS
    std::istringstream masked("[1");
    masked.exceptions(std::ios::eofbit | std::ios::failbit);
    check(serialization::detail::CGenericParser(masked, c).tryParse().encounteredError());
#endif
#if LO6RS_ENABLE_EXCEPTIONS
    std::istringstream broken("[1");
    auto expected = serialization::detail::CGenericParser(broken, c).parseImpl(debug);
    bool caught = false;
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame same(throwing, {"outer evidence"});
    try {
        std::istringstream bad("[1");
        (void)serialization::detail::CGenericParser(bad, c).parseImpl(throwing);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == expected.describeError();
    }
    check(caught);
#endif
}
void configuredCollectionResults() {
    CContext c;
    c.limits().m_maxCollection = 2;
    CCallStackDebugContext debug;
    CCallStackDebugContext::CFrame outer(debug, {"outer collection"});
    check(tryCountedCollection({}).encounteredError());
    check(tryMarkedCollection('[', ']', ']').encounteredError());
    check(tryTextCollection(static_cast<TextCollectionLayout>(99)).encounteredError());
    const auto counted_result = tryCountedCollection(little_endian_index32());
    check(counted_result.hasValue());
    const auto counted = counted_result.value();
    std::ostringstream out;
    check(counted->beginWriteImpl(out, 3, c, debug).encounteredError() && out.str().empty());
    check(counted->beginWriteImpl(out, 2, c, debug).hasValue());
    std::istringstream in(out.str());
    auto count = counted->beginReadImpl(in, c, debug);
    check(count.hasValue() && count.value() == 2);
    check(counted->hasItemImpl(in, c, debug).encounteredError());
    std::istringstream excess(std::string("\3\0\0\0", 4));
    check(counted->beginReadImpl(excess, c, debug).encounteredError());
    std::istringstream truncated(out.str().substr(0, 3));
    auto failure = counted->beginReadImpl(truncated, c, debug);
    check(failure.encounteredError() &&
          failure.describeError().find("outer collection") != std::string::npos);

    const auto marked_result = tryMarkedCollection('[', '+', ']');
    check(marked_result.hasValue());
    const auto marked = marked_result.value();
    std::ostringstream bytes;
    check(marked->beginWriteImpl(bytes, 1, c, debug).hasValue());
    check(marked->itemBeginWriteImpl(bytes, c, 0, debug).hasValue());
    bytes.put(']'); // a payload may contain the closing marker
    check(marked->itemEndWriteImpl(bytes, c, debug).hasValue());
    check(marked->endWriteImpl(bytes, c, debug).hasValue() && bytes.str() == "[+]]");
    std::istringstream markers(bytes.str());
    auto open = marked->beginReadImpl(markers, c, debug);
    check(open.hasValue() && !open.value());
    auto more = marked->hasItemImpl(markers, c, debug);
    check(more.hasValue() && more.value() && markers.peek() == '+');
    check(marked->itemBeginReadImpl(markers, c, 0, debug).hasValue());
    check(markers.get() == ']');
    check(marked->itemEndReadImpl(markers, c, debug).hasValue());
    auto end = marked->hasItemImpl(markers, c, debug);
    check(end.hasValue() && !end.value() && markers.peek() == ']');
    check(marked->endReadImpl(markers, c, debug).hasValue());
    for (const auto* invalid : {"", "x"}) {
        std::istringstream bad(invalid);
        check(marked->hasItemImpl(bad, c, debug).encounteredError());
    }
    for (auto layout : {TextCollectionLayout::COMPACT, TextCollectionLayout::INDENTED}) {
        const auto codec_result = tryTextCollection(layout);
        check(codec_result.hasValue());
        const auto codec = codec_result.value();
        std::ostringstream text;
        check(codec->beginWriteImpl(text, 1, c, debug).hasValue());
        check(codec->itemBeginWriteImpl(text, c, 0, debug).hasValue());
        text << 7;
        check(codec->itemEndWriteImpl(text, c, debug).hasValue());
        check(codec->endWriteImpl(text, c, debug).hasValue());
        check(text.str() == (layout == TextCollectionLayout::COMPACT ? "[7;]" : "[\n    7;\n]"));
        std::istringstream read(text.str());
        check(codec->beginReadImpl(read, c, debug).hasValue());
        auto item = codec->hasItemImpl(read, c, debug);
        check(item.hasValue() && item.value());
        check(codec->itemBeginReadImpl(read, c, 0, debug).hasValue());
        int v{};
        read >> v;
        check(v == 7 && codec->itemEndReadImpl(read, c, debug).hasValue());
        auto done = codec->hasItemImpl(read, c, debug);
        check(done.hasValue() && !done.value());
        check(codec->endReadImpl(read, c, debug).hasValue());
        std::istringstream bad("x");
        check(codec->endReadImpl(bad, c, debug).encounteredError());
        std::ostringstream bad_out;
        check(codec->endWriteImpl(bad_out, c, debug).encounteredError() && bad_out.str().empty());
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    CCallStackDebugContext::CFrame same(throwing, {"outer collection"});
    bool caught = false;
    try {
        std::istringstream bad(out.str().substr(0, 3));
        (void)counted->beginReadImpl(bad, c, throwing);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == failure.describeError();
    }
    check(caught);
#endif
}
template <class F> void nativeCollectionResults() {
    CContext c;
    c.limits().m_maxCollection = 3;
    const auto field = c.atField({nullptr, nullptr, nullptr, "samples", 0});
    using Vector = CCodec<std::vector<std::int32_t>, F>;
    const std::vector<std::int32_t> expected{-5, 20, 7};
    std::ostringstream out;
    check(Vector::tryWrite(out, expected, field).hasValue());
    const auto bytes = out.str();
    if constexpr (std::same_as<F, CText>)
        check(bytes == "[\n    -5;\n    20;\n    7;\n]");
    else if constexpr (std::same_as<F, CLegacyText>)
        check(bytes == "[3;-5;20;7;]");
    std::istringstream in(bytes + "x");
    const auto read = Vector::tryRead(in, field);
    check(read.hasValue() && read.value() == expected && in.peek() == 'x');
    for (std::size_t i = 0; i < bytes.size(); ++i) {
        std::istringstream truncated(bytes.substr(0, i));
        auto result = Vector::tryRead(truncated, field);
        check(result.encounteredError() &&
              result.describeError().find("samples") != std::string::npos);
    }
    CContext limited = field;
    limited.limits().m_maxCollection = 2;
    std::ostringstream rejected;
    check(Vector::tryWrite(rejected, expected, limited).encounteredError() &&
          rejected.str().empty());
    std::istringstream excess(bytes);
    check(Vector::tryRead(excess, limited).encounteredError());
    if constexpr (std::same_as<F, CText>)
        check(excess.peek() == '7');
    else if constexpr (std::same_as<F, CLegacyText>)
        check(excess.tellg() == 3);
    else
        check(excess.tellg() == (std::same_as<F, CBinary> ? 4 : 1));
    CContext shallow = field;
    shallow.limits().m_maxDepth = 1;
    std::istringstream depth(bytes);
    check(Vector::tryRead(depth, shallow).encounteredError() && depth.tellg() == 0);
    using Array = CCodec<std::array<std::int32_t, 3>, F>;
    std::istringstream arr(bytes);
    auto fixed = Array::tryRead(arr, field);
    check(fixed.hasValue() && fixed.value() == std::array<std::int32_t, 3>{-5, 20, 7});
    std::ostringstream arr_out;
    check(Array::tryWrite(arr_out, {-5, 20, 7}, field).hasValue() && arr_out.str() == bytes);
    using SmallArray = CCodec<std::array<std::int32_t, 2>, F>;
    std::istringstream too_many(bytes);
    check(SmallArray::tryRead(too_many, field).encounteredError());
    std::ostringstream two;
    check(Vector::tryWrite(two, {1, 2}, field).hasValue());
    std::istringstream too_few(two.str());
    check(Array::tryRead(too_few, field).encounteredError());
    using Optional = CCodec<std::optional<std::int32_t>, F>;
    for (auto value : {std::optional<std::int32_t>{}, std::optional<std::int32_t>{12}}) {
        std::ostringstream encoded;
        check(Optional::tryWrite(encoded, value, field).hasValue());
        std::istringstream decoded(encoded.str());
        auto result = Optional::tryRead(decoded, field);
        check(result.hasValue() && result.value() == value);
    }
    std::istringstream bad_optional(two.str());
    check(Optional::tryRead(bad_optional, field).encounteredError());
    using Nested = CCodec<std::vector<std::optional<std::int32_t>>, F>;
    const std::vector<std::optional<std::int32_t>> nested{2, std::nullopt, -7};
    std::ostringstream nested_out;
    check(Nested::tryWrite(nested_out, nested, field).hasValue());
    std::istringstream nested_in(nested_out.str());
    auto nested_result = Nested::tryRead(nested_in, field);
    check(nested_result.hasValue() && nested_result.value() == nested);
    using PmrVector = CCodec<std::pmr::vector<std::int32_t>, F>;
    std::istringstream pmr_in(bytes);
    auto pmr = PmrVector::tryRead(pmr_in, field);
    check(pmr.hasValue() && pmr.value().get_allocator().resource() == memory::resource());
    check(std::equal(pmr.value().begin(), pmr.value().end(), expected.begin(), expected.end()));
    const auto marked_result = [] {
        if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
            return tryTextCollection(TextCollectionLayout::COMPACT);
        else
            return tryMarkedCollection('[', '+', ']');
    }();
    check(marked_result.hasValue());
    auto marked = marked_result.value();
    CContext configured = field;
    serialization::detail::context_execution(configured).m_pStreamCollections = marked.get();
    std::ostringstream marked_out;
    check(Vector::tryWrite(marked_out, {93, 1}, configured).hasValue());
    std::istringstream marked_in(marked_out.str());
    auto decoded = Vector::tryRead(marked_in, configured);
    check(decoded.hasValue() && decoded.value() == std::vector<std::int32_t>{93, 1});
    configured.limits().m_maxCollection = 1;
    std::istringstream extra(marked_out.str());
    check(Vector::tryRead(extra, configured).encounteredError());
    if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
        check(extra.peek() == '1');
    else
        check(extra.peek() == '+');
    std::istringstream truncated(marked_out.str().substr(0, marked_out.str().size() - 1));
    configured.limits().m_maxCollection = 3;
    check(Vector::tryRead(truncated, configured).encounteredError());
#if LO6RS_ENABLE_EXCEPTIONS
    auto malformed = bytes.substr(0, bytes.size() - 1);
    if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>)
        malformed[malformed.find('7')] = 'x';
    std::istringstream bad(malformed);
    auto failure = Vector::tryRead(bad, field);
    check(failure.encounteredError() &&
          failure.describeError().find("read collection element 2") != std::string::npos);
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    bool caught = false;
    try {
        std::istringstream broken(malformed);
        (void)Vector::readImpl(broken, field, throwing);
    } catch (const CSpecificException<CError>& error) {
        caught = error.describe() == failure.describeError();
    }
    check(caught);
#endif
}
template <class F> void erasedCollectionResults() {
    using namespace serialization::detail;
    CFormat format{ilcpl::type_id<F>(),
                   "test",
                   "test",
                   false,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr};
    CContext c;
    CCallStackDebugContext context;
    std::istringstream unsupported("untouched");
    std::ostringstream rejected;
    check(sequence_reader_impl(unsupported, format, 2, c, context).encounteredError());
    check(unsupported.peek() == 'u');
    check(sequence_begin_impl(rejected, format, 2, c, context).encounteredError());
    check(sequence_item_begin_impl(rejected, format, c, 0, context).encounteredError());
    check(sequence_item_end_impl(rejected, format, c, context).encounteredError());
    check(sequence_end_impl(rejected, format, c, context).encounteredError());
    check(rejected.str().empty());
    format.m_pResultSequence = &native_sequence_result_codec<F>();
    const std::vector<int> values{7, -2};
    auto exercise = [&] {
        std::ostringstream out, expected;
        check(CCodec<std::vector<int>, F>::tryWrite(expected, values, c).hasValue());
        check(sequence_begin_impl(out, format, values.size(), c, context).hasValue());
        for (std::size_t i = 0; i < values.size(); ++i) {
            check(sequence_item_begin_impl(out, format, c, i, context).hasValue());
            check(CCodec<int, F>::tryWrite(out, values[i], c).hasValue());
            check(sequence_item_end_impl(out, format, c, context).hasValue());
        }
        check(sequence_end_impl(out, format, c, context).hasValue());
        check(out.str() == expected.str());
        std::istringstream in(out.str());
        auto opened = sequence_reader_impl(in, format, values.size(), c, context);
        check(opened.hasValue());
        auto cursor = ::lo6rs::detail::take_fresh_success(std::move(opened));
        for (int value : values) {
            auto more = cursor.nextImpl(context);
            check(more.hasValue() && more.value());
            check(cursor.beginItemImpl(context).hasValue());
            auto decoded = CCodec<int, F>::tryRead(in, c);
            check(decoded.hasValue() && decoded.value() == value);
            check(cursor.itemImpl(context).hasValue());
        }
        check(cursor.finishImpl(context).hasValue());
        check(in.peek() == EOF);
        std::istringstream limited(out.str());
        auto small = sequence_reader_impl(limited, format, 0, c, context);
        if (small.hasValue()) {
            auto limited_cursor = ::lo6rs::detail::take_fresh_success(std::move(small));
            check(limited_cursor.nextImpl(context).encounteredError());
        }
        c.limits().m_maxCollection = 1;
        std::ostringstream excessive;
        check(sequence_begin_impl(excessive, format, 2, c, context).encounteredError());
        check(excessive.str().empty());
        c.limits().m_maxCollection = 10;
    };
    exercise();
    auto configured = [] {
        if constexpr (NativeTextSequence<F>)
            return tryTextCollection(TextCollectionLayout::COMPACT);
        else
            return tryMarkedCollection('[', '+', ']');
    }();
    check(configured.hasValue());
    context_execution(c).m_pStreamCollections = configured.value().get();
    exercise();
    format.m_pResultSequence = nullptr;
    exercise();
}
template <bool Legacy> void nativeFieldResults() {
    using Fields = serialization::detail::CNativeTextFields<Legacy>;
    CContext c;
    CCallStackDebugContext ctx;
    std::ostringstream out;
    check(Fields::beginWrite(out, c, ctx).hasValue());
    check(Fields::fieldWrite(out, "a\"b", c, ctx).hasValue());
    check(tryWriteTextNumber(out, 42).hasValue());
    check(Fields::fieldEndWrite(out, c, ctx).hasValue());
    check(Fields::endWrite(out, c, ctx).hasValue());
    check(out.str() == (Legacy ? "{\n  \"a\\\"b\" = 42;\n}\n" : "{\n    \"a\\\"b\" = 42;\n}"));
    std::istringstream in(out.str());
    check(Fields::beginRead(in, c, ctx).hasValue());
    auto header = Fields::nextHeader(in, c, ctx);
    check(header.hasValue() && header.value() && header.value()->m_key == "a\"b");
    check(header.value()->m_spelling == "\"a\\\"b\" = ");
    auto value = tryReadTextNumber<int>(in);
    check(value.hasValue() && value.value() == 42);
    check(Fields::fieldEndRead(in, c, ctx).hasValue());
    auto end = Fields::nextHeader(in, c, ctx);
    check(end.hasValue() && !end.value());
    check(in.peek() == '}');
    check(Fields::endRead(in, c, ctx).hasValue());
    for (const auto* bad : {"", "\"", "\"\\q\"=", "\"\"=", "\"a\":", "x"}) {
        std::istringstream input(bad);
        check(Fields::nextHeader(input, c, ctx).encounteredError());
    }
    std::istringstream encoded("\"\\x61\"\t = \t7;");
    auto preserved = Fields::nextHeader(encoded, c, ctx);
    check(preserved.hasValue() && preserved.value() && preserved.value()->m_key == "a");
    check(preserved.value()->m_spelling == "\"\\x61\"\t = \t" && encoded.peek() == '7');
    std::ostringstream reject;
    check(
        Fields::writeHeader(reject, "b", preserved.value()->m_spelling, c, ctx).encounteredError());
    check(reject.str().empty());
    check(Fields::writeHeader(reject, "a", "\"a\"=1;", c, ctx).encounteredError());
    check(reject.str().empty());
    c.limits().m_maxGraphBytes = 4;
    std::istringstream limited("\"a\" = 3");
    check(Fields::nextHeader(limited, c, ctx).encounteredError());
    check(limited.peek() == '=');
    std::istringstream spaces("  \tx");
    check(Fields::readSpace(spaces, 2, ctx).encounteredError());
    check(spaces.peek() == '\t');
    check(Fields::writeSpace(reject, "x", c, ctx).encounteredError());
    check(reject.str().empty());
    if constexpr (!Legacy) {
        std::ostringstream invalid;
        check(Fields::endWrite(invalid, c, ctx).encounteredError());
        check(invalid.str().empty());
        CTextSyntax syntax;
        syntax.m_objectOpen = '[';
        syntax.m_objectClose = ']';
        syntax.m_collectionOpen = '{';
        syntax.m_collectionClose = '}';
        syntax.m_assignment = ':';
        syntax.m_separator = ',';
        syntax.m_indentation = "\t";
        serialization::detail::context_execution(c).m_pStreamTextSyntax = &syntax;
        std::ostringstream configured;
        check(Fields::beginWrite(configured, c, ctx).hasValue());
        check(Fields::fieldWrite(configured, "a", c, ctx).hasValue());
        check(tryWriteTextNumber(configured, 7).hasValue());
        check(Fields::fieldEndWrite(configured, c, ctx).hasValue());
        check(Fields::endWrite(configured, c, ctx).hasValue());
        check(configured.str() == "[\n\t\"a\" : 7,\n]");
        std::istringstream read(configured.str());
        check(Fields::beginRead(read, c, ctx).hasValue());
        auto name = Fields::nextHeader(read, c, ctx);
        check(name.hasValue() && name.value() && name.value()->m_key == "a" &&
              name.value()->m_spelling.empty());
        auto decoded = tryReadTextNumber<int>(read);
        check(decoded.hasValue() && decoded.value() == 7);
        check(Fields::fieldEndRead(read, c, ctx).hasValue());
        check(Fields::endRead(read, c, ctx).hasValue());
    }
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    std::istringstream a("\"bad\\q\" = 0"), b(a.str());
    auto result = Fields::nextHeader(a, CContext{}, ctx);
    bool caught = false;
    try {
        (void)Fields::nextHeader(b, CContext{}, throwing);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == result.describeError();
    }
    check(caught);
#endif
}
template <class F> void erasedFieldResults() {
    using namespace serialization::detail;
    CFormat format{ilcpl::type_id<F>(),
                   "test",
                   "test",
                   false,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr};
    CContext c;
    CCallStackDebugContext ctx;
    std::ostringstream rejected;
    std::istringstream unread("untouched");
    check(object_begin_write_impl(rejected, format, c, ctx).encounteredError());
    check(object_end_write_impl(rejected, format, c, ctx).encounteredError());
    check(object_field_write_impl(rejected, format, "a", c, ctx).encounteredError());
    check(object_field_end_write_impl(rejected, format, c, ctx).encounteredError());
    check(object_begin_read_impl(unread, format, c, ctx).encounteredError());
    check(object_end_read_impl(unread, format, c, ctx).encounteredError());
    check(object_field_read_impl(unread, format, "a", c, ctx).encounteredError());
    check(object_field_end_read_impl(unread, format, c, ctx).encounteredError());
    check(object_next_header_impl(unread, format, c, ctx).encounteredError());
    check(
        object_preserved_header_impl(rejected, format, "a", "\"a\" = ", c, ctx).encounteredError());
    check(rejected.str().empty() && unread.peek() == 'u');
    format.m_pResultFields = &native_field_result_codec<F>();
    std::ostringstream out;
    check(object_begin_write_impl(out, format, c, ctx).hasValue());
    check(object_field_write_impl(out, format, "a", c, ctx).hasValue());
    check(CCodec<int, F>::writeImpl(out, 42, c, ctx).hasValue());
    check(object_field_end_write_impl(out, format, c, ctx).hasValue());
    check(object_end_write_impl(out, format, c, ctx).hasValue());
    std::istringstream in(out.str());
    check(object_begin_read_impl(in, format, c, ctx).hasValue());
    check(object_field_read_impl(in, format, "a", c, ctx).hasValue());
    auto decoded = CCodec<int, F>::readImpl(in, c, ctx);
    check(decoded.hasValue() && decoded.value() == 42);
    check(object_field_end_read_impl(in, format, c, ctx).hasValue());
    check(object_end_read_impl(in, format, c, ctx).hasValue());
    if constexpr (std::same_as<F, CText> || std::same_as<F, CLegacyText>) {
        const auto& layout = *format.m_pResultFields->m_pLayout;
        std::ostringstream preserved;
        check(layout.m_pBegin(preserved, ctx).hasValue());
        check(layout.m_pField(preserved, "a", "\n\t", "\"\\x61\"\t= ", c, ctx).hasValue());
        check(tryWriteTextNumber(preserved, 7).hasValue());
        check(layout.m_pFieldEnd(preserved, ctx).hasValue());
        check(layout.m_pEnd(preserved, "\n", c, ctx).hasValue());
        check(preserved.str() ==
              (std::same_as<F, CText> ? "{\n\t\"\\x61\"\t= 7;\n}" : "{\n\t\"\\x61\"\t= 7;\n}\n"));
        std::istringstream captured(preserved.str());
        check(object_begin_read_impl(captured, format, c, ctx).hasValue());
        auto space = layout.m_pReadSpace(captured, 2, ctx);
        check(space.hasValue() && space.value() == "\n\t");
        auto header = object_next_header_impl(captured, format, c, ctx);
        check(header.hasValue() && header.value() && header.value()->m_key == "a");
        std::ostringstream invalid;
        check(layout.m_pField(invalid, "b", "\n", "\"a\" = ", c, ctx).encounteredError());
        check(invalid.str().empty());
    } else {
        check(!format.m_pResultFields->m_pLayout);
        check(object_next_header_impl(unread, format, c, ctx).encounteredError());
        check(unread.peek() == 'u');
    }
}
template <class F> void erasedStringResults() {
    using namespace serialization::detail;
    CFormat format{ilcpl::type_id<F>(),
                   "test",
                   "test",
                   false,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr,
                   nullptr};
    CContext c;
    CCallStackDebugContext ctx;
    const std::string value("a\0b", 3);
    std::stringstream bytes;
    check(supports_string_result(format, c));
    check(write_string_result(bytes, value, format, c, ctx).hasValue());
    auto decoded = read_string_result(bytes, std::string{}, format, c, ctx);
    check(decoded.hasValue() && decoded.value() == value);
    std::stringstream truncated(bytes.str().substr(0, bytes.str().size() - 1));
    check(read_string_result(truncated, std::string{}, format, c, ctx).encounteredError());
    c.limits().m_maxString = 2;
    std::stringstream rejected;
    const auto status = write_string_result(rejected, value, format, c, ctx);
    check(status.encounteredError() &&
          status.getError()->code() == ErrorCode::STRING_LIMIT_EXCEEDED);
    check(rejected.str().empty());
    std::stringstream oversized(bytes.str());
    check(read_string_result(oversized, std::string{}, format, c, ctx).encounteredError());
}
int main() {
    erasedStringResults<CBinary>();
    erasedStringResults<CWire>();
    erasedStringResults<CText>();
    erasedStringResults<CLegacyText>();
    erasedFieldResults<CBinary>();
    erasedFieldResults<CWire>();
    erasedFieldResults<CText>();
    erasedFieldResults<CLegacyText>();
    nativeFieldResults<false>();
    nativeFieldResults<true>();
    erasedCollectionResults<CBinary>();
    erasedCollectionResults<CWire>();
    erasedCollectionResults<CText>();
    erasedCollectionResults<CLegacyText>();
    nativeCollectionResults<CBinary>();
    nativeCollectionResults<CWire>();
    nativeCollectionResults<CText>();
    nativeCollectionResults<CLegacyText>();
    configuredCollectionResults();
    textEvidenceResults();
    nativeScalarResults<CBinary>();
    nativeScalarResults<CWire>();
    nativeScalarResults<CText>();
    nativeScalarResults<CLegacyText>();
    nativeBinaryContainers<CBinary>();
    nativeBinaryContainers<CWire>();
    nesting();
    transactions();
    binary_dictionary_results();
    binary_digest_results();
    using Mode = CompatibilityMode;
    CAssetContext strict;
    check(strict.tryTransitionTo(Mode::PERMISSIVE).encounteredError());
    check(strict.mode() == Mode::STRICT);
    check(CAssetContext::tryCreate(Mode::TRANSLATED, Mode::STRICT).encounteredError());
    check(CAssetContext::tryCreate(static_cast<Mode>(-1), Mode::STRICT).encounteredError());
    check(CAssetContext::tryCreate(Mode::STRICT, static_cast<Mode>(99)).encounteredError());
    auto created = CAssetContext::tryCreate(Mode::STRICT, Mode::PERMISSIVE);
    check(created.hasValue());
    auto asset_ptr = created.value();
    check(asset_ptr->tryTransitionTo(Mode::TRANSLATED).hasValue());
    check(asset_ptr->tryTransitionTo(Mode::STRICT).encounteredError());
    check(asset_ptr->mode() == Mode::TRANSLATED);
    auto frozen = asset_ptr->tryFreeze();
    check(frozen.hasValue() && frozen.value()->frozen());
    check(frozen.value()->tryTransitionTo(Mode::TRANSLATED).encounteredError());
    check(asset_ptr->tryTransitionTo(Mode::PERMISSIVE).hasValue());
    check(frozen.value()->mode() == Mode::TRANSLATED && !asset_ptr->frozen());
#if LO6RS_ENABLE_EXCEPTIONS
    bool caught = false;
    auto expected = CAssetContext::tryCreate(Mode::PERMISSIVE, Mode::STRICT);
    try {
        (void)CAssetContext::create(Mode::PERMISSIVE, Mode::STRICT);
    } catch (const CSpecificException<CError>& e) {
        caught = e.describe() == expected.describeError();
    }
    check(caught);
#endif
}
