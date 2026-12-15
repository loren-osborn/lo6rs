#include <lo6rs/fallback_value.hpp>
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_binary.hpp>
#include <limits>
#include <cmath>
#include <sstream>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
using namespace lo6rs::localization;

namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return;
    }
    throw std::runtime_error("expected fallback rejection");
}
template <class T, class Storage> void round_trip(TypePtr type_ptr, T original, Storage stored) {
    CFallbackValue value(type_ptr, memory::any(original));
    check(std::get<Storage>(value.storage()) == stored, "wrong canonical storage");
    check(value.descriptor() == type_ptr && memory::any_cast<T>(value.boxed()) == original,
          "native type/value lost");
    check(value.get<T>() == original, "native address bridge failed");
}
enum class Flags : std::int64_t { NEGATIVE = -1, WIDE = 0x100000000LL };
struct CSubject : CObject {
    std::uint8_t m_value = 50;
    LO6RS_DECLARE_CLASS(CSubject, CObject);
};
LO6RS_BEGIN_CLASS(CSubject, "Subject")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<std::uint8_t>(1, 100));
LO6RS_END_CLASS()
void scalars() {
    static_assert(std::variant_size_v<CFallbackStorage> == 4);
    round_trip(integer_type<std::int32_t>(), std::numeric_limits<std::int32_t>::min(),
               -2147483648.0);
    round_trip(integer_type<std::uint32_t>(), UINT32_MAX, 4294967295.0);
    round_trip(integer_type<std::int64_t>(), INT64_MIN, std::uint64_t{1} << 63);
    round_trip(integer_type<std::int64_t>(), INT64_MAX, static_cast<std::uint64_t>(INT64_MAX));
    round_trip(integer_type<std::uint64_t>(), UINT64_MAX, UINT64_MAX);
    round_trip(boolean_type(), true, std::uint64_t{1});
    round_trip(boolean_type(true), false, std::uint64_t{0});
    auto bits_ptr =
        bitfield_type<std::uint16_t>({CBitfieldField({"visible", "Visible"}, 0, 1, boolean_type()),
                                      CBitfieldField({"active", "Active"}, 15, 1, boolean_type())});
    round_trip(bits_ptr, std::uint16_t{0x8001}, std::uint64_t{0x8001});
    const auto* adapter_ptr = integer_type<std::uint8_t>()->fallbackStorageCapability();
    auto byte_ptr = integer_type<std::uint8_t>();
    rejects([&] { adapter_ptr->m_pFromDouble(*byte_ptr, 256.0); });
    rejects([&] { adapter_ptr->m_pFromDouble(*byte_ptr, 0.25); });
    rejects([&] { adapter_ptr->m_pFromWord(*byte_ptr, 256); });
    round_trip(float_type<float>(), 1.25f, 1.25);
    round_trip(float_type<double>(), -0.0, -0.0);
    CFallbackValue negative_zero(float_type<double>(), memory::any(-0.0));
    check(std::signbit(memory::any_cast<double>(negative_zero.boxed())), "negative zero lost");
    auto flags_ptr = enum_type<Flags>(
        {{Flags::NEGATIVE, {"NEGATIVE", "Negative"}}, {Flags::WIDE, {"WIDE", "Wide"}}});
    round_trip(flags_ptr, Flags::NEGATIVE, UINT64_MAX);
    round_trip(flags_ptr, Flags::WIDE, std::uint64_t{0x100000000ULL});
    rejects([&] { CFallbackValue invalid(integer_type<int>(1, 10), memory::any(11)); });
    rejects([&] { CFallbackValue invalid(integer_type<int>(), memory::any(1.0)); });
    rejects([&] { CFallbackValue invalid({}, memory::any(1)); });
}
void strings_and_objects() {
    const std::string plain = "Wire name";
    const auto extraction_count = extraction_catalog().executable().size();
    CFallbackValue text(string_type(), memory::any(plain));
    const auto& literal = std::get<CLocalizedString>(text.storage());
    check(!literal.localizable() && std::string_view(literal.source()) == plain &&
              text.get<std::string>() == plain,
          "plain string became localizable");
    check(extraction_catalog().executable().size() == extraction_count,
          "ordinary string entered localization catalog");
    CLanguagePack pack;
    pack.add(CLocalizedString(plain), "Translated name");
    check(pack.translate(literal) == plain, "wire name was translated");
    rejects([&] { pack.add(literal, "translated"); });
    rejects([&] {
        std::ostringstream out;
        CCodec<CLocalizedString, CText>::write(out, literal, {});
    });
    round_trip(cstring_type(80), CString(""), CLocalizedString::literal(""));
    CFallbackValue null_text(cstring_type(80), memory::any(CString{}));
    check(!std::get<std::shared_ptr<CObject>>(null_text.storage()) &&
              !null_text.get<CString>().c_str(),
          "null C string lost");
    const std::pmr::string pmr_text(300, 'x');
    CFallbackValue pmr(value_type<std::pmr::string>(), memory::any(pmr_text));
    check(!std::get<CLocalizedString>(pmr.storage()).localizable() &&
              pmr.get<std::pmr::string>() == pmr_text &&
              pmr.get<std::pmr::string>().get_allocator().resource() == memory::resource(),
          "PMR text did not retain its literal representation and allocator");
    auto localized = CLocalizedString("Play", "button");
    round_trip(localized_string_type(), localized, localized);
    auto type_ptr = sequence_type(integer_type<int>());
    CFallbackValue compound(type_ptr, memory::any(std::vector<int>{1, 2, 3}));
    check(bool(std::get<std::shared_ptr<CObject>>(compound.storage())), "compound object missing");
    check(compound.get<std::vector<int>>() == std::vector<int>({1, 2, 3}), "compound lost");
    auto geometry_ptr = point_type(integer_type<int>());
    CFallbackValue point(geometry_ptr, memory::any(CPoint2<int>{3, -9}));
    check(point.compoundStorage() && point.type().semanticKind() == SemanticKind::POINT &&
              point.get<CPoint2<int>>() == CPoint2<int>{3, -9},
          "point semantics lost");
    auto object_ptr = memory::make_shared<CSubject>();
    auto shared_ptr = shared_object_type<CSubject>();
    CFallbackValue object(shared_ptr, memory::any(object_ptr));
    check(std::get<std::shared_ptr<CObject>>(object.storage()).get() == object_ptr.get(),
          "identity lost");
    check(object.get<std::shared_ptr<CSubject>>() == object_ptr, "shared owner lost");
    // Preserve the actual aliased owner, not an unrelated weak_from_this block.
    auto external_ptr = std::make_shared<int>(42);
    std::shared_ptr<CSubject> alias_ptr(external_ptr, object_ptr.get());
    CFallbackValue alias(shared_ptr, memory::any(alias_ptr));
    auto restored_ptr = memory::any_cast<std::shared_ptr<CSubject>>(alias.boxed());
    check(!alias_ptr.owner_before(restored_ptr) && !restored_ptr.owner_before(alias_ptr),
          "aliased shared control block lost");
    CFallbackValue null(shared_ptr, memory::any(std::shared_ptr<CSubject>{}));
    check(!std::get<std::shared_ptr<CObject>>(null.storage()) &&
              !null.get<std::shared_ptr<CSubject>>(),
          "null required an extra alternative");
}
template <class T> class CManagedNative final : public CNativeTypeBase<T> {
public:
    mutable int m_live = 0;
    void constructOwnedValue(void* storage_ptr, const memory::any& value) const override {
        CNativeTypeBase<T>::constructOwnedValue(storage_ptr, value);
        ++m_live;
    }
    void destroyOwnedValue(void* storage_ptr) const noexcept override {
        --m_live;
        CNativeTypeBase<T>::destroyOwnedValue(storage_ptr);
    }
};
// A custom descriptor using the same native string storage must not be
// mistaken for one of the library's final string descriptors.
template <class T> void managed_string(const T& original) {
    auto type_ptr = memory::make_shared<CManagedNative<T>>();
    {
        CFallbackValue value(type_ptr, memory::any(original));
        check(value.compoundStorage() && type_ptr->m_live == 1,
              "custom string lifetime was discarded");
        check(value.get<T>() == original, "custom string value lost");
    }
    check(type_ptr->m_live == 0, "custom string lifetime leaked");
}
void managed_lifetime() {
    managed_string(CString("custom"));
    managed_string(CString{});
    managed_string(CLocalizedString("Custom key", "context"));
    auto type_ptr = memory::make_shared<CManagedNative<int>>();
    {
        CFallbackValue value(type_ptr, memory::any(42));
        check(value.compoundStorage() && type_ptr->m_live == 1,
              "custom native lifetime was discarded");
        auto copy = value;
        check(copy.get<int>() == 42 && type_ptr->m_live == 1,
              "immutable fallback copy changed owned lifetime");
    }
    check(type_ptr->m_live == 0, "custom fallback lifetime leaked");
    CFallbackValue first(integer_type<int>(), memory::any(4));
    CFallbackValue second(string_type(), memory::any(std::string("replacement")));
    first = second;
    check(first.get<std::string>() == "replacement" &&
              std::get<CLocalizedString>(first.storage()).source() == "replacement",
          "whole snapshot assignment did not change descriptor and storage together");
}
void binary_recovery() {
    CContext historical;
    historical.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::TRANSLATED);
    historical.knowledge().m_pAssetContext->select(
        CSubject::GetStaticClassInfo(),
        CCompatibilityProfile{
            CName{"wide", "Wide"},
            {CSerializedField::adapt<CSubject, std::uint64_t>(
                "Value", integer_type<std::uint64_t>(), [](const CSubject&) { return UINT64_MAX; },
                [](CSubject&, std::uint64_t) {})},
            {}});
    const auto& binary = default_binary_format();
    auto encoded = binary.encodeObject(CSubject{}, historical);
    CContext learning;
    learning.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    CSubject subject;
    std::istringstream in(encoded);
    binary.readObject(in, encoded.size(), subject, learning);
    const auto& recovered = *subject.genericProperties().front().m_pPromoted;
    check(subject.m_value == 50 && std::get<std::uint64_t>(recovered.storage()) == UINT64_MAX &&
              recovered.get<std::uint64_t>() == UINT64_MAX,
          "Binary fallback lost source bits");
    check(binary.encodeObject(subject, learning) == encoded, "Binary fallback changed wire data");
    CContext frozen;
    frozen.knowledge().m_pAssetContext = learning.knowledge().m_pAssetContext->freeze();
    auto property = reflected_property(CObjectView(subject), "value");
    property.assign(memory::any(UINT64_MAX - 1));
    rejects([&] { binary.encodeObject(subject, frozen); });
    auto edited = binary.encodeObject(subject, learning);
    std::istringstream replay(edited);
    CSubject restored;
    binary.readObject(replay, edited.size(), restored, learning);
    check(memory::any_cast<std::uint64_t>(
              reflected_property(CObjectView(restored), "value").boxed()) == UINT64_MAX - 1,
          "Binary edit lost exact integer");
}
void recovery() {
    CSubject subject;
    CContext c;
    c.knowledge().m_pAssetContext =
        memory::make_shared<CAssetContext>(CompatibilityMode::PERMISSIVE);
    auto& f = format<CText>();
    std::istringstream input(R"({"Value"=300;"Extra"="Wire name";"Wide"=18446744073709551615;})");
    read_object(input, subject, f, c);
    const auto& fields = subject.genericProperties();
    check(fields.size() == 3 && subject.m_value == 50, "native fallback corrupted");
    for (const auto& field : fields) {
        check(bool(field.m_pPromoted), "missing typed recovery");
        if (field.m_key == "Value")
            check(std::get<double>(field.m_pPromoted->storage()) == 300.0, "override not compact");
        if (field.m_key == "Wide")
            check(std::get<std::uint64_t>(field.m_pPromoted->storage()) == UINT64_MAX,
                  "wide value lost");
        if (field.m_key == "Extra")
            check(!std::get<CLocalizedString>(field.m_pPromoted->storage()).localizable(),
                  "extra string translated");
    }
    auto property = reflected_property(CObjectView(subject), "value");
    property.assign(memory::any(std::int32_t{350}));
    check(memory::any_cast<std::int32_t>(property.boxed()) == 350, "edit did not update fallback");
    std::ostringstream output;
    write_object(output, subject, f, c);
    CSubject restored;
    std::istringstream replay(output.str());
    read_object(replay, restored, f, c);
    check(memory::any_cast<std::int32_t>(
              reflected_property(CObjectView(restored), "value").boxed()) == 350,
          "fallback round trip lost edit");
}
} // namespace
int main() try {
    scalars();
    strings_and_objects();
    managed_lifetime();
    recovery();
    binary_recovery();
    std::cout << "fallback values PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
