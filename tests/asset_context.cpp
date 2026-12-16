#include <lo6rs/graph.hpp>
#include <lo6rs/tree.hpp>
#include <lo6rs/property_view.hpp>
#include <lo6rs/configured_stream.hpp>
#include <lo6rs/editor.hpp>
#include <lo6rs/scripting.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
using namespace lo6rs::serialization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class F> void rejects(F&& action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected rejection");
}
struct CHealth : CObject {
    std::uint8_t m_health = 50;
    std::string m_label = "native";
    LO6RS_DECLARE_CLASS(CHealth, CObject);
};
LO6RS_BEGIN_CLASS(CHealth, "Health Object")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<std::uint8_t>(1, 100));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROFILE("old", "Old", {{"health", "Old Health"}, {"label", "Old Label"}});
LO6RS_END_CLASS()
// An independent source representation; its fields do not exist on CHealth.
struct CLegacyHealth : CObject {
    int m_base = 0, m_bonus = 0;
    std::string m_caption;
    LO6RS_DECLARE_CLASS(CLegacyHealth, CObject);
};
LO6RS_BEGIN_CLASS(CLegacyHealth, "Legacy Health Storage")
LO6RS_END_CLASS()
struct CHealthLinks : CObject {
    CHealth* m_pFirst = nullptr;
    CHealth* m_pSecond = nullptr;
    LO6RS_DECLARE_CLASS(CHealthLinks, CObject);
};
LO6RS_BEGIN_CLASS(CHealthLinks, "Health Links")
LO6RS_PROPERTY(m_pFirst, "First", object_pointer_type<CHealth>());
LO6RS_PROPERTY(m_pSecond, "Second", object_pointer_type<CHealth>());
LO6RS_END_CLASS()
struct CLegacyLinks : CObject {
    CHealth* m_pShared = nullptr;
    LO6RS_DECLARE_CLASS(CLegacyLinks, CObject);
};
LO6RS_BEGIN_CLASS(CLegacyLinks, "Legacy Links Storage")
LO6RS_END_CLASS()
const CFormat& text_format() {
    return format<CText>();
}
void load(CHealth& object, std::string_view body, const CContext& options) {
    std::istringstream input{std::string(body)};
    read_object(input, object, text_format(), options);
}
std::string save(const CHealth& object, const CContext& options) {
    std::ostringstream output;
    write_object(output, object, text_format(), options);
    return output.str();
}
class CProbeFault final : public CNativeTypeBase<int> {
public:
    mutable std::shared_ptr<const CError> m_pFailure;
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    CResult<memory::any> readDefaultImpl(std::istream&, const CFormat&, const CContext&,
                                         CCallStackDebugContext& ctx) const override {
        CResult<memory::any> failure = lo6rs::detail::prepare_failure(
            ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION, "injected operational fault"));
        m_pFailure = failure.shareError();
        return failure;
    }
    memory::any readDefault(std::istream&, const CFormat&, const CContext&) const override {
        throw std::logic_error("native probe entered legacy codec");
    }
};
class CProbeLegacy final : public CNativeTypeBase<int> {
public:
    bool m_bOperational = false;
    memory::any readDefault(std::istream&, const CFormat&, const CContext&) const override {
        if (m_bOperational)
            throw std::logic_error("legacy operational fault");
        throw std::out_of_range("legacy candidate mismatch");
    }
};
void candidate_probes() {
    using serialization::detail::CandidateExtent;
    using serialization::detail::probe_candidate_decode_impl;
    const auto type_ptr = integer_type<std::uint8_t>(1, 100);
    CContext probe;
    CCallStackDebugContext ctx;
    const auto& text = text_format();
    const auto& binary = format<CBinary>();
    auto decode = [&](std::string_view bytes, const CFormat& format, CandidateExtent extent,
                      const void* current_ptr = nullptr) {
        return probe_candidate_decode_impl(*type_ptr, bytes, format, probe, extent, ctx,
                                           current_ptr);
    };
    const std::uint8_t old = 7;
    const auto valid = decode("42", text, CandidateExtent::GENERIC, &old);
    check(valid.hasValue() && valid.value() &&
              memory::any_cast<std::uint8_t>(*valid.value()) == 42 && old == 7,
          "candidate decode did not preserve source storage");
    for (const auto bytes : {"300", "0", "NaN", "42 extra", ""}) {
        const auto rejected = decode(bytes, text, CandidateExtent::GENERIC);
        check(rejected.hasValue() && !rejected.value(), "invalid Text candidate is not a nonmatch");
    }
    const auto byte = decode(std::string(1, char(42)), binary, CandidateExtent::EXACT_BYTES);
    check(byte.hasValue() && byte.value() && memory::any_cast<std::uint8_t>(*byte.value()) == 42,
          "binary candidate decode failed");
    for (const auto& bytes : {std::string{}, std::string(1, char(150)), std::string("\x2a!", 2)}) {
        const auto rejected = decode(bytes, binary, CandidateExtent::EXACT_BYTES);
        check(rejected.hasValue() && !rejected.value(),
              "invalid Binary candidate is not a nonmatch");
    }
    CProbeFault fault;
    const auto failed =
        probe_candidate_decode_impl(fault, "42", text, probe, CandidateExtent::GENERIC, ctx);
    check(failed.encounteredError() && failed.shareError() == fault.m_pFailure && failed.context(),
          "operational candidate error was swallowed or replaced");
    CProbeLegacy legacy;
    const auto nonmatch =
        probe_candidate_decode_impl(legacy, "42", text, probe, CandidateExtent::GENERIC, ctx);
    check(nonmatch.hasValue() && !nonmatch.value(), "legacy candidate mismatch changed");
    legacy.m_bOperational = true;
    rejects([&] {
        (void)probe_candidate_decode_impl(legacy, "42", text, probe, CandidateExtent::GENERIC, ctx);
    });
    auto incomplete_format = text;
    incomplete_format.m_pCompleteGenericValue = nullptr;
    incomplete_format.m_pResultGeneric = nullptr;
    const auto unsupported = probe_candidate_decode_impl(legacy, "42", incomplete_format, probe,
                                                         CandidateExtent::GENERIC, ctx);
    check(unsupported.hasValue() && !unsupported.value(),
          "incomplete grammar invoked candidate codec");
#if LO6RS_ENABLE_EXCEPTIONS
    CCallStackDebugContext throwing(ErrorPropagation::THROW_EXCEPTION);
    const auto rejected = probe_candidate_decode_impl(*type_ptr, "300", text, probe,
                                                      CandidateExtent::GENERIC, throwing);
    check(rejected.hasValue() && !rejected.value() &&
              throwing.propagation() == ErrorPropagation::THROW_EXCEPTION,
          "speculative probe did not restore propagation mode");
#endif
}
void modes() {
    auto strict_ptr = std::make_shared<CAssetContext>();
    auto translated_ptr = std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    translated_ptr->select(CHealth::GetStaticClassInfo(), "old");
    CContext strict, translated;
    strict.knowledge().m_pAssetContext = strict_ptr;
    translated.knowledge().m_pAssetContext = translated_ptr;
    CHealth object;
    rejects([&] { load(object, R"({"Old Health"=42;"Old Label"="old";})", strict); });
    load(object, R"({"Old Health"=42;"Old Label"="old";})", translated);
    check(object.m_health == 42 && object.m_label == "old", "translated read");
    check(save(object, translated).find("Old Health") != std::string::npos, "translated write");
    check(save(object, strict).find("Old Health") == std::string::npos, "profile isolation");
    rejects([&] { strict_ptr->select(CHealth::GetStaticClassInfo(), "old"); });
    rejects([&] { strict_ptr->transitionTo(CompatibilityMode::PERMISSIVE); });
    rejects([&] { translated_ptr->transitionTo(CompatibilityMode::STRICT); });
    rejects(
        [&] { load(object, R"({"Old Health"=42;"Old Label"="old";"Unknown"=9;})", translated); });
}
void overrides() {
    CContext options;
    options.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    CHealth earlier, object;
    load(earlier, R"({"Health"=75;"Label"="native";})", options);
    load(object, R"({"Health"=300;"Label"="native";})", options);
    check(object.m_health == 50, "native fallback changed");
    auto view = reflected_property(CObjectView(object), "health");
    check(view.overridden(), "missing override");
    check(!view.nativeProperty() && view.declaredProperty(), "override declaration identity lost");
    check(view.declaredProperty()->type().nativeType() == ilcpl::type_id<std::uint8_t>(),
          "original storage descriptor changed");
    check(view.type().nativeType() == ilcpl::type_id<std::int32_t>(), "effective descriptor lost");
    auto earlier_view = reflected_property(CObjectView(earlier), "health");
    check(earlier_view.declaredProperty() == earlier_view.nativeProperty() &&
              earlier_view.declaredProperty() == view.declaredProperty(),
          "existing native object declaration changed");
    check(memory::any_cast<std::int32_t>(view.boxed()) == 300, "effective value lost");
    check(memory::any_cast<std::uint8_t>(
              reflected_property(CObjectView(earlier), "health").boxed()) == 75,
          "earlier native value invalidated");
    editor::CSession editor_session;
    editor_session.select(object);
    check(editor_session.text("health") == "300", "editor sees native fallback");
    editor_session.editText("health", "350");
    check(editor_session.text("health") == "350" && object.m_health == 50,
          "editor override assignment");
    check(editor_session.undo() && editor_session.text("health") == "300", "override undo");
    check(editor_session.redo() && editor_session.text("health") == "350", "override redo");
    rejects([&] { editor_session.editGenericText("Health", "oops"); });
    scripting::CSession scripting_session;
    auto token = scripting_session.bind(object);
    check(std::get<double>(scripting_session.get(token, "health")) == 350,
          "scripting override read");
    scripting_session.set(token, "health", 300.0);
    check(editor_session.text("health") == "300", "scripting override assignment");
    auto encoded = save(object, options);
    check(encoded.find("300") != std::string::npos, "override not serialized");
    CContext fresh;
    fresh.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    CHealth decoded;
    load(decoded, encoded, fresh);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(decoded), "health").boxed()) == 300,
          "override not reconstructed");
    load(object, R"({"Health"="infinite";"Label"=19;})", options);
    check(memory::any_cast<std::string>(
              reflected_property(CObjectView(object), "health").boxed()) == "infinite",
          "alternate string not retained");
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(object), "label").boxed()) == 19,
          "alternate number not retained");
    const auto count = options.knowledge().m_pAssetContext->observations().size();
    rejects([&] { load(object, R"({"Health"=500;"Label"=oops;})", options); });
    check(options.knowledge().m_pAssetContext->observations().size() == count,
          "failed override was published");
    check(memory::any_cast<std::string>(
              reflected_property(CObjectView(object), "health").boxed()) == "infinite",
          "failed load destroyed override");
    std::ostringstream binary;
    rejects([&] { write_object(binary, object, format<CBinary>(), options); });
    load(object, R"({"Health"=23;"Label"="restored";})", options);
    check(object.m_health == 23 && !reflected_property(CObjectView(object), "health").overridden(),
          "valid native value did not clear override");
}
void local_definitions() {
    CContext first, second, strict;
    first.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    second.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    strict.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    auto define = [](CAssetContext& context, int min, int max) -> const CClassInfo& {
        auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
            CName{"LocalAsset", "Local Asset"}, &CHealth::GetStaticClassInfo());
        definition_ptr->addRuntimeProperty(CName{"extra", "Extra"},
                                           integer_type<int>(min, max, min));
        return context.addClass(std::move(definition_ptr), [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefined<CHealth>>(cls);
        });
    };
    auto& a = define(*first.knowledge().m_pAssetContext, 1, 10);
    auto& b = define(*second.knowledge().m_pAssetContext, 100, 200);
    check(&a != &b, "local definitions share identity");
    check(std::none_of(class_registry().begin(), class_registry().end(),
                       [&](const auto* cls_ptr) { return cls_ptr == &a || cls_ptr == &b; }),
          "local definitions polluted global registry");
    auto sample_ptr = a.create();
    a.property("extra").set(*sample_ptr, 7);
    std::ostringstream tree;
    write_tree(tree, *sample_ptr, text_format(), first);
    auto load_tree = [&](const CContext& c) {
        std::istringstream input(tree.str());
        return read_tree(input, text_format(), c);
    };
    rejects([&] { load_tree(strict); });
    rejects([&] { load_tree(second); });
    auto result_ptr = load_tree(first);
    check(&result_ptr->GetClassInfo() == &a, "wrong contextual descriptor");
    sample_ptr.reset();
    auto owner = a.contextOwner();
    std::weak_ptr<const CClassInfo> weak = owner;
    owner.reset();
    first.knowledge().m_pAssetContext.reset();
    check(result_ptr->GetClassInfo().property("extra").get<int>(*result_ptr) == 7,
          "context destruction invalidated retained object");
    check(!weak.expired(), "descriptor lost with context");
    result_ptr.reset();
    check(weak.expired(), "contextual descriptor leaked");
}
void versioned_read() {
    CContext writer;
    writer.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    auto profile = [] {
        return CCompatibilityProfile{
            CName{"v1", "Version 1"},
            {CSerializedField::adapt<CHealth, int>(
                 "Hit points", integer_type<int>(1, 100),
                 [](const CHealth& o) { return static_cast<int>(o.m_health); },
                 [](CHealth& o, int value) { o.m_health = static_cast<std::uint8_t>(value); }),
             {"label", "Legacy label"}},
            CName{"OldHealth", "Old Health Object"}};
    };
    writer.knowledge().m_pAssetContext->select(CHealth::GetStaticClassInfo(), profile());
    CHealth sample;
    sample.m_health = 33;
    std::ostringstream data;
    data << "1\n";
    write_tree(data, sample, text_format(), writer);
    CContext reader;
    reader.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
    auto read = [&](std::istream& source) {
        return read_asset_document(source, reader, [&](std::istream& input, const CContext& c) {
            int version = 0;
            input >> version;
            if (version != 1)
                throw CLegacyException("unsupported version");
            c.transitionCompatibility(CompatibilityMode::TRANSLATED);
            if (!c.selectedProfile(CHealth::GetStaticClassInfo()))
                c.selectCompatibility(CHealth::GetStaticClassInfo(), profile());
            return read_tree(input, text_format(), c);
        });
    };
    std::istringstream malformed("1\ninvalid body");
    rejects([&] { read(malformed); });
    check(reader.knowledge().m_pAssetContext->mode() == CompatibilityMode::STRICT,
          "version transition leaked");
    std::istringstream input(data.str());
    auto object_ptr = read(input);
    check(dynamic_cast<CHealth&>(*object_ptr).m_health == 33, "versioned translation failed");
    check(reader.knowledge().m_pAssetContext->mode() == CompatibilityMode::TRANSLATED,
          "version mode not retained");
    std::istringstream again(data.str());
    check(dynamic_cast<CHealth&>(*read(again)).m_health == 33, "reusable versioned reader failed");
}
// Two historical class schemas, one fixed physical document plan. The version
// prefix is part of the application's envelope, not the LO6B header revision.
void configured_version_notification() {
    const CCompiledBinaryFormat physical(CBinaryConfiguration::dictionary());
    const auto version_codec_ptr = network_index32();
    const auto& cls = CHealth::GetStaticClassInfo();
    const auto profile = [](std::uint64_t version) -> CCompatibilityProfile {
        if (version == 1)
            return {
                CName{"v1", "Version 1"},
                {CSerializedField::adapt<CHealth, int>(
                     "Hit points", integer_type<int>(1, 100),
                     [](const CHealth& o) { return static_cast<int>(o.m_health); },
                     [](CHealth& o, int value) { o.m_health = static_cast<std::uint8_t>(value); }),
                 {"label", "Caption"}},
                CName{"OldHealth", "Old Health"}};
        if (version == 2)
            return {
                CName{"v2", "Version 2"},
                {{"label", "Title"},
                 CSerializedField::adapt<CHealth, std::uint16_t>(
                     "Double health", integer_type<std::uint16_t>(2, 200),
                     [](const CHealth& o) { return static_cast<std::uint16_t>(2 * o.m_health); },
                     [](CHealth& o, std::uint16_t value) {
                         if (value % 2 != 0)
                             throw CLegacyException("nonintegral historical health");
                         o.m_health = static_cast<std::uint8_t>(value / 2);
                     })},
                CName{"LaterHealth", "Later Health"}};
        throw CLegacyException("unsupported asset version");
    };
    const auto fresh = [] {
        CContext c;
        c.knowledge().m_pAssetContext = std::make_shared<CAssetContext>(
            CompatibilityMode::STRICT, CompatibilityMode::TRANSLATED);
        return c;
    };
    CHealth sample;
    sample.m_health = 37;
    sample.m_label = "historical";
    const auto encode = [&](std::uint64_t version, const CContext& c) {
        std::ostringstream out;
        version_codec_ptr->write(out, version);
        physical.writeTree(out, sample, c);
        return out.str();
    };
    const auto historical = [&](std::uint64_t version) {
        CContext writer;
        writer.knowledge().m_pAssetContext =
            std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
        writer.knowledge().m_pAssetContext->select(cls, profile(version));
        return encode(version, writer);
    };
    const auto first = historical(1), second = historical(2);
    const auto native = encode(99, fresh());
    check(first.substr(4, 8) == second.substr(4, 8) && first.substr(4, 8) == native.substr(4, 8),
          "historical layouts changed physical magic or revision");
    check(first != second, "historical layouts produced identical documents");

    using Notify = std::function<void(std::uint64_t, const CContext&)>;
    unsigned decoded_payloads = 0;
    const auto read = [&](std::string_view bytes, const CContext& options, const Notify& notify,
                          bool reject_after_payload_bool = false) {
        std::istringstream source{std::string(bytes)};
        return read_asset_document(source, options, [&](std::istream& in, const CContext& active) {
            const auto version = version_codec_ptr->read(in);
            if (notify)
                notify(version, active);
            auto result_ptr = physical.readTree(in, active);
            ++decoded_payloads;
            if (reject_after_payload_bool)
                throw CLegacyException("application rejected decoded document");
            return result_ptr;
        });
    };
    unsigned notifications = 0;
    const Notify select = [&](std::uint64_t version, const CContext& active) {
        ++notifications;
        auto selected = profile(version); // application rejects unknown versions
        active.transitionCompatibility(CompatibilityMode::TRANSLATED);
        active.selectCompatibility(cls, std::move(selected));
    };
    const auto unchanged = [&](const CContext& c) {
        check(c.compatibilityMode() == CompatibilityMode::STRICT && !c.selectedProfile(cls),
              "failed or absent notification published a compatibility change");
    };
    const auto verify = [&](const std::shared_ptr<CObject>& object_ptr) {
        const auto& object = dynamic_cast<const CHealth&>(*object_ptr);
        check(object.m_health == sample.m_health && object.m_label == sample.m_label,
              "historical field translation failed");
    };
    auto first_reader = fresh(), second_reader = fresh(), absent = fresh();
    rejects([&] { read(first, absent, {}); });
    rejects([&] { read(second, absent, {}); });
    verify(read(native, absent, {})); // an unknown version is not intrinsically invalid
    unchanged(absent);
    unsigned observations = 0;
    bool observed_strict_bool = false;
    std::uint64_t observed_version = 0;
    const Notify observe = [&](std::uint64_t version, const CContext& active) {
        ++observations;
        observed_version = version;
        observed_strict_bool =
            active.compatibilityMode() == CompatibilityMode::STRICT && !active.selectedProfile(cls);
    };
    rejects([&] { read(first, absent, observe); });
    check(observations == 1 && observed_version == 1 && observed_strict_bool,
          "observing a version selected a mode or profile, or notified incorrectly");
    unchanged(absent);
    rejects([&] { read(native, absent, select); });
    unchanged(absent);
    const auto before_truncated = notifications;
    rejects([&] { read(std::string_view(first).substr(0, 3), first_reader, select); });
    check(notifications == before_truncated, "incomplete version notified application");
    unchanged(first_reader);
    rejects(
        [&] { read(std::string_view(first).substr(0, first.size() - 1), first_reader, select); });
    check(notifications == before_truncated + 1, "version not notified before payload failure");
    unchanged(first_reader);
    const auto before_rejected_payload = decoded_payloads;
    rejects([&] { read(first, first_reader, select, true); });
    check(decoded_payloads == before_rejected_payload + 1,
          "outer validation did not reject a successfully decoded payload");
    unchanged(first_reader); // even a successful nested read must not commit early
    auto limited = fresh();
    limited.limits().m_maxGraphBytes = first.size() - 1;
    rejects([&] { read(first, limited, select); });
    unchanged(limited);
    first_reader.limits().m_maxGraphBytes = first.size();
    verify(read(first, first_reader, select));
    unchanged(second_reader);
    verify(read(second, second_reader, select));
    const auto* first_profile_ptr = first_reader.selectedProfile(cls);
    const auto* second_profile_ptr = second_reader.selectedProfile(cls);
    check(first_profile_ptr && second_profile_ptr &&
              first_profile_ptr->m_name.m_programmatic == "v1" &&
              second_profile_ptr->m_name.m_programmatic == "v2",
          "historical contexts did not retain independent profiles");
    verify(read(first, first_reader, {})); // previously selected profile remains usable
    verify(read(second, second_reader, {}));
    check(encode(1, first_reader) == first && encode(2, second_reader) == second,
          "explicit target context did not reproduce historical bytes");
    unchanged(absent);
}
// Exercise the returning and discarded branches of the scalar helpers.
template <class T> void observed_range(T low, T middle, T high, TypePtr type_ptr) {
    using serialization::detail::add_observed_type;
    using serialization::detail::contains_observed;
    using serialization::detail::observed_type;
    const auto observe = [&](T value) {
        return observed_type(CFallbackValue(type_ptr, memory::any(value)));
    };
    const auto low_ptr = observe(low);
    const auto middle_ptr = observe(middle);
    const auto high_ptr = observe(high);
    check(!contains_observed(*low_ptr, *high_ptr), "unobserved upper value accepted");
    check(!contains_observed(*high_ptr, *low_ptr), "unobserved lower value accepted");
    memory::Vector<TypePtr> alternatives;
    add_observed_type(alternatives, high_ptr);
    add_observed_type(alternatives, middle_ptr);
    add_observed_type(alternatives, low_ptr);
    add_observed_type(alternatives, low_ptr);
    check(alternatives.size() == 1, "compatible scalar ranges not consolidated");
    const auto& range = *alternatives.front();
    const auto check_bounds = [&](const auto& descriptor) {
        check(descriptor.minimum() == low && descriptor.maximum() == high,
              "observed range endpoints changed");
    };
    if constexpr (std::integral<T>)
        check_bounds(dynamic_cast<const CIntegerType<T>&>(range));
    else
        check_bounds(dynamic_cast<const CFloatType<T>&>(range));
    check(contains_observed(range, *middle_ptr), "interior observation rejected");
    check(!contains_observed(range, *type_ptr), "unobserved full native range accepted");
    const auto text_ptr = string_type();
    add_observed_type(alternatives, text_ptr);
    add_observed_type(alternatives, text_ptr);
    check(alternatives.size() == 2 && alternatives.back()->equals(*text_ptr),
          "distinct semantic type merged or duplicated");
}
void scalar_evidence_contracts() {
    observed_range<std::int8_t>(-12, 0, 15, integer_type<std::int8_t>());
    observed_range<std::uint8_t>(2, 7, 15, integer_type<std::uint8_t>());
    observed_range<std::int16_t>(-300, 0, 400, integer_type<std::int16_t>());
    observed_range<std::uint16_t>(300, 500, 600, integer_type<std::uint16_t>());
    observed_range<std::int32_t>(-70000, 0, 80000, integer_type<std::int32_t>());
    observed_range<std::uint32_t>(70000, 80000, 90000, integer_type<std::uint32_t>());
    observed_range<std::int64_t>(INT64_MIN + 1, 0, INT64_MAX - 1, integer_type<std::int64_t>());
    observed_range<std::uint64_t>(UINT64_MAX - 2, UINT64_MAX - 1, UINT64_MAX,
                                  integer_type<std::uint64_t>());
    observed_range<float>(-2.5f, 0.5f, 4.5f, float_type<float>());
    observed_range<double>(-2.5, 0.5, 4.5, float_type<double>());
    const auto text_ptr = string_type();
    const CFallbackValue text(text_ptr, memory::any(std::string("observed")));
    check(serialization::detail::observed_type(text) == text_ptr,
          "non-numeric observation lost its descriptor");
    struct CUnserializable {};
    static_assert(!FullySerializable<CUnserializable>);
    auto lower_ptr = integer_type<std::uint64_t>(UINT64_MAX - 2, UINT64_MAX - 2);
    auto upper_ptr = integer_type<std::uint64_t>(UINT64_MAX, UINT64_MAX);
    auto merged_ptr =
        serialization::detail::merge_observed_scalar<std::uint64_t>(*lower_ptr, *upper_ptr);
    check(merged_ptr != nullptr, "matching scalar evidence did not merge");
    const auto& merged = dynamic_cast<const CIntegerType<std::uint64_t>&>(*merged_ptr);
    check(merged.minimum() == UINT64_MAX - 2 && merged.maximum() == UINT64_MAX,
          "exact scalar limits lost");
    check(serialization::detail::contains_observed_scalar<std::uint64_t>(merged, *upper_ptr),
          "merged range rejected upper bound");
    check(!serialization::detail::contains_observed_scalar<std::uint64_t>(*lower_ptr, *upper_ptr),
          "unobserved value accepted");
    check(!serialization::detail::merge_observed_scalar<std::uint64_t>(
              *lower_ptr, *integer_type<std::int64_t>()),
          "incompatible scalar evidence merged");
    check(!serialization::detail::merge_observed_scalar<CUnserializable>(*lower_ptr, *upper_ptr),
          "unsupported scalar evidence merged");
    check(!serialization::detail::contains_observed_scalar<CUnserializable>(*lower_ptr, *upper_ptr),
          "unsupported scalar evidence accepted");
    auto scalar_ptr = binary_detail::scalar_descriptor({"integer", {"unsigned", "64"}, {}});
    check(scalar_ptr && scalar_ptr->equals(*integer_type<std::uint64_t>()),
          "binary scalar reconstruction failed");
    check(!binary_detail::scalar_descriptor({"integer", {"unsigned", "24"}, {}}),
          "unsupported binary scalar width accepted");
}
void frozen_context() {
    CContext learning;
    learning.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    CHealth object;
    load(object, R"({"Health"=300;"Label"="native";"Extra"=5;})", learning);
    load(object, R"({"Health"=500;"Label"="native";"Extra"=10;})", learning);
    CContext frozen;
    frozen.knowledge().m_pAssetContext = learning.knowledge().m_pAssetContext->freeze();
    check(frozen.knowledge().m_pAssetContext->frozen(), "not frozen");
    const auto count = frozen.knowledge().m_pAssetContext->observations().size();
    load(object, R"({"Health"=400;"Label"="native";"Extra"=7;})", frozen);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(object), "Extra").boxed()) == 7,
          "discovered field not promoted");
    rejects([&] { load(object, R"({"Health"=501;"Label"="native";"Extra"=7;})", frozen); });
    rejects([&] { load(object, R"({"Health"="invalid";"Label"="native";"Extra"=7;})", frozen); });
    rejects([&] { load(object, R"({"Health"=400;"Label"="native";"New"=7;})", frozen); });
    check(frozen.knowledge().m_pAssetContext->observations().size() == count,
          "frozen context learned");
    check(learning.knowledge().m_pAssetContext->observations().size() == count,
          "original context changed");
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(object), "health").boxed()) == 400,
          "frozen rollback failed");
    rejects(
        [&] { frozen.knowledge().m_pAssetContext->transitionTo(CompatibilityMode::PERMISSIVE); });
    CContext limited;
    limited.knowledge().m_pAssetContext = std::make_shared<CAssetContext>(
        CompatibilityMode::PERMISSIVE, CompatibilityMode::PERMISSIVE, 0);
    rejects([&] { load(object, R"({"Health"=700;"Label"="native";})", limited); });
    check(limited.knowledge().m_pAssetContext->observations().empty(),
          "failed observation limit published schema");
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(object), "health").boxed()) == 400,
          "observation limit did not roll back object");
    auto encoded = save(object, frozen);
    check(encoded.find("400") != std::string::npos, "frozen write lost override");
    load(object, R"({"Health"=600;"Label"="native";"Extra"=7;})", learning);
    rejects([&] { save(object, frozen); });
    rejects([&] { load(object, R"({"Health"=600;"Label"="native";})", frozen); });
}
void document_modes() {
    CHealth sample;
    CContext options;
    options.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    std::ostringstream tree;
    write_tree(tree, sample, text_format());
    auto unknown = tree.str();
    auto start = unknown.find("Health Object");
    check(start != std::string::npos, "tree class spelling");
    unknown.replace(start, std::string_view("Health Object").size(), "Future Asset");
    std::istringstream input(unknown);
    auto root_ptr = read_tree(input, text_format(), options);
    check(root_ptr->genericData() && root_ptr->genericData()->m_unknownClassName == "Future Asset",
          "unknown class not retained");
    CContext frozen;
    frozen.knowledge().m_pAssetContext = options.knowledge().m_pAssetContext->freeze();
    std::istringstream replay(unknown);
    check(read_tree(replay, text_format(), frozen)->genericData()->m_unknownClassName ==
              "Future Asset",
          "frozen known class rejected");
    auto other = unknown;
    other.replace(other.find("Future Asset"), std::string_view("Future Asset").size(),
                  "Another Asset");
    std::istringstream invalid(other);
    rejects([&] { read_tree(invalid, text_format(), frozen); });
    std::ostringstream graph;
    write_graph(graph, sample, text_format());
    auto graph_bytes = graph.str();
    auto health = graph_bytes.find("50");
    check(health != std::string::npos, "graph numeric spelling");
    graph_bytes.replace(health, 2, "300");
    std::istringstream graph_input(graph_bytes);
    auto recovered = read_graph(graph_input, text_format(), options);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(recovered.root()), "health").boxed()) == 300,
          "graph override failed");
    std::ostringstream graph_output;
    write_graph(graph_output, recovered, text_format(), options);
    check(graph_output.str().find("300") != std::string::npos, "graph override lost");
    const std::string body = R"({"Health"=300;"Label"="native";})";
    std::istringstream compiled_input(body);
    default_stream_text().readObject(compiled_input, body.size(), sample, options);
    check(reflected_property(CObjectView(sample), "health").overridden(),
          "compiled text override failed");
    std::istringstream binary_input(default_binary_format().encodeObject(CHealth{}));
    CHealth binary;
    const auto bytes = binary_input.str();
    CContext strict;
    strict.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    default_binary_format().readObject(binary_input, bytes.size(), binary, strict);
    check(binary.m_health == 50, "compiled binary native read failed");
}
void whole_class_translation() {
    auto profile = CCompatibilityProfile{
        CName{"split", "Split health"},
        {CSerializedField::adapt<CLegacyHealth, int>(
             "Base", integer_type<int>(0, 100),
             [](const CLegacyHealth& value) { return value.m_base; },
             [](CLegacyHealth& value, int base) { value.m_base = base; }),
         CSerializedField::adapt<CLegacyHealth, int>(
             "Bonus", integer_type<int>(0, 100),
             [](const CLegacyHealth& value) { return value.m_bonus; },
             [](CLegacyHealth& value, int bonus) { value.m_bonus = bonus; }),
         CSerializedField::adapt<CLegacyHealth, std::string>(
             "Caption", string_type(), [](const CLegacyHealth& value) { return value.m_caption; },
             [](CLegacyHealth& value, std::string caption) {
                 value.m_caption = std::move(caption);
             })},
        CName{"LegacyHealth", "Legacy Health"},
        CClassTranslation::between<CHealth, CLegacyHealth>(
            [](const CHealth& native, CLegacyHealth& source) {
                source.m_base = native.m_health / 2;
                source.m_bonus = native.m_health - source.m_base;
                source.m_caption = native.m_label;
            },
            [](CHealth& native, const CLegacyHealth& source) {
                native.m_label = source.m_caption;
                const auto total = source.m_base + source.m_bonus;
                if (total < 1 || total > 100)
                    throw CLegacyException("translated health outside native range");
                native.m_health = static_cast<std::uint8_t>(total);
            })};
    CContext options;
    options.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    options.knowledge().m_pAssetContext->select(CHealth::GetStaticClassInfo(), profile);
    CHealth original;
    original.m_health = 41;
    original.m_label = "split";
    const auto text = save(original, options);
    check(text.find("Base") != std::string::npos && text.find("Bonus") != std::string::npos,
          "whole-class projection missing historical fields");
    CHealth target;
    load(target, text, options);
    check(target.m_health == 41 && target.m_label == "split", "whole-class conversion failed");
    rejects([&] { load(target, R"({"Base"=90;"Bonus"=90;"Caption"="bad";})", options); });
    check(target.m_health == 41 && target.m_label == "split", "whole-class rollback failed");
    auto frozen = options;
    frozen.knowledge().m_pAssetContext = options.knowledge().m_pAssetContext->freeze();
    const auto& binary = default_binary_format();
    auto bytes = binary.encodeObject(original, options);
    std::istringstream in(bytes);
    binary.readObject(in, bytes.size(), target, frozen);
    check(target.m_health == 41 && target.m_label == "split",
          "binary whole-class conversion failed");
    check(binary.encodeObject(target, frozen) == bytes, "whole-class binary round trip failed");
    // Two native edges map to one source edge. The reconstructed native
    // object must still refer to the original shared graph identity twice.
    options.knowledge().m_pAssetContext->select(
        CHealthLinks::GetStaticClassInfo(),
        CCompatibilityProfile{
            CName{"one_edge", "One edge"},
            {CSerializedField::adapt<CLegacyLinks, CHealth*>(
                "Shared", object_pointer_type<CHealth>(),
                [](const CLegacyLinks& source) { return source.m_pShared; },
                [](CLegacyLinks& source, CHealth* value_ptr) { source.m_pShared = value_ptr; })},
            {},
            CClassTranslation::between<CHealthLinks, CLegacyLinks>(
                [](const CHealthLinks& native, CLegacyLinks& source) {
                    if (native.m_pFirst != native.m_pSecond)
                        throw CLegacyException("historical schema requires equal references");
                    source.m_pShared = native.m_pFirst;
                },
                [](CHealthLinks& native, const CLegacyLinks& source) {
                    native.m_pFirst = native.m_pSecond = source.m_pShared;
                })});
    CHealthLinks links;
    links.m_pFirst = links.m_pSecond = &original;
    std::stringstream graph_stream;
    binary.writeGraph(graph_stream, links, options);
    auto graph = binary.readGraph(graph_stream, options);
    auto& decoded = dynamic_cast<const CHealthLinks&>(graph.root());
    check(graph.size() == 2 && decoded.m_pFirst && decoded.m_pFirst == decoded.m_pSecond &&
              decoded.m_pFirst->m_health == 41,
          "whole-class graph identity lost");
    std::stringstream rejected_graph;
    links.m_pSecond = nullptr;
    rejects([&] { binary.writeGraph(rejected_graph, links, options); });
    check(rejected_graph.str().empty(), "failed projection emitted a partial document");
}
void binary_overrides() {
    CContext historical;
    historical.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    historical.knowledge().m_pAssetContext->select(
        CHealth::GetStaticClassInfo(),
        CCompatibilityProfile{
            CName{"wide", "Wide"},
            {CSerializedField::adapt<CHealth, std::int32_t>(
                 "Health", integer_type<std::int32_t>(),
                 [](const CHealth&) { return std::int32_t{300}; }, [](CHealth&, std::int32_t) {}),
             {"label", "Label"}},
            {}});
    const auto& binary = default_binary_format();
    CHealth sample;
    auto encoded = binary.encodeObject(sample, historical);
    auto load_binary = [&](CHealth& object, const CContext& options, std::string_view bytes) {
        std::istringstream in{std::string(bytes)};
        binary.readObject(in, bytes.size(), object, options);
    };
    CContext strict;
    strict.knowledge().m_pAssetContext = std::make_shared<CAssetContext>();
    rejects([&] { load_binary(sample, strict, encoded); });
    CContext learning;
    learning.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    load_binary(sample, learning, encoded);
    auto property = reflected_property(CObjectView(sample), "health");
    check(property.overridden(), "binary source layout override missing");
    check(sample.m_health == 50 && memory::any_cast<std::int32_t>(property.boxed()) == 300,
          "binary alternate value lost");
    check(binary.encodeObject(sample, learning) == encoded,
          "binary alternate round trip changed bytes");
    CContext frozen;
    frozen.knowledge().m_pAssetContext = learning.knowledge().m_pAssetContext->freeze();
    CHealth restored;
    load_binary(restored, frozen, encoded);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(restored), "health").boxed()) == 300,
          "frozen binary override rejected");
    rejects([&] { binary.encodeObject(sample, strict); });
    editor::CSession editor_session;
    editor_session.select(sample);
    editor_session.editText("health", "350");
    check(editor_session.text("health") == "350" && sample.m_health == 50,
          "binary editor assignment");
    check(editor_session.undo() && editor_session.text("health") == "300", "binary override undo");
    check(editor_session.redo() && editor_session.text("health") == "350", "binary override redo");
    rejects([&] { binary.encodeObject(sample, frozen); });
    auto edited = binary.encodeObject(sample, learning);
    load_binary(restored, learning, edited);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(restored), "health").boxed()) == 350,
          "edited binary value lost");
    const auto prior_observations = learning.knowledge().m_pAssetContext->observations().size();
    rejects([&] {
        load_binary(restored, learning, std::string_view(edited).substr(0, edited.size() - 1));
    });
    check(learning.knowledge().m_pAssetContext->observations().size() == prior_observations &&
              memory::any_cast<std::int32_t>(
                  reflected_property(CObjectView(restored), "health").boxed()) == 350,
          "truncated binary read changed object or context");
    // A field with the same physical type but a violated native semantic range.
    CContext bounded;
    bounded.knowledge().m_pAssetContext =
        std::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    bounded.knowledge().m_pAssetContext->select(
        CHealth::GetStaticClassInfo(),
        CCompatibilityProfile{
            CName{"relaxed", "Relaxed"},
            {CSerializedField::adapt<CHealth, std::uint8_t>(
                 "Health", integer_type<std::uint8_t>(),
                 [](const CHealth&) { return std::uint8_t{150}; }, [](CHealth&, std::uint8_t) {}),
             {"label", "Label"}},
            {}});
    auto relaxed = binary.encodeObject(CHealth{}, bounded);
    rejects([&] { load_binary(restored, strict, relaxed); });
    load_binary(restored, learning, relaxed);
    check(restored.m_health == 50 &&
              memory::any_cast<std::uint8_t>(
                  reflected_property(CObjectView(restored), "health").boxed()) == 150,
          "binary semantic override missing");
    check(binary.encodeObject(restored, learning) == relaxed,
          "binary constrained round trip lost value");
    rejects([&] { load_binary(restored, frozen, relaxed); });
    // An original Binary graph can retain typed recovery provenance as well.
    std::stringstream graph_stream;
    binary.writeGraph(graph_stream, CHealth{}, historical);
    const auto graph_bytes = graph_stream.str();
    auto graph = binary.readGraph(graph_stream, learning);
    auto& graph_value = dynamic_cast<const CHealth&>(graph.root());
    check(graph_value.m_health == 50 &&
              memory::any_cast<std::int32_t>(
                  reflected_property(CObjectView(graph_value), "health").boxed()) == 300,
          "binary graph override missing");
    std::ostringstream graph_output;
    binary.writeGraph(graph_output, graph, learning);
    check(graph_output.str() == graph_bytes, "binary graph override round trip changed bytes");
}
void transitions() {
    auto bubble_ptr =
        std::make_shared<CAssetContext>(CompatibilityMode::STRICT, CompatibilityMode::PERMISSIVE);
    CContext options;
    options.knowledge().m_pAssetContext = bubble_ptr;
    // Trusted format/version hooks receive the same read transaction in child copies.
    options.policy().m_prepareAssetRead = [](const CContext& c) {
        auto child = c.nested();
        child.transitionCompatibility(CompatibilityMode::TRANSLATED);
        child.selectCompatibility(CHealth::GetStaticClassInfo(), "old");
        child.transitionCompatibility(CompatibilityMode::PERMISSIVE);
    };
    CHealth object;
    rejects([&] { load(object, R"({"Old Health"=42;"Old Label"="old";"Extra"=[;})", options); });
    check(bubble_ptr->mode() == CompatibilityMode::STRICT, "failed read changed mode");
    check(bubble_ptr->observations().empty(), "failed read published discoveries");
    rejects([&] { load(object, R"({"Old Health"=42;"Old Label"="old";"Extra"=9;})", options); });
    check(bubble_ptr->mode() == CompatibilityMode::STRICT && bubble_ptr->observations().empty(),
          "shim mismatch committed mode or observations");
    load(object, R"({"Old Health"=42;"Old Label"="old";})", options);
    check(bubble_ptr->mode() == CompatibilityMode::PERMISSIVE, "transition not committed");
    options.policy().m_prepareAssetRead = {};
    check(save(object, options).find("Extra") == std::string::npos, "shim emitted extra field");
    check(save(object, options).find("Old Health") != std::string::npos, "profile not committed");
}
} // namespace
int main() try {
    candidate_probes();
    modes();
    transitions();
    overrides();
    local_definitions();
    versioned_read();
    configured_version_notification();
    scalar_evidence_contracts();
    frozen_context();
    document_modes();
    whole_class_translation();
    binary_overrides();
    std::cout << "asset context PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
